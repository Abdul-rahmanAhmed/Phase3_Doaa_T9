#include "User.h"

#include "Fine.h"
#include "Notification.h"
#include "ParkingSpace.h"
#include "ParkingSystem.h"
#include "ParkingZone.h"
#include "Payment.h"
#include "Reservation.h"
#include "UniversityPermit.h"
#include "Vehicle.h"
#include "VehicleRegistrationRequest.h"
#include "Violation.h"
#include "support/DomainError.h"
#include "support/ParkingRules.h"
#include "support/PasswordHasher.h"
#include "support/TextUtil.h"

#include <algorithm>
#include <cctype>
#include <utility>

User::User(std::string userId, std::string universityId, std::string email)
    : userId_(std::move(userId)),
      universityId_(TextUtil::trim(universityId)),
      email_(TextUtil::toLower(TextUtil::trim(email))),
      accountStatus_(kPendingVerification) {}

User::~User() = default;

bool User::isStrongPassword(const std::string& password) {
    const bool hasLetter = std::any_of(password.begin(), password.end(),
                                       [](unsigned char c) { return std::isalpha(c) != 0; });
    const bool hasDigit = std::any_of(password.begin(), password.end(),
                                      [](unsigned char c) { return std::isdigit(c) != 0; });
    return password.size() >= ParkingRules::kMinPasswordLength && hasLetter && hasDigit;
}

// ------------------------------------------------------------ accounts ---
bool User::registerAccount(const std::string& universityId, const std::string& email,
                           const std::string& password) {
    const std::string id = TextUtil::trim(universityId);
    const std::string mail = TextUtil::toLower(TextUtil::trim(email));
    if (id.empty() || !TextUtil::looksLikeEmail(mail) || !isStrongPassword(password)) return false;
    universityId_ = id;
    email_ = mail;
    passwordHash_ = PasswordHasher::hashPassword(userId_, password);
    accountStatus_ = kPendingVerification;
    return true;
}

bool User::verifyIdentity() {
    if (accountStatus_ != kPendingVerification) return false;
    accountStatus_ = kActive;
    return true;
}

bool User::login(const std::string& email, const std::string& password) {
    if (TextUtil::toLower(TextUtil::trim(email)) != email_ || passwordHash_.empty()) return false;
    if (PasswordHasher::hashPassword(userId_, password) != passwordHash_) return false;
    if (!isActive()) return false;
    loggedIn_ = true;
    return true;
}

void User::logout() { loggedIn_ = false; }

bool User::resetPassword(const std::string& newPassword) {
    if (!isStrongPassword(newPassword)) return false;
    passwordHash_ = PasswordHasher::hashPassword(userId_, newPassword);
    return true;
}

// ---------------------------------------------------------- associations ---
void User::addVehicle(const std::shared_ptr<Vehicle>& vehicle) {
    if (std::find(vehicles_.begin(), vehicles_.end(), vehicle) == vehicles_.end())
        vehicles_.push_back(vehicle);
}

void User::addNotification(const std::shared_ptr<Notification>& notification) {
    notifications_.push_back(notification);
}

void User::addReservation(const std::shared_ptr<Reservation>& reservation) {
    reservations_.push_back(reservation);
}

std::shared_ptr<UniversityPermit> User::getPermit() const {
    for (const auto& vehicle : vehicles_)
        if (auto permit = vehicle->getPermit()) return permit;
    return nullptr;
}

int User::countActiveVehicles() const {
    return static_cast<int>(std::count_if(vehicles_.begin(), vehicles_.end(),
                                          [](const std::shared_ptr<Vehicle>& v) { return v->holdsPlate(); }));
}

