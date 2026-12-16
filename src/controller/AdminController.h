#pragma once
// ---------------------------------------------------------------------------
// AdminController  (EXTRA - MVC controller)  "Parking Admin Staff" features:
// approve/reject registrations (FR-13, SD-04), manage users, vehicles,
// permits (FR-45), zones/capacity/access rules (FR-46), manual gate override.
// Every operation checks that the session belongs to an Administrator (NFR-04).
// ---------------------------------------------------------------------------
#include <memory>
#include <string>
#include <vector>

#include "ControllerContext.h"

class AuthController;
class VehicleRegistrationRequest;

class AdminController {
public:
    AdminController(ControllerContext& context, AuthController& auth);

    std::vector<std::shared_ptr<VehicleRegistrationRequest>> requests() const;
    OpResult approveRequest(const std::string& requestId);
    OpResult rejectRequest(const std::string& requestId, const std::string& reason);
    std::string documentPath(const VehicleRegistrationRequest& request) const;

    OpResult setUserStatus(const std::string& userId, const std::string& status);
    // Approved <-> Blacklisted (blacklisting feeds FR-44 escalation).
    OpResult setVehicleBlacklisted(const std::string& vehicleId, bool blacklisted);
    OpResult managePermit(const std::string& permitId, const std::string& action);

    OpResult saveZone(const std::string& zoneId, const std::string& name, int capacity,
                      const std::vector<std::string>& categories, bool reservationEnabled);
    OpResult addZone(const std::string& zoneId, const std::string& name, int capacity,
                     const std::vector<std::string>& categories, bool reservationEnabled, double latitude,
                     double longitude);

    OpResult manualOverride(const std::string& gateId);

private:
    ControllerContext& context_;
    AuthController& auth_;
};
