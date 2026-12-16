// Implementation of the access-control classes of the class diagram:
// PermitVerifier, GateBarrier, AccessLog and SecurityAlert (SD-01).
#include "AccessLog.h"
#include "GateBarrier.h"
#include "ParkingSpace.h"
#include "ParkingSystem.h"
#include "ParkingZone.h"
#include "PermitVerifier.h"
#include "SecurityAlert.h"
#include "SecurityPersonnel.h"
#include "UniversityPermit.h"
#include "User.h"
#include "VisitorPermit.h"
#include "support/ParkingRules.h"

#include <utility>

// =========================================================== PermitVerifier ==
PermitVerifier::PermitVerifier(int failedAttemptLimit) : failedAttemptLimit_(failedAttemptLimit) {}

PermitVerifier::~PermitVerifier() = default;

std::shared_ptr<Permit> PermitVerifier::verifyByRFID(const std::string& cardId) {
    auto permit = ParkingSystem::current().findUniversityPermitByRfid(cardId);
    if (!permit) {
        lastDenialReason_ = "No permit is linked to RFID card \"" + cardId + "\".";
        return nullptr;
    }
    lastDenialReason_.clear();
    return permit;
}

std::shared_ptr<Permit> PermitVerifier::verifyByQR(const std::string& qrCode) {
    if (!Permit::hasValidQrSignature(qrCode)) {
        lastDenialReason_ = "The QR code is not a genuine Erkenly pass.";
        return nullptr;
    }
    auto permit = ParkingSystem::current().findPermitByQr(qrCode);
    if (!permit) {
        lastDenialReason_ = "The QR code does not match any issued permit.";
        return nullptr;
    }
    lastDenialReason_.clear();
    return permit;
}

bool PermitVerifier::checkRestrictions(Permit& permit, const ParkingZone& zone) {
    ParkingSystem& system = ParkingSystem::current();
    const auto now = Clock::now();

    // FR-18: validity first.
    if (!permit.validateAccess(now)) {
        const auto& status = permit.getStatus();
        if (status == Permit::kExpired || (status == Permit::kActive && now >= permit.getExpiryDate()))
            lastDenialReason_ = "Permit " + permit.getPermitId() + " has expired.";
        else if (status == Permit::kRevoked)
            lastDenialReason_ = "Permit " + permit.getPermitId() + " has been revoked.";
        else if (status == Permit::kSuspended)
            lastDenialReason_ = "Permit " + permit.getPermitId() + " is suspended because of overdue fines.";
        else if (status == Permit::kPending)
            lastDenialReason_ = "Visitor pass " + permit.getPermitId() + " has not been issued yet.";
        else
            lastDenialReason_ = "Permit " + permit.getPermitId() + " is outside its valid access period.";
        return false;
    }

    if (dynamic_cast<UniversityPermit*>(&permit) != nullptr) {
        const auto holder = system.holderOf(permit);
        if (!holder) {
            lastDenialReason_ = "No account is linked to this permit.";
            return false;
        }
        if (!holder->isActive()) {
            lastDenialReason_ = "The account of " + holder->getFullName() + " is " + holder->getAccountStatus() + ".";
            return false;
        }
        if (system.hasOverdueFines(*holder)) {   // UC-07: permit suspension
            permit.suspend();
            lastDenialReason_ = "Permit " + permit.getPermitId() + " is suspended because of overdue fines.";
            return false;
        }
        // FR-19 / FR-25: category rules configured by the administrator.
        if (!holder->isAuthorizedForZone(zone)) {
            lastDenialReason_ = holder->getCategory() + " permits are not allowed in " + zone.getName() + ".";
            return false;
        }
    } else if (auto* visitorPermit = dynamic_cast<VisitorPermit*>(&permit)) {
        const auto passZone = visitorPermit->getZone();
        if (!zone.allowsCategory(ParkingRules::kVisitor) || !passZone || passZone->getZoneId() != zone.getZoneId()) {
            lastDenialReason_ = "Visitor pass " + permit.getPermitId() + " is only valid for " +
                                (passZone ? passZone->getName() : std::string("its assigned zone")) + ".";
            return false;
        }
    }
    lastDenialReason_.clear();
    return true;
}

void PermitVerifier::handleFailedAttempt(const std::string& credential) {
    ++failedAttempts_;
    if (failedAttempts_ >= failedAttemptLimit_) {   // FR-43 / SD-01 opt
        ParkingSystem::current().raiseAlert(
            SecurityAlert::kUnauthorizedAccess,
            std::to_string(failedAttempts_) + " consecutive failed permit verification attempts. Last credential: \"" +
                credential + "\".");
        failedAttempts_ = 0;
    }
}

bool PermitVerifier::reportInvalidPermitUse(const Permit& permit, const std::string& where) {
    const auto& status = permit.getStatus();
    const bool expired = status == Permit::kExpired ||
                         (status != Permit::kRevoked && Clock::now() >= permit.getExpiryDate());
    if (!expired && status != Permit::kRevoked) return false;
    ParkingSystem::current().raiseAlert(SecurityAlert::kInvalidPermitUse,
                                        "Attempt to use " + std::string(expired ? "expired" : "revoked") + " permit " +
                                            permit.getPermitId() + " (" + where + ").");
    return true;
}

