#include "ParkingSystem.h"

#include "Fine.h"
#include "GateBarrier.h"
#include "Notification.h"
#include "ParkingSensor.h"
#include "ParkingSpace.h"
#include "ParkingZone.h"
#include "Payment.h"
#include "Report.h"
#include "Reservation.h"
#include "SecurityAlert.h"
#include "SecurityPersonnel.h"
#include "UniversityManager.h"
#include "UniversityPermit.h"
#include "User.h"
#include "Vehicle.h"
#include "VehicleRegistrationRequest.h"
#include "Violation.h"
#include "Visitor.h"
#include "VisitorPermit.h"
#include "support/ParkingRules.h"
#include "support/PasswordHasher.h"
#include "support/TextUtil.h"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <stdexcept>

ParkingSystem* ParkingSystem::current_ = nullptr;

ParkingSystem::ParkingSystem()
    : paymentGateway_("Simulated Fawry / Card Gateway"),
      navigationService_("Campus Navigation Service"),
      handheldVerifier_(ParkingRules::kVerifierFailedAttemptLimit) {}

ParkingSystem::~ParkingSystem() {
    if (current_ == this) current_ = nullptr;
}

// ------------------------------------------------------------ binding ---
ParkingSystem& ParkingSystem::current() {
    if (current_ == nullptr) throw std::logic_error("No ParkingSystem is bound");
    return *current_;
}

void ParkingSystem::bind(ParkingSystem* system) { current_ = system; }

bool ParkingSystem::isBound() { return current_ != nullptr; }

void ParkingSystem::clear() {
    idCounters_.clear();
    users_.clear();
    managers_.clear();
    managerPasswordHashes_.clear();
    vehicles_.clear();
    requests_.clear();
    permits_.clear();
    zones_.clear();
    sensors_.clear();
    activeParkings_.clear();
    reservations_.clear();
    violations_.clear();
    payments_.clear();
    alerts_.clear();
    visitors_.clear();
    accessLogs_.clear();
    reports_.clear();
    outbox_.clear();
    handheldVerifier_.resetFailedAttempts();
    paymentGateway_.setSimulatedOutcome(PaymentGateway::SimulatedOutcome::Approve);
    directory_.clear();
    loginTracker_.clear();
}

// -------------------------------------------------------- identifiers ---
std::string ParkingSystem::nextId(const std::string& prefix) {
    const int number = ++idCounters_[prefix];
    std::ostringstream out;
    out << prefix << '-' << std::setw(4) << std::setfill('0') << number;
    return out.str();
}

// -------------------------------------------------------------- users ---
void ParkingSystem::addUser(const std::shared_ptr<User>& user) { users_.push_back(user); }

std::shared_ptr<User> ParkingSystem::findUserById(const std::string& userId) const {
    for (const auto& user : users_)
        if (user->getUserId() == userId) return user;
    return nullptr;
}

std::shared_ptr<User> ParkingSystem::findUserByEmail(const std::string& email) const {
    const std::string key = TextUtil::toLower(TextUtil::trim(email));
    if (key.empty()) return nullptr;
    for (const auto& user : users_)
        if (TextUtil::toLower(user->getEmail()) == key) return user;
    return nullptr;
}

std::shared_ptr<User> ParkingSystem::findUserByUniversityId(const std::string& universityId) const {
    const std::string key = TextUtil::trim(universityId);
    if (key.empty()) return nullptr;
    for (const auto& user : users_)
        if (user->getUniversityId() == key) return user;
    return nullptr;
}

std::shared_ptr<User> ParkingSystem::findUserByRfid(const std::string& cardId) const {
    const std::string key = TextUtil::trim(cardId);
    if (key.empty()) return nullptr;
    for (const auto& user : users_)
        if (user->getRfidCardId() == key) return user;
    return nullptr;
}

std::vector<std::shared_ptr<SecurityPersonnel>> ParkingSystem::securityPersonnel() const {
    std::vector<std::shared_ptr<SecurityPersonnel>> result;
    for (const auto& user : users_)
        if (auto officer = std::dynamic_pointer_cast<SecurityPersonnel>(user)) result.push_back(officer);
    return result;
}

