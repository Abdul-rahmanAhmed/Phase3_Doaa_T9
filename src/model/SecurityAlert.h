#pragma once
// Class diagram: SecurityAlert  (SecurityAlert --> SecurityPersonnel via receiveAlert)
#include <memory>
#include <string>

#include "support/Clock.h"

class SecurityAlert : public std::enable_shared_from_this<SecurityAlert> {
public:
    static inline const std::string kUnauthorizedAccess = "UNAUTHORIZED_ACCESS";
    static inline const std::string kInvalidPermitUse = "EXPIRED_OR_REVOKED_PERMIT";
    static inline const std::string kViolationEscalation = "VIOLATION_ESCALATION";
    static inline const std::string kUnregisteredPlate = "UNREGISTERED_PLATE";

    static inline const std::string kNew = "New";
    static inline const std::string kRaised = "Raised";
    static inline const std::string kAcknowledged = "Acknowledged";

    SecurityAlert(std::string alertId, std::string alertType, std::string description);
    ~SecurityAlert();

    // Records the alert and dispatches it to every security officer.
    void raise();
    void acknowledge();

    const std::string& getAlertId() const { return alertId_; }
    const std::string& getAlertType() const { return alertType_; }
    Clock::TimePoint getCreatedAt() const { return createdAt_; }
    const std::string& getDescription() const { return description_; }
    const std::string& getStatus() const { return status_; }

private:
    std::string alertId_;
    std::string alertType_;
    Clock::TimePoint createdAt_;
    std::string description_;
    std::string status_;

    friend class JsonDataStore;
};
