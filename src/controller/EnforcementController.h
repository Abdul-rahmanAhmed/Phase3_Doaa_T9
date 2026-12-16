#pragma once
// ---------------------------------------------------------------------------
// EnforcementController  (EXTRA - MVC controller)
// Security side: verify permits (FR-16/17, SD-01), UC-06 Log Parking
// Violation (FR-36..FR-40, SD-03), security alerts (FR-43/44).
// User side: UC-07 View / Pay Parking Fines (FR-41/42).
// ---------------------------------------------------------------------------
#include <memory>
#include <string>
#include <vector>

#include "ControllerContext.h"
#include "PaymentGateway.h"

class AuthController;
class Permit;
class Vehicle;
class Violation;
class Fine;
class Payment;
class SecurityAlert;

class EnforcementController {
public:
    EnforcementController(ControllerContext& context, AuthController& auth);

    // --- security officer ---------------------------------------------------------
    OpResult scanPermit(const std::string& credential, const std::string& method, std::shared_ptr<Permit>& permit);
    std::string describePermit(const Permit& permit) const;   // UR-SE-04: validity + vehicles
    // FR-37: registered vehicle + owner for a plate (nullptr if unregistered).
    std::shared_ptr<Vehicle> lookupVehicle(const std::string& plate) const;
    OpResult recordViolation(const std::string& plate, const std::string& type, const std::string& description,
                             const std::string& location, const std::string& evidencePath);
    std::vector<std::shared_ptr<SecurityAlert>> alerts() const;
    OpResult acknowledgeAlert(const std::string& alertId);

    // --- campus user --------------------------------------------------------------
    std::vector<std::shared_ptr<Fine>> myFines() const;
    OpResult payFines(const std::vector<std::string>& fineIds, const std::string& method,
                      PaymentGateway::SimulatedOutcome outcome, std::shared_ptr<Payment>& payment);

    std::string evidencePath(const Violation& violation) const;

private:
    ControllerContext& context_;
    AuthController& auth_;
};