// ----------------------------------------------------------- managers ---
void ParkingSystem::addManager(const std::shared_ptr<UniversityManager>& manager,
                               const std::string& passwordHash) {
    managers_.push_back(manager);
    managerPasswordHashes_[manager->getManagerId()] = passwordHash;
}

std::shared_ptr<UniversityManager> ParkingSystem::findManager(const std::string& managerId) const {
    const std::string key = TextUtil::trim(managerId);
    for (const auto& manager : managers_)
        if (TextUtil::toUpper(manager->getManagerId()) == TextUtil::toUpper(key)) return manager;
    return nullptr;
}

bool ParkingSystem::checkManagerPassword(const std::string& managerId, const std::string& password) const {
    const auto manager = findManager(managerId);
    if (!manager) return false;
    const auto it = managerPasswordHashes_.find(manager->getManagerId());
    return it != managerPasswordHashes_.end() &&
           it->second == PasswordHasher::hashPassword(manager->getManagerId(), password);
}

std::string ParkingSystem::managerPasswordHash(const std::string& managerId) const {
    const auto it = managerPasswordHashes_.find(managerId);
    return it == managerPasswordHashes_.end() ? std::string() : it->second;
}

// ----------------------------------------------- vehicles and requests ---
void ParkingSystem::addVehicle(const std::shared_ptr<Vehicle>& vehicle) { vehicles_.push_back(vehicle); }

std::shared_ptr<Vehicle> ParkingSystem::findVehicleById(const std::string& vehicleId) const {
    for (const auto& vehicle : vehicles_)
        if (vehicle->getVehicleId() == vehicleId) return vehicle;
    return nullptr;
}

std::shared_ptr<Vehicle> ParkingSystem::findVehicleByPlate(const std::string& plate) const {
    const std::string key = TextUtil::normalizePlate(plate);
    if (key.empty()) return nullptr;
    for (const auto& vehicle : vehicles_)
        if (vehicle->getLicensePlate() == key && vehicle->holdsPlate()) return vehicle;
    return nullptr;
}

void ParkingSystem::addRequest(const std::shared_ptr<VehicleRegistrationRequest>& request) {
    requests_.push_back(request);
}

std::shared_ptr<VehicleRegistrationRequest> ParkingSystem::findRequest(const std::string& requestId) const {
    for (const auto& request : requests_)
        if (request->getRequestId() == requestId) return request;
    return nullptr;
}

// ------------------------------------------------------------ permits ---
void ParkingSystem::addPermit(const std::shared_ptr<Permit>& permit) { permits_.push_back(permit); }

std::shared_ptr<Permit> ParkingSystem::findPermit(const std::string& permitId) const {
    for (const auto& permit : permits_)
        if (permit->getPermitId() == permitId) return permit;
    return nullptr;
}

std::shared_ptr<Permit> ParkingSystem::findPermitByQr(const std::string& qrCode) const {
    const std::string key = TextUtil::trim(qrCode);
    if (key.empty()) return nullptr;
    for (const auto& permit : permits_)
        if (permit->getQrCode() == key) return permit;
    return nullptr;
}

std::shared_ptr<UniversityPermit> ParkingSystem::findUniversityPermitByRfid(const std::string& cardId) const {
    const std::string key = TextUtil::trim(cardId);
    if (key.empty()) return nullptr;
    std::shared_ptr<UniversityPermit> match;
    for (const auto& permit : permits_) {
        auto university = std::dynamic_pointer_cast<UniversityPermit>(permit);
        if (!university || university->getRfidCardId() != key) continue;
        if (university->getStatus() == Permit::kActive) return university;
        match = university;   // keep an inactive match so an expired/revoked use can be reported
    }
    return match;
}

std::shared_ptr<User> ParkingSystem::holderOf(const Permit& permit) const {
    const auto* university = dynamic_cast<const UniversityPermit*>(&permit);
    return university ? findUserByRfid(university->getRfidCardId()) : nullptr;
}

// ------------------------------------------------- zones / spaces / gates ---
void ParkingSystem::addZone(const std::shared_ptr<ParkingZone>& zone) {
    zones_.push_back(zone);
    for (const auto& gate : zone->getGates()) gate->setZone(zone);
}

