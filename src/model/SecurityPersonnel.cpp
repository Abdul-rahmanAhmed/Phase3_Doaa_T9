#include "SecurityPersonnel.h"

#include "Fine.h"
#include "ParkingSystem.h"
#include "ParkingZone.h"
#include "SecurityAlert.h"
#include "Vehicle.h"
#include "Violation.h"
#include "Visitor.h"
#include "VisitorPermit.h"
#include "support/DomainError.h"
#include "support/ParkingRules.h"
#include "support/TextUtil.h"

#include <algorithm>
#include <utility>

SecurityPersonnel::SecurityPersonnel(std::string userId, std::string badgeNumber, std::string shift)
    : User(std::move(userId), "", ""), badgeNumber_(std::move(badgeNumber)), shift_(std::move(shift)) {}

SecurityPersonnel::~SecurityPersonnel() = default;

std::string SecurityPersonnel::getCategory() const { return ParkingRules::kSecurity; }

bool SecurityPersonnel::isAuthorizedForZone(const ParkingZone& zone) const {
    return isActive() && zone.isAccessibleBy(*this);
}

// -------------------------------------------------- FR-16 / FR-17 verify ---
std::shared_ptr<Permit> SecurityPersonnel::scanPermit(const std::string& credential, const std::string& method) {
    PermitVerifier& verifier = ParkingSystem::current().handheldVerifier();
    const auto permit = method == "RFID" ? verifier.verifyByRFID(credential) : verifier.verifyByQR(credential);
    if (!permit) {
        verifier.handleFailedAttempt(credential);
        return nullptr;
    }
    if (permit->isValid()) {
        verifier.resetFailedAttempts();
    } else {
        verifier.handleFailedAttempt(credential);
        verifier.reportInvalidPermitUse(*permit, "handheld scan by officer " + getFullName());   // FR-43
    }
    return permit;
}

// ------------------------------------------------ UC-06 / SD-03 violation ---
std::shared_ptr<Violation> SecurityPersonnel::recordViolation(const std::string& plate, const std::string& type,
                                                              const std::string& description,
                                                              const std::string& location,
                                                              const std::string& evidenceRef) {
    ParkingSystem& system = ParkingSystem::current();
    if (!isActive()) throw DomainError("Only authorized security personnel can record violations.");

    auto violation = std::make_shared<Violation>(system.nextId("VIO"), type, location);
    violation->setPlateNumber(plate);
    violation->setDescription(description);
    violation->setEvidenceRef(evidenceRef);
    if (!violation->record())
        throw DomainError("Enter the plate, choose a violation category, record the location and attach "
                          "photographic evidence.");

    const auto vehicle = system.findVehicleByPlate(plate);
    system.addViolation(violation);
    const int count = system.countViolationsForPlate(violation->getPlateNumber());
    const bool repeatOffender = count >= ParkingRules::kRepeatOffenderThreshold;

    if (!vehicle) {
        // UC-06 2a: log against the plate and alert for on-site immobilization.
        system.raiseAlert(SecurityAlert::kUnregisteredPlate,
                          "Unregistered vehicle " + violation->getPlateNumber() + ": " + type + " at " + location +
                              ". On-site immobilization/clamping required." +
                              (repeatOffender ? " Repeat offender (" + std::to_string(count) + " violations)." : ""));
        return violation;
    }

    violation->setVehicle(vehicle);
    vehicle->addViolation(violation);
    violation->generateFine(ParkingRules::fineAmount(type));   // FR-39 (status Unpaid)
    violation->notifyOwner();                                  // FR-40

    // FR-44: escalate safety hazards, blacklisted vehicles and repeat offenders.
    std::vector<std::string> reasons;
    if (ParkingRules::isSafetyHazard(type)) reasons.push_back("safety hazard");
    if (vehicle->getRegistrationStatus() == Vehicle::kBlacklisted) reasons.push_back("blacklisted vehicle");
    if (repeatOffender) reasons.push_back("repeat offender (" + std::to_string(count) + " violations)");
    if (!reasons.empty())
        system.raiseAlert(SecurityAlert::kViolationEscalation,
                          "Violation " + violation->getViolationId() + " by " + vehicle->getLicensePlate() + " at " +
                              location + ": " + TextUtil::join(reasons, ", ") + ".");
    return violation;
}

// ------------------------------------------------------- FR-31 at the gate ---
std::shared_ptr<VisitorPermit> SecurityPersonnel::registerVisitorAtGate(
    const std::string& visitorId, const std::string& name, const std::string& phone, const std::string& plate,
    const std::string& hostDepartment, const std::string& purpose, Clock::TimePoint from, Clock::TimePoint to) {
    ParkingSystem& system = ParkingSystem::current();
    auto visitor = system.findVisitor(visitorId);
    if (!visitor) visitor = std::make_shared<Visitor>(TextUtil::trim(visitorId), TextUtil::trim(name), TextUtil::trim(phone));
    visitor->setFullName(TextUtil::trim(name));
    visitor->setPhone(TextUtil::trim(phone));
    visitor->setPlateNumber(plate);
    visitor->setHostDepartment(TextUtil::trim(hostDepartment));
    visitor->setPurpose(TextUtil::trim(purpose));
    // Creates a Pending request for the visitor-management workflow (AT-31).
    return visitor->submitRequest(from, to);
}

void SecurityPersonnel::receiveAlert(const std::shared_ptr<SecurityAlert>& alert) {
    if (std::find(alerts_.begin(), alerts_.end(), alert) == alerts_.end()) alerts_.push_back(alert);
}
