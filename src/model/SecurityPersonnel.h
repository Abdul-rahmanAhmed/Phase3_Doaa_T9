#pragma once
// ---------------------------------------------------------------------------
// Class diagram: SecurityPersonnel  (generalization -> User) = "Campus Security"
//
// Notes:
//  * getCategory()/isAuthorizedForZone() overrides added (abstract in User).
//  * recordViolation() also takes location + evidenceRef (FR-38; SD-03
//    passes the evidence).
//  * registerVisitorAtGate() also takes the visitor's ID number, phone,
//    host department and purpose (FR-32 lists them as mandatory).
// ---------------------------------------------------------------------------
#include <memory>
#include <string>
#include <vector>

#include "User.h"

class Permit;
class Violation;
class VisitorPermit;
class SecurityAlert;

class SecurityPersonnel : public User {
public:
    SecurityPersonnel(std::string userId, std::string badgeNumber, std::string shift);
    ~SecurityPersonnel() override;

    std::string getCategory() const override;
    bool isAuthorizedForZone(const ParkingZone& zone) const override;

    std::shared_ptr<Permit> scanPermit(const std::string& credential, const std::string& method);
    std::shared_ptr<Violation> recordViolation(const std::string& plate, const std::string& type,
                                               const std::string& description,
                                               const std::string& location,
                                               const std::string& evidenceRef);
    std::shared_ptr<VisitorPermit> registerVisitorAtGate(
        const std::string& visitorId, const std::string& name, const std::string& phone,
        const std::string& plate, const std::string& hostDepartment, const std::string& purpose,
        Clock::TimePoint from, Clock::TimePoint to);
    void receiveAlert(const std::shared_ptr<SecurityAlert>& alert);

    const std::string& getBadgeNumber() const { return badgeNumber_; }
    const std::string& getShift() const { return shift_; }
    const std::vector<std::shared_ptr<SecurityAlert>>& getAlerts() const { return alerts_; }

private:
    std::string badgeNumber_;
    std::string shift_;
    std::vector<std::shared_ptr<SecurityAlert>> alerts_;   // association: receives alerts

    friend class JsonDataStore;
};
