#pragma once
// ---------------------------------------------------------------------------
// Class diagram: Administrator  (generalization -> User)  = "Parking Admin Staff"
//
// Notes:
//  * getCategory()/isAuthorizedForZone() overrides are added because User
//    declares them abstract; without them Administrator could not be
//    instantiated (the diagram omits them).
//  * generateTemporaryVisitorPass() also receives the zoneId chosen by the
//    admin (UC-08 step 3, SD-06 passes zoneId).
// ---------------------------------------------------------------------------
#include <memory>
#include <string>
#include <vector>

#include "User.h"

class VisitorPermit;

class Administrator : public User {
public:
    Administrator(std::string userId, std::string employeeId, std::string adminRole);
    ~Administrator() override;

    std::string getCategory() const override;
    bool isAuthorizedForZone(const ParkingZone& zone) const override;

    bool approveVehicleRequest(const std::string& requestId);
    bool rejectVehicleRequest(const std::string& requestId, const std::string& reason);
    bool manageZone(const std::string& zoneId, int capacity, const std::vector<std::string>& categories);
    bool managePermit(const std::string& permitId, const std::string& action);
    bool updateUserAuthorization(const std::string& userId, const std::string& status);
    std::shared_ptr<VisitorPermit> generateTemporaryVisitorPass(const std::string& visitorId,
                                                                Clock::TimePoint from,
                                                                Clock::TimePoint to,
                                                                const std::string& zoneId);
    bool performManualOverride(const std::string& gateId);

    const std::string& getEmployeeId() const { return employeeId_; }
    const std::string& getAdminRole() const { return adminRole_; }

    // managePermit() actions
    static inline const std::string kRevoke = "revoke";
    static inline const std::string kReactivate = "reactivate";
    static inline const std::string kRenew = "renew";

private:
    std::string employeeId_;
    std::string adminRole_;

    friend class JsonDataStore;
};