std::shared_ptr<ParkingZone> ParkingSystem::findZone(const std::string& zoneId) const {
    for (const auto& zone : zones_)
        if (zone->getZoneId() == zoneId) return zone;
    return nullptr;
}

std::shared_ptr<ParkingSpace> ParkingSystem::findSpace(const std::string& spaceId) const {
    for (const auto& zone : zones_)
        if (auto space = zone->findSpace(spaceId)) return space;
    return nullptr;
}

std::shared_ptr<ParkingZone> ParkingSystem::zoneOfSpace(const std::string& spaceId) const {
    for (const auto& zone : zones_)
        if (zone->findSpace(spaceId)) return zone;
    return nullptr;
}

void ParkingSystem::addSensor(const std::shared_ptr<ParkingSensor>& sensor) { sensors_.push_back(sensor); }

std::shared_ptr<ParkingSensor> ParkingSystem::sensorForSpace(const std::string& spaceId) const {
    for (const auto& sensor : sensors_) {
        const auto space = sensor->getSpace();
        if (space && space->getSpaceId() == spaceId) return sensor;
    }
    return nullptr;
}

void ParkingSystem::syncSensors() {
    // Drop sensors whose space no longer exists (zone capacity reduced).
    sensors_.erase(std::remove_if(sensors_.begin(), sensors_.end(),
                                  [this](const std::shared_ptr<ParkingSensor>& sensor) {
                                      const auto space = sensor->getSpace();
                                      return !space || !findSpace(space->getSpaceId());
                                  }),
                   sensors_.end());
    // One sensor per space.
    for (const auto& zone : zones_) {
        for (const auto& space : zone->getSpaces()) {
            if (sensorForSpace(space->getSpaceId())) continue;
            auto sensor = std::make_shared<ParkingSensor>(nextId("SEN"));
            sensor->setSpace(space);
            sensor->simulateVehiclePresence(space->getStatus() == ParkingSpace::kOccupied);
            sensors_.push_back(sensor);
        }
    }
}

bool ParkingSystem::isZoneFeedDelayed(const ParkingZone& zone) const {
    for (const auto& space : zone.getSpaces()) {
        const auto sensor = sensorForSpace(space->getSpaceId());
        if (sensor && !sensor->isOnline()) return true;
    }
    return false;
}

std::vector<std::shared_ptr<GateBarrier>> ParkingSystem::gates() const {
    std::vector<std::shared_ptr<GateBarrier>> result;
    for (const auto& zone : zones_)
        for (const auto& gate : zone->getGates()) result.push_back(gate);
    return result;
}

std::shared_ptr<GateBarrier> ParkingSystem::findGate(const std::string& gateId) const {
    for (const auto& gate : gates())
        if (gate->getGateId() == gateId) return gate;
    return nullptr;
}

// ------------------------------------------------------------ occupancy ---
void ParkingSystem::applySensorReading(const std::string& spaceId, const std::string& reading) {
    const auto space = findSpace(spaceId);
    const auto zone = zoneOfSpace(spaceId);
    if (!space || !zone) return;

    const bool wasOccupied = space->getStatus() == ParkingSpace::kOccupied;
    const bool nowOccupied = reading == ParkingSpace::kOccupied;
    if (wasOccupied == nowOccupied) return;

    if (nowOccupied) {
        space->updateStatus(ParkingSpace::kOccupied);
        zone->updateOccupancy(+1);
    } else {
        space->updateStatus(ParkingSpace::kFree);
        space->refreshStatus();
        zone->updateOccupancy(-1);
        // The car that the gate placed here has left the space; it is still
        // inside the zone until it scans out, but no longer holds the space.
        for (auto& parking : activeParkings_)
            if (parking.second == spaceId) parking.second.clear();
    }
}