// ------------------------------------------------- vehicle registration ---
std::shared_ptr<VehicleRegistrationRequest> User::submitVehicleRegistration(
    const std::string& plate, const std::string& make, const std::string& model, const std::string& color,
    const std::string& licenseDocRef) {
    ParkingSystem& system = ParkingSystem::current();
    const std::string normalizedPlate = TextUtil::normalizePlate(plate);

    if (!isActive()) throw DomainError("Only verified, active accounts can register vehicles.");
    if (normalizedPlate.empty() || TextUtil::trim(make).empty() || TextUtil::trim(model).empty() ||
        TextUtil::trim(color).empty())
        throw DomainError("License plate, make, model and colour are all required.");
    if (!ParkingRules::isAcceptedDocumentExtension(licenseDocRef))
        throw DomainError("Upload the vehicle registration license as a PDF, JPG or PNG file.");
    // FR-09: per-category vehicle limit.
    const int limit = ParkingRules::maxVehicles(getCategory());
    if (countActiveVehicles() >= limit)
        throw DomainError("You have reached the maximum of " + std::to_string(limit) +
                          " registered vehicle(s) for the " + getCategory() + " category.");
    // FR-08: a plate can only be registered once.
    if (system.findVehicleByPlate(normalizedPlate))
        throw DomainError("The license plate " + normalizedPlate + " is already registered.");

    auto vehicle = std::make_shared<Vehicle>(system.nextId("VEH"), normalizedPlate, make, model, color);
    vehicle->setOwner(shared_from_this());

    auto request = std::make_shared<VehicleRegistrationRequest>(
        system.nextId("REQ"), normalizedPlate, ParkingRules::registrationFee(getCategory()));
    request->setLicenseDocRef(licenseDocRef);
    request->setVehicle(vehicle);
    request->setRequester(shared_from_this());
    // The request stays in "Draft" until the fee is paid (UC-02 step 4).
    return request;
}

// ------------------------------------------------- availability and map ---
std::vector<std::shared_ptr<ParkingZone>> User::viewParkingMap() const {
    return ParkingSystem::current().zones();   // the map shows every zone (FR-24)
}

std::vector<std::shared_ptr<ParkingZone>> User::viewZoneAvailability() const {
    // FR-23: only zones the user is permitted to use are presented.
    std::vector<std::shared_ptr<ParkingZone>> result;
    for (const auto& zone : ParkingSystem::current().zones())
        if (isAuthorizedForZone(*zone)) result.push_back(zone);
    return result;
}

std::string User::requestNavigation(const std::string& zoneId) const {
    ParkingSystem& system = ParkingSystem::current();
    const auto zone = system.findZone(zoneId);
    if (!zone) throw DomainError("Unknown parking zone.");
    // FR-24: guidance only to zones the user is authorized to access.
    if (!isAuthorizedForZone(*zone))
        throw DomainError("You are not authorized to park in " + zone->getName() +
                          ", so no route is provided.");
    return system.navigationService().getRoute("Main Gate", *zone);
}

// ---------------------------------------------------------- reservations ---
std::shared_ptr<Reservation> User::reserveSpace(const std::string& spaceId, Clock::TimePoint start,
                                                Clock::TimePoint end) {
    ParkingSystem& system = ParkingSystem::current();
    const auto space = system.findSpace(spaceId);
    const auto zone = system.zoneOfSpace(spaceId);
    if (!space || !zone) throw DomainError("Unknown parking space.");

    // FR-26: only when the reservation feature is enabled for the zone.
    if (!zone->isReservationEnabled())
        throw DomainError("Reservations are not enabled for " + zone->getName() + ".");
    if (!isAuthorizedForZone(*zone))
        throw DomainError("You are not authorized to park in " + zone->getName() + ".");

    // FR-27: active approved permit and no overdue fines.
    const auto permit = getPermit();
    if (!permit || !permit->isValid())
        throw DomainError("An active, approved parking permit is required to reserve a space.");
    if (system.hasOverdueFines(*this))
        throw DomainError("Reservation denied: you have unpaid overdue fines. Pay them to restore your privileges.");

    // Reservation window rules.
    const auto now = Clock::now();
    if (end <= start) throw DomainError("The end time must be after the start time.");
    if (start < now - std::chrono::minutes(1)) throw DomainError("The reservation cannot start in the past.");
    if (start > now + std::chrono::hours(ParkingRules::kReservationMaxLeadHours))
        throw DomainError("Reservations must start within the next " +
                          std::to_string(ParkingRules::kReservationMaxLeadHours) + " hours.");
    if (end - start > std::chrono::hours(ParkingRules::kReservationMaxHours))
        throw DomainError("A reservation can last at most " +
                          std::to_string(ParkingRules::kReservationMaxHours) + " hours.");

    // UC-05 step 3: no conflicting reservation of the same user.
    for (const auto& existing : reservations_)
        if (existing->isOpen() && existing->overlapsWith(start, end))
            throw DomainError("You already have reservation " + existing->getReservationId() +
                              " in this period.");

    // FR-28 / UC-05 3a: the space must be unoccupied and not double-booked.
    if (!space->isAvailable(start, end))
        throw DomainError("Space " + space->getSpaceNumber() +
                          " was just taken for that period. Please select another space.");

    auto reservation = std::make_shared<Reservation>(system.nextId("RSV"), start, end);
    if (!reservation->create()) throw DomainError("Invalid reservation period.");
    reservation->setSpace(space);
    reservation->setUser(shared_from_this());
    space->addReservation(reservation);
    space->refreshStatus();                    // lock the spot as "Reserved"
    reservations_.push_back(reservation);
    system.addReservation(reservation);

    system.notifyUser(shared_from_this(),
                      "Space " + space->getSpaceNumber() + " in " + zone->getName() + " is reserved from " +
                          Clock::format(start) + " to " + Clock::format(end) + ". Confirmation code: " +
                          reservation->getReservationId() + ". Arrive within " +
                          std::to_string(ParkingRules::kReservationGraceMinutes) + " minutes of the start time.",
                      Notification::kPortal);
    return reservation;
}

