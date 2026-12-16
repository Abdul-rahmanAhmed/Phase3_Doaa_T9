#include "Administrator.h"

#include "AccessLog.h"
#include "GateBarrier.h"
#include "Notification.h"
#include "ParkingSystem.h"
#include "ParkingZone.h"
#include "UniversityPermit.h"
#include "Vehicle.h"
#include "VehicleRegistrationRequest.h"
#include "Visitor.h"
#include "VisitorPermit.h"
#include "support/DomainError.h"
#include "support/ParkingRules.h"
#include "support/TextUtil.h"

#include <utility>

Administrator::Administrator(std::string userId, std::string employeeId, std::string adminRole)
    : User(std::move(userId), "", ""), employeeId_(std::move(employeeId)), adminRole_(std::move(adminRole)) {}

Administrator::~Administrator() = default;

std::string Administrator::getCategory() const { return ParkingRules::kAdministrator; }

bool Administrator::isAuthorizedForZone(const ParkingZone& zone) const {
    return isActive() && zone.isAccessibleBy(*this);
}

// ------------------------------------------------ SD-04 approve / reject ---
bool Administrator::approveVehicleRequest(const std::string& requestId) {
    ParkingSystem& system = ParkingSystem::current();
    const auto request = system.findRequest(requestId);
    if (!request || request->getStatus() != VehicleRegistrationRequest::kPendingReview) return false;
    const auto owner = request->getRequester();
    if (!owner) return false;

    const auto vehicle = request->markApproved();
    if (!vehicle) return false;

    // One permit per user: the first approval issues it, later vehicles share it.
    auto permit = owner->getPermit();
    std::string message;
    if (!permit || permit->getStatus() == Permit::kExpired) {
        permit = std::make_shared<UniversityPermit>(
            system.nextId("UP"), owner->getRfidCardId(),
            Clock::now() + std::chrono::hours(24 * ParkingRules::kPermitValidityDays));
        permit->linkRFID(owner->getRfidCardId());   // FR-14
        permit->generatePermanentQR();              // FR-15
        system.addPermit(permit);
        message = "Vehicle " + vehicle->getLicensePlate() + " approved. Permit " + permit->getPermitId() +
                  " is issued and active until " + Clock::format(permit->getExpiryDate()) +
                  ". Use your university RFID card or the permit QR code at the gate.";
    } else {
        message = "Vehicle " + vehicle->getLicensePlate() + " approved and added to your permit " +
                  permit->getPermitId() + ".";
    }
    vehicle->setPermit(permit);
    system.notifyUser(owner, message, Notification::kPortal);
    system.syncPermitSuspension(owner);
    return true;
}

bool Administrator::rejectVehicleRequest(const std::string& requestId, const std::string& reason) {
    ParkingSystem& system = ParkingSystem::current();
    const auto request = system.findRequest(requestId);
    if (!request || request->getStatus() != VehicleRegistrationRequest::kPendingReview) return false;
    const std::string why = TextUtil::trim(reason).empty() ? "No reason given" : TextUtil::trim(reason);
    request->reject(why);
    system.notifyUser(request->getRequester(),
                      "Registration Rejected: vehicle " + request->getPlateNumber() + " - " + why +
                          ". You may submit a corrected registration.",
                      Notification::kPortal);
    return true;
}

// ---------------------------------------------------------- zones (FR-46) ---
bool Administrator::manageZone(const std::string& zoneId, int capacity, const std::vector<std::string>& categories) {
    ParkingSystem& system = ParkingSystem::current();
    const auto zone = system.findZone(zoneId);
    if (!zone || categories.empty()) return false;
    if (!zone->updateCapacity(capacity)) return false;
    zone->setAccessRules(categories);
    system.syncSensors();
    return true;
}

// ------------------------------------------------- permits / users (FR-45) ---
bool Administrator::managePermit(const std::string& permitId, const std::string& action) {
    ParkingSystem& system = ParkingSystem::current();
    const auto permit = system.findPermit(permitId);
    if (!permit) return false;
    const auto holder = system.holderOf(*permit);

    if (action == kRevoke) {
        permit->revoke();
        system.notifyUser(holder, "Your parking permit " + permitId + " has been revoked by the parking administration.",
                          Notification::kPortal);
        return true;
    }
    if (action == kReactivate) {
        const auto status = permit->getStatus();
        if (status != Permit::kRevoked && status != Permit::kSuspended) return false;
        permit->activate();
        system.syncPermitSuspension(holder);   // stays suspended while fines are overdue
        system.notifyUser(holder, "Your parking permit " + permitId + " is now " + permit->getStatus() + ".",
                          Notification::kPortal);
        return true;
    }
    if (action == kRenew) {
        if (!std::dynamic_pointer_cast<UniversityPermit>(permit) || permit->getStatus() == Permit::kRevoked)
            return false;
        permit->renew(Clock::now() + std::chrono::hours(24 * ParkingRules::kPermitValidityDays));
        system.syncPermitSuspension(holder);
        system.notifyUser(holder, "Your parking permit " + permitId + " was renewed until " +
                                      Clock::format(permit->getExpiryDate()) + ".",
                          Notification::kPortal);
        return true;
    }
    return false;
}