std::shared_ptr<ParkingSpace> ParkingSystem::recordEntry(ParkingZone& zone, const Permit& permit,
                                                         std::string& reason) {
    if (isInside(permit.getPermitId())) {
        reason = "This permit is already inside a parking zone (it must exit first).";
        return nullptr;
    }

    const auto now = Clock::now();
    std::shared_ptr<ParkingSpace> space;

    // A holder arriving for their reservation gets the reserved space (UC-05).
    if (const auto holder = holderOf(permit)) {
        for (const auto& reservation : holder->getReservations()) {
            if (reservation->getStatus() != Reservation::kReserved) continue;
            const auto reserved = reservation->getSpace();
            if (!reserved || !zone.findSpace(reserved->getSpaceId())) continue;
            const auto earliest = reservation->getStartTime() -
                                  std::chrono::minutes(ParkingRules::kEarlyArrivalMinutes);
            const auto latest = reservation->getStartTime() +
                                std::chrono::minutes(ParkingRules::kReservationGraceMinutes);
            if (now < earliest || now > latest || reserved->getStatus() == ParkingSpace::kOccupied) continue;
            reservation->activate();
            space = reserved;
            break;
        }
    }

    if (!space) {
        for (const auto& candidate : zone.getSpaces()) {
            if (candidate->getStatus() == ParkingSpace::kFree) {
                space = candidate;
                break;
            }
        }
    }
    if (!space) {
        reason = "Zone \"" + zone.getName() + "\" is full - no free parking space.";
        return nullptr;
    }

    space->updateStatus(ParkingSpace::kOccupied);
    zone.updateOccupancy(+1);
    if (const auto sensor = sensorForSpace(space->getSpaceId())) {
        sensor->simulateVehiclePresence(true);
        sensor->sendReading();   // no-op for an offline sensor (FR-22)
    }
    activeParkings_[permit.getPermitId()] = space->getSpaceId();
    return space;
}

bool ParkingSystem::recordExit(const Permit& permit, std::string& reason) {
    const auto it = activeParkings_.find(permit.getPermitId());
    if (it == activeParkings_.end()) {
        reason = "No entry is recorded for this permit.";
        return false;
    }
    const std::string spaceId = it->second;
    activeParkings_.erase(it);

    // Close the holder's active reservation first (state diagram: Active -> Completed).
    if (const auto holder = holderOf(permit)) {
        for (const auto& reservation : holder->getReservations()) {
            if (reservation->getStatus() != Reservation::kActive) continue;
            reservation->complete();
            if (const auto reserved = reservation->getSpace()) reserved->refreshStatus();
        }
    }

    if (!spaceId.empty()) {
        const auto space = findSpace(spaceId);
        const auto zone = zoneOfSpace(spaceId);
        if (space && zone && space->getStatus() == ParkingSpace::kOccupied) {
            space->updateStatus(ParkingSpace::kFree);
            space->refreshStatus();
            zone->updateOccupancy(-1);
            if (const auto sensor = sensorForSpace(spaceId)) {
                sensor->simulateVehiclePresence(false);
                sensor->sendReading();
            }
        }
    }
    return true;
}

bool ParkingSystem::isInside(const std::string& permitId) const {
    return activeParkings_.count(permitId) > 0;
}

void ParkingSystem::setActiveParking(const std::string& permitId, const std::string& spaceId) {
    activeParkings_[permitId] = spaceId;
}

// --------------------------------------------------------- reservations ---
void ParkingSystem::addReservation(const std::shared_ptr<Reservation>& reservation) {
    reservations_.push_back(reservation);
}

std::shared_ptr<Reservation> ParkingSystem::findReservation(const std::string& reservationId) const {
    for (const auto& reservation : reservations_)
        if (reservation->getReservationId() == reservationId) return reservation;
    return nullptr;
}

// ---------------------------------------------------------- enforcement ---
void ParkingSystem::addViolation(const std::shared_ptr<Violation>& violation) {
    violations_.push_back(violation);
}

int ParkingSystem::countViolationsForPlate(const std::string& plate) const {
    const std::string key = TextUtil::normalizePlate(plate);
    return static_cast<int>(std::count_if(violations_.begin(), violations_.end(),
                                          [&key](const std::shared_ptr<Violation>& violation) {
                                              return violation->getPlateNumber() == key;
                                          }));
}

