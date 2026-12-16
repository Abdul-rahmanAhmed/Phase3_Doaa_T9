#include "AdminController.h"

#include "Administrator.h"
#include "AuthController.h"
#include "GateBarrier.h"
#include "Notification.h"
#include "ParkingSystem.h"
#include "ParkingZone.h"
#include "Vehicle.h"
#include "VehicleRegistrationRequest.h"
#include "support/TextUtil.h"

namespace {
const char* kNotAdmin = "Only parking administrators can perform this action.";
}

AdminController::AdminController(ControllerContext& context, AuthController& auth) : context_(context), auth_(auth) {}

std::vector<std::shared_ptr<VehicleRegistrationRequest>> AdminController::requests() const {
    return context_.system().requests();
}

OpResult AdminController::approveRequest(const std::string& requestId) {
    const auto admin = auth_.currentAdmin();
    if (!admin) return OpResult::failure(kNotAdmin);
    if (!admin->approveVehicleRequest(requestId)) return OpResult::failure("Only requests pending review can be approved.");
    context_.commit();
    return OpResult::success("Request " + requestId + " approved. The permit is linked to the owner's RFID card and has a "
                             "unique QR code.");
}

OpResult AdminController::rejectRequest(const std::string& requestId, const std::string& reason) {
    const auto admin = auth_.currentAdmin();
    if (!admin) return OpResult::failure(kNotAdmin);
    if (TextUtil::trim(reason).empty()) return OpResult::failure("Enter a reason for the rejection.");
    if (!admin->rejectVehicleRequest(requestId, reason)) return OpResult::failure("Only requests pending review can be rejected.");
    context_.commit();
    return OpResult::success("Request " + requestId + " rejected and the owner notified.");
}

std::string AdminController::documentPath(const VehicleRegistrationRequest& request) const {
    return context_.absolutePath(request.getLicenseDocRef());
}

OpResult AdminController::setUserStatus(const std::string& userId, const std::string& status) {
    const auto admin = auth_.currentAdmin();
    if (!admin) return OpResult::failure(kNotAdmin);
    if (!admin->updateUserAuthorization(userId, status))
        return OpResult::failure("The status could not be changed (you cannot deactivate your own account).");
    context_.commit();
    return OpResult::success("Account status updated to " + status + ".");
}

OpResult AdminController::setVehicleBlacklisted(const std::string& vehicleId, bool blacklisted) {
    const auto admin = auth_.currentAdmin();
    if (!admin) return OpResult::failure(kNotAdmin);
    const auto vehicle = context_.system().findVehicleById(vehicleId);
    if (!vehicle) return OpResult::failure("Vehicle not found.");
    const auto& status = vehicle->getRegistrationStatus();
    if (blacklisted && status != Vehicle::kApproved) return OpResult::failure("Only approved vehicles can be blacklisted.");
    if (!blacklisted && status != Vehicle::kBlacklisted) return OpResult::failure("The vehicle is not blacklisted.");
    vehicle->setRegistrationStatus(blacklisted ? Vehicle::kBlacklisted : Vehicle::kApproved);
    context_.system().notifyUser(vehicle->getOwner(),
                                 "Vehicle " + vehicle->getLicensePlate() + " is now " + vehicle->getRegistrationStatus() + ".",
                                 Notification::kPortal);
    context_.commit();
    return OpResult::success("Vehicle " + vehicle->getLicensePlate() + " is now " + vehicle->getRegistrationStatus() + ".");
}

OpResult AdminController::managePermit(const std::string& permitId, const std::string& action) {
    const auto admin = auth_.currentAdmin();
    if (!admin) return OpResult::failure(kNotAdmin);
    if (!admin->managePermit(permitId, action))
        return OpResult::failure("The action \"" + action + "\" is not possible for permit " + permitId + " in its current state.");
    context_.commit();
    return OpResult::success("Permit " + permitId + ": " + action + " done.");
}

OpResult AdminController::saveZone(const std::string& zoneId, const std::string& name, int capacity,
                                   const std::vector<std::string>& categories, bool reservationEnabled) {
    const auto admin = auth_.currentAdmin();
    if (!admin) return OpResult::failure(kNotAdmin);
    const auto zone = context_.system().findZone(zoneId);
    if (!zone) return OpResult::failure("Zone not found.");
    if (TextUtil::trim(name).empty()) return OpResult::failure("The zone needs a name.");
    if (categories.empty()) return OpResult::failure("Allow at least one user category.");
    if (!admin->manageZone(zoneId, capacity, categories))
        return OpResult::failure("Capacity can only be reduced by removing free, unreserved spaces at the end of the zone.");
    zone->setName(TextUtil::trim(name));
    zone->setReservationEnabled(reservationEnabled);
    context_.commit();
    return OpResult::success("Zone " + zone->getName() + " saved.");
}

OpResult AdminController::addZone(const std::string& zoneId, const std::string& name, int capacity,
                                  const std::vector<std::string>& categories, bool reservationEnabled, double latitude,
                                  double longitude) {
    const auto admin = auth_.currentAdmin();
    if (!admin) return OpResult::failure(kNotAdmin);
    ParkingSystem& system = context_.system();
    const std::string id = TextUtil::toUpper(TextUtil::trim(zoneId));
    if (id.empty() || TextUtil::trim(name).empty()) return OpResult::failure("Enter a zone ID and a name.");
    if (system.findZone(id)) return OpResult::failure("A zone with ID " + id + " already exists.");
    if (capacity < 1) return OpResult::failure("Capacity must be at least 1.");
    if (categories.empty()) return OpResult::failure("Allow at least one user category.");

    auto zone = std::make_shared<ParkingZone>(id, TextUtil::trim(name), capacity);
    zone->setAccessRules(categories);
    zone->setReservationEnabled(reservationEnabled);
    zone->setLocation(latitude, longitude);
    // Gate ID like "G-E1" for zone "Z-E"; a counter keeps it unique across zones.
    const auto dash = id.find('-');
    const std::string suffix = dash == std::string::npos ? id : id.substr(dash + 1);
    std::string gateId;
    for (int number = 1; gateId.empty() || system.findGate(gateId); ++number)
        gateId = "G-" + suffix + std::to_string(number);
    zone->addGate(std::make_shared<GateBarrier>(gateId, TextUtil::trim(name) + " entrance"));
    system.addZone(zone);
    system.syncSensors();
    context_.commit();
    return OpResult::success("Zone " + zone->getName() + " created with " + std::to_string(capacity) + " spaces and gate " +
                             zone->getGates().front()->getGateId() + ".");
}

OpResult AdminController::manualOverride(const std::string& gateId) {
    const auto admin = auth_.currentAdmin();
    if (!admin) return OpResult::failure(kNotAdmin);
    if (!admin->performManualOverride(gateId)) return OpResult::failure("Gate not found.");
    context_.commit();
    return OpResult::success("Gate " + gateId + " opened manually. The override was logged.");
}