bool Administrator::updateUserAuthorization(const std::string& userId, const std::string& status) {
    ParkingSystem& system = ParkingSystem::current();
    const auto user = system.findUserById(userId);
    if (!user) return false;
    if (status != kActive && status != kSuspended && status != kDeactivated) return false;
    if (user.get() == this && status != kActive) return false;   // cannot lock yourself out
    user->setAccountStatus(status);
    system.notifyUser(user, "Your account authorization status is now: " + status + ".", Notification::kPortal);
    return true;
}

// ---------------------------------------------- UC-08 / SD-06 visitor pass ---
std::shared_ptr<VisitorPermit> Administrator::generateTemporaryVisitorPass(const std::string& visitorId,
                                                                           Clock::TimePoint from,
                                                                           Clock::TimePoint to,
                                                                           const std::string& zoneId) {
    ParkingSystem& system = ParkingSystem::current();
    const auto visitor = system.findVisitor(visitorId);
    if (!visitor) throw DomainError("Register the visitor's details first.");
    if (!visitor->hasCompleteDetails())   // UC-08 2a
        throw DomainError("Complete all mandatory visitor fields (ID, name, phone, plate, host department).");
    const auto zone = system.findZone(zoneId);
    if (!zone) throw DomainError("Select a visitor parking zone.");
    if (to <= from) throw DomainError("The visit end time must be after the start time.");
    if (to <= Clock::now()) throw DomainError("The visit period has already ended.");

    // FR-33: verify visitor access and capacity before issuing.
    if (!zone->allowsCategory(ParkingRules::kVisitor))
        throw DomainError(zone->getName() + " does not allow visitor access.");

    // Re-use the visitor's pending request for the same period, if any.
    std::shared_ptr<VisitorPermit> pass;
    for (const auto& candidate : visitor->getPermits()) {
        if (candidate->getStatus() == Permit::kPending && candidate->getValidFrom() == from &&
            candidate->getValidTo() == to) {
            pass = candidate;
            break;
        }
    }

    const int overlapping =
        system.overlappingVisitorPasses(*zone, from, to, pass ? pass->getPermitId() : std::string());
    const auto now = Clock::now();
    const bool coversNow = from <= now && now <= to;
    if (overlapping >= zone->getCapacity() || (coversNow && zone->getAvailableSpaces() <= 0)) {
        std::string alternative;   // UC-08 3a: suggest an alternative zone
        for (const auto& other : system.zones()) {
            if (other == zone || !other->allowsCategory(ParkingRules::kVisitor)) continue;
            if (system.overlappingVisitorPasses(*other, from, to, "") < other->getCapacity()) {
                alternative = " Try " + other->getName() + ".";
                break;
            }
        }
        throw DomainError(zone->getName() + " is at maximum visitor capacity for that period." + alternative);
    }

    if (!pass) pass = visitor->submitRequest(from, to);
    pass->setZone(zone);
    pass->activate();
    pass->generateQRCode();   // FR-34: unique, time-bound, signed

    // FR-35: notify the visitor that the pass was issued.
    system.notifyExternal(visitor->getFullName(), visitor->getPhone(),
                          "Your Erkenly visitor parking pass " + pass->getPermitId() + " for " + zone->getName() +
                              " is valid from " + Clock::format(from) + " to " + Clock::format(to) +
                              ". Show this QR code at the gate: " + pass->getQrCode(),
                          Notification::kSms);
    return pass;
}

bool Administrator::performManualOverride(const std::string& gateId) {
    ParkingSystem& system = ParkingSystem::current();
    const auto gate = system.findGate(gateId);
    if (!gate) return false;
    gate->openGate();
    AccessLog log(system.nextId("LOG"), AccessLog::kManualOverride, "MANUAL");
    log.setResult("Gate " + gateId + " opened manually by administrator " + getFullName());
    log.record();
    return true;
}