std::vector<std::shared_ptr<Fine>> ParkingSystem::finesOf(const User& user) const {
    std::vector<std::shared_ptr<Fine>> result;
    for (const auto& vehicle : user.getVehicles())
        for (const auto& violation : vehicle->getViolations())
            if (const auto fine = violation->getFine()) result.push_back(fine);
    return result;
}

std::shared_ptr<Fine> ParkingSystem::findFine(const std::string& fineId) const {
    for (const auto& violation : violations_) {
        const auto fine = violation->getFine();
        if (fine && fine->getFineId() == fineId) return fine;
    }
    return nullptr;
}

bool ParkingSystem::hasOverdueFines(const User& user) const {
    const auto now = Clock::now();
    for (const auto& fine : finesOf(user))
        if (fine->isOverdue(now)) return true;
    return false;
}

void ParkingSystem::addPayment(const std::shared_ptr<Payment>& payment) { payments_.push_back(payment); }

std::shared_ptr<Payment> ParkingSystem::findPayment(const std::string& paymentId) const {
    for (const auto& payment : payments_)
        if (payment->getPaymentId() == paymentId) return payment;
    return nullptr;
}

void ParkingSystem::addAlert(const std::shared_ptr<SecurityAlert>& alert) {
    if (std::find(alerts_.begin(), alerts_.end(), alert) == alerts_.end()) alerts_.push_back(alert);
}

std::shared_ptr<SecurityAlert> ParkingSystem::findAlert(const std::string& alertId) const {
    for (const auto& alert : alerts_)
        if (alert->getAlertId() == alertId) return alert;
    return nullptr;
}

std::shared_ptr<SecurityAlert> ParkingSystem::raiseAlert(const std::string& type,
                                                         const std::string& description) {
    auto alert = std::make_shared<SecurityAlert>(nextId("ALR"), type, description);
    alert->raise();
    return alert;
}

// ------------------------------------------------------------- visitors ---
void ParkingSystem::addVisitor(const std::shared_ptr<Visitor>& visitor) { visitors_.push_back(visitor); }

void ParkingSystem::removeVisitor(const std::string& visitorId) {
    visitors_.erase(std::remove_if(visitors_.begin(), visitors_.end(),
                                   [&visitorId](const std::shared_ptr<Visitor>& v) { return v->getVisitorId() == visitorId; }),
                    visitors_.end());
}

std::shared_ptr<Visitor> ParkingSystem::findVisitor(const std::string& visitorId) const {
    const std::string key = TextUtil::trim(visitorId);
    for (const auto& visitor : visitors_)
        if (visitor->getVisitorId() == key) return visitor;
    return nullptr;
}

std::vector<std::shared_ptr<VisitorPermit>> ParkingSystem::visitorPermits() const {
    std::vector<std::shared_ptr<VisitorPermit>> result;
    for (const auto& permit : permits_)
        if (auto visitorPermit = std::dynamic_pointer_cast<VisitorPermit>(permit))
            result.push_back(visitorPermit);
    return result;
}

int ParkingSystem::overlappingVisitorPasses(const ParkingZone& zone, Clock::TimePoint from,
                                            Clock::TimePoint to, const std::string& excludePermitId) const {
    int count = 0;
    for (const auto& pass : visitorPermits()) {
        if (pass->getPermitId() == excludePermitId || pass->getStatus() != Permit::kActive) continue;
        const auto passZone = pass->getZone();
        if (!passZone || passZone->getZoneId() != zone.getZoneId()) continue;
        if (pass->getValidFrom() < to && from < pass->getValidTo()) ++count;
    }
    return count;
}

// ------------------------------------------------------ logs and reports ---
void ParkingSystem::appendAccessLog(const AccessLog& log) { accessLogs_.push_back(log); }

void ParkingSystem::addReport(const std::shared_ptr<Report>& report) { reports_.push_back(report); }

// -------------------------------------------------------- notifications ---
std::shared_ptr<Notification> ParkingSystem::notifyUser(const std::shared_ptr<User>& user,
                                                        const std::string& message,
                                                        const std::string& channel) {
    if (!user) return nullptr;
    auto notification = std::make_shared<Notification>(nextId("NTF"), message, channel);
    notification->send();
    user->addNotification(notification);
    if (channel == Notification::kSms)
        outbox_.push_back({user->getFullName(), user->getPhone(), notification});
    else if (channel == Notification::kEmail)
        outbox_.push_back({user->getFullName(), user->getEmail(), notification});
    return notification;
}

