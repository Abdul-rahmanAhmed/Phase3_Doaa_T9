#pragma once
// ---------------------------------------------------------------------------
// VehicleController  (EXTRA - MVC controller)
// UC-02 Register Vehicle + UC-03 Pay Registration/Permit Fee (SD-02),
// "Manage Vehicle Profile".  A request stays a Draft held here until its
// fee is paid; if the payment is abandoned nothing is saved (UC-02 4a).
// ---------------------------------------------------------------------------
#include <memory>
#include <string>
#include <vector>

#include "ControllerContext.h"
#include "PaymentGateway.h"

class AuthController;
class Vehicle;
class VehicleRegistrationRequest;

class VehicleController {
public:
    VehicleController(ControllerContext& context, AuthController& auth);

    // Step 1: validate details + document and create the Draft request (FR-07..FR-10).
    OpResult startRegistration(const std::string& plate, const std::string& make, const std::string& model,
                               const std::string& color, const std::string& documentPath);
    std::shared_ptr<VehicleRegistrationRequest> draft() const { return draft_; }
    std::string feeBreakdown() const;   // UC-03 step 1

    // Step 2: pay through the (simulated) gateway; retry allowed after failure.
    OpResult payDraftFee(const std::string& method, PaymentGateway::SimulatedOutcome outcome);
    // Abandon the draft (payment cancelled) - nothing is saved.
    void cancelDraft();

    std::vector<std::shared_ptr<Vehicle>> myVehicles() const;
    std::vector<std::shared_ptr<VehicleRegistrationRequest>> myRequests() const;
    OpResult updateVehicleDetails(const std::string& vehicleId, const std::string& model, const std::string& color);

    // Validates type and size of a registration document (UC-02 2a).
    static OpResult validateDocument(const std::string& path);

private:
    ControllerContext& context_;
    AuthController& auth_;
    std::shared_ptr<VehicleRegistrationRequest> draft_;
};