// ------------------------------------------------------- fines (UC-07) ---
std::vector<std::shared_ptr<Fine>> User::viewFines() const { return ParkingSystem::current().finesOf(*this); }

std::shared_ptr<Payment> User::payFine(const std::string& fineId, const std::string& method) {
    return payFines({fineId}, method);
}

std::shared_ptr<Payment> User::payFines(const std::vector<std::string>& fineIds, const std::string& method) {
    ParkingSystem& system = ParkingSystem::current();
    if (fineIds.empty()) throw DomainError("No unpaid fines selected.");

    // FR-41: a user can only see and pay the fines of their own vehicles.
    const auto ownFines = viewFines();
    std::vector<std::shared_ptr<Fine>> selected;
    double total = 0.0;
    for (const auto& fineId : fineIds) {
        const auto it = std::find_if(ownFines.begin(), ownFines.end(),
                                     [&fineId](const std::shared_ptr<Fine>& f) { return f->getFineId() == fineId; });
        if (it == ownFines.end()) throw DomainError("Fine " + fineId + " was not found on your account.");
        if ((*it)->isPaid()) throw DomainError("Fine " + fineId + " is already paid.");
        selected.push_back(*it);
        total += (*it)->getAmount();
    }

    auto payment = std::make_shared<Payment>(system.nextId("PAY"),
                                             Payment::kFinePayment + " (" + TextUtil::join(fineIds, ", ") + ")",
                                             total, method);
    payment->setGateway(&system.paymentGateway());
    for (const auto& fine : selected) fine->markPaymentPending();

    const bool paid = payment->process();
    system.addPayment(payment);

    if (paid) {
        for (const auto& fine : selected) {
            fine->setPayment(payment);
            fine->markPaid();
        }
        system.syncPermitSuspension(shared_from_this());   // FR-42: restore privileges
        system.notifyUser(shared_from_this(),
                          "Payment " + payment->getPaymentId() + " of " + TextUtil::formatMoney(total) +
                              " received for fine(s) " + TextUtil::join(fineIds, ", ") +
                              ". Transaction " + payment->getTransactionRef() + ".",
                          Notification::kPortal);
    } else {
        for (const auto& fine : selected) {
            fine->markPaymentFailed();
            fine->retryPayment(Clock::now());   // state diagram: back to Unpaid / Overdue, payable again
        }
        system.notifyUser(shared_from_this(),
                          "Payment for fine(s) " + TextUtil::join(fineIds, ", ") + " was not completed (" +
                              payment->getStatus() + "). The fine(s) remain unpaid.",
                          Notification::kPortal);
    }
    return payment;
}