std::shared_ptr<Notification> ParkingSystem::notifyExternal(const std::string& recipient,
                                                            const std::string& contact,
                                                            const std::string& message,
                                                            const std::string& channel) {
    auto notification = std::make_shared<Notification>(nextId("NTF"), message, channel);
    notification->send();
    outbox_.push_back({recipient, contact, notification});
    return notification;
}

// --------------------------------------------------- time-driven rules ---
void ParkingSystem::syncPermitSuspension(const std::shared_ptr<User>& user) {
    if (!user) return;
    const auto permit = user->getPermit();
    if (!permit) return;
    const bool overdue = hasOverdueFines(*user);
    if (overdue && permit->getStatus() == Permit::kActive) {
        permit->suspend();
        notifyUser(user,
                   "Your parking permit " + permit->getPermitId() +
                       " is suspended because of overdue fines. Pay them to restore access.",
                   Notification::kPortal);
    } else if (!overdue && permit->getStatus() == Permit::kSuspended) {
        permit->activate();
        notifyUser(user, "Your parking permit " + permit->getPermitId() + " has been restored.",
                   Notification::kPortal);
    }
}

std::vector<std::string> ParkingSystem::refresh() {
    std::vector<std::string> changes;
    const auto now = Clock::now();

    // FR-30: release reservations whose holder did not arrive within the grace period.
    for (const auto& reservation : reservations_) {
        if (!reservation->isNoShow(now)) continue;
        reservation->expire();
        if (const auto space = reservation->getSpace()) space->refreshStatus();
        notifyUser(reservation->getUser(),
                   "Reservation " + reservation->getReservationId() +
                       " was released because you did not arrive within the " +
                       std::to_string(ParkingRules::kReservationGraceMinutes) + "-minute grace period.",
                   Notification::kPortal);
        changes.push_back("Reservation " + reservation->getReservationId() + " expired (no-show).");
    }

    // Fine state diagram: Unpaid --dueDatePassed()--> Overdue.
    for (const auto& violation : violations_) {
        const auto fine = violation->getFine();
        if (fine) fine->retryPayment(now);   // data saved by an older version may still say PaymentFailed
        if (!fine || fine->getStatus() != Fine::kUnpaid || !fine->isOverdue(now)) continue;
        fine->markOverdue();
        changes.push_back("Fine " + fine->getFineId() + " is now overdue.");
        if (const auto vehicle = violation->getVehicle())
            notifyUser(vehicle->getOwner(),
                       "Fine " + fine->getFineId() + " (" + TextUtil::formatMoney(fine->getAmount()) +
                           ") is overdue.",
                       Notification::kPortal);
    }

    // Permit expiry.
    for (const auto& permit : permits_) {
        const auto status = permit->getStatus();
        if (const auto visitorPermit = std::dynamic_pointer_cast<VisitorPermit>(permit)) {
            if ((status == Permit::kActive || status == Permit::kPending) && now > visitorPermit->getValidTo()) {
                permit->expire();
                changes.push_back("Visitor permit " + permit->getPermitId() + " expired.");
            }
        } else if ((status == Permit::kActive || status == Permit::kSuspended) &&
                   now >= permit->getExpiryDate()) {
            permit->expire();
            notifyUser(holderOf(*permit), "Your parking permit " + permit->getPermitId() + " has expired.",
                       Notification::kPortal);
            changes.push_back("Permit " + permit->getPermitId() + " expired.");
        }
    }

    // UC-07: permits are suspended while fines are overdue and restored afterwards.
    for (const auto& user : users_) {
        const auto permit = user->getPermit();
        const std::string before = permit ? permit->getStatus() : std::string();
        syncPermitSuspension(user);
        if (permit && permit->getStatus() != before)
            changes.push_back("Permit " + permit->getPermitId() + " is now " + permit->getStatus() + ".");
    }
    return changes;
}