// ============================================================== GateBarrier ==
GateBarrier::GateBarrier(std::string gateId, std::string location)
    : gateId_(std::move(gateId)),
      location_(std::move(location)),
      gateStatus_(kClosed),
      verifier_(std::make_shared<PermitVerifier>(ParkingRules::kVerifierFailedAttemptLimit)) {}

GateBarrier::~GateBarrier() = default;

void GateBarrier::openGate() { gateStatus_ = kOpen; }

void GateBarrier::closeGate() { gateStatus_ = kClosed; }

bool GateBarrier::scanCredential(const std::string& credential, const std::string& method) {
    ParkingSystem& system = ParkingSystem::current();
    const auto zone = zone_.lock();
    if (!zone) {
        lastMessage_ = "Gate " + gateId_ + " is not attached to a parking zone.";
        return false;
    }
    auto deny = [&](const std::string& reason) {
        AccessLog log(system.nextId("LOG"), AccessLog::kDenied, method);
        log.setResult("Gate " + gateId_ + " (" + zone->getName() + "): " + reason);
        log.record();
        lastMessage_ = "ACCESS DENIED - " + reason;
        return false;
    };

    // alt [RFID] verifyByRFID / [QR] verifyByQR
    const auto permit = method == "RFID" ? verifier_->verifyByRFID(credential) : verifier_->verifyByQR(credential);
    if (!permit) {   // alt [No matching permit]
        const std::string reason = verifier_->getLastDenialReason();
        verifier_->handleFailedAttempt(credential);
        return deny(reason);
    }

    if (!verifier_->checkRestrictions(*permit, *zone)) {   // [Permit invalid OR access denied]
        const std::string reason = verifier_->getLastDenialReason();
        verifier_->handleFailedAttempt(credential);
        verifier_->reportInvalidPermitUse(*permit, "gate " + gateId_);
        return deny(reason);
    }

    // [Permit valid & zone access allowed]
    std::string reason;
    const auto space = system.recordEntry(*zone, *permit, reason);   // updateOccupancy(+1)
    if (!space) return deny(reason);

    openGate();
    const auto holder = system.holderOf(*permit);
    AccessLog log(system.nextId("LOG"), AccessLog::kEntry, method);
    log.setResult("Gate " + gateId_ + " (" + zone->getName() + "): permit " + permit->getPermitId() +
                  (holder ? " - " + holder->getFullName() : std::string(" - visitor")) + " -> space " +
                  space->getSpaceNumber());
    log.record();
    verifier_->resetFailedAttempts();
    lastMessage_ = "ACCESS GRANTED - permit " + permit->getPermitId() + ", park in space " + space->getSpaceNumber() +
                   " of " + zone->getName() + ".";
    closeGate();   // the barrier closes after the vehicle passes
    return true;
}

bool GateBarrier::scanExit(const std::string& credential, const std::string& method) {
    ParkingSystem& system = ParkingSystem::current();
    const auto zone = zone_.lock();
    const auto permit = method == "RFID" ? verifier_->verifyByRFID(credential) : verifier_->verifyByQR(credential);
    if (!permit) {
        lastMessage_ = "EXIT NOT RECORDED - " + verifier_->getLastDenialReason();
        return false;
    }
    std::string reason;
    if (!system.recordExit(*permit, reason)) {   // updateOccupancy(-1)
        lastMessage_ = "EXIT NOT RECORDED - " + reason;
        return false;
    }
    openGate();
    AccessLog log(system.nextId("LOG"), AccessLog::kExit, method);
    log.setResult("Gate " + gateId_ + " (" + (zone ? zone->getName() : std::string("?")) + "): permit " +
                  permit->getPermitId() + " left");
    log.record();
    lastMessage_ = "EXIT RECORDED - permit " + permit->getPermitId() + ".";
    closeGate();
    return true;
}

// ================================================================ AccessLog ==
AccessLog::AccessLog(std::string logId, std::string eventType, std::string method)
    : logId_(std::move(logId)), eventType_(std::move(eventType)), method_(std::move(method)) {}

AccessLog::~AccessLog() = default;

void AccessLog::record() {
    timestamp_ = Clock::now();
    ParkingSystem::current().appendAccessLog(*this);
}

std::vector<AccessLog> AccessLog::getEventsByPeriod(Clock::TimePoint start, Clock::TimePoint end) {
    std::vector<AccessLog> events;
    for (const auto& log : ParkingSystem::current().accessLogs())
        if (log.getTimestamp() >= start && log.getTimestamp() <= end) events.push_back(log);
    return events;
}

// ============================================================ SecurityAlert ==
SecurityAlert::SecurityAlert(std::string alertId, std::string alertType, std::string description)
    : alertId_(std::move(alertId)),
      alertType_(std::move(alertType)),
      createdAt_(Clock::now()),
      description_(std::move(description)),
      status_(kNew) {}

SecurityAlert::~SecurityAlert() = default;

void SecurityAlert::raise() {
    ParkingSystem& system = ParkingSystem::current();
    status_ = kRaised;
    createdAt_ = Clock::now();
    system.addAlert(shared_from_this());
    for (const auto& officer : system.securityPersonnel()) officer->receiveAlert(shared_from_this());
}

void SecurityAlert::acknowledge() { status_ = kAcknowledged; }
