#include "EnforcementController.h"

#include "AuthController.h"
#include "Fine.h"
#include "ParkingSystem.h"
#include "ParkingZone.h"
#include "Payment.h"
#include "SecurityAlert.h"
#include "SecurityPersonnel.h"
#include "UniversityPermit.h"
#include "User.h"
#include "Vehicle.h"
#include "Violation.h"
#include "Visitor.h"
#include "VisitorPermit.h"
#include "support/DomainError.h"
#include "support/TextUtil.h"

EnforcementController::EnforcementController(ControllerContext& context, AuthController& auth)
    : context_(context), auth_(auth) {}

// ------------------------------------------------------------ verification ---
OpResult EnforcementController::scanPermit(const std::string& credential, const std::string& method,
                                           std::shared_ptr<Permit>& permit) {
    const auto officer = auth_.currentOfficer();
    if (!officer) return OpResult::failure("Only security personnel can verify permits.");
    if (TextUtil::trim(credential).empty()) return OpResult::failure("Scan or enter a credential first.");
    permit = officer->scanPermit(TextUtil::trim(credential), method);
    context_.commit();   // failed attempts may have raised an alert
    if (!permit) return OpResult::failure("No permit found: " + context_.system().handheldVerifier().getLastDenialReason());
    if (!permit->isValid()) return OpResult::failure("Permit " + permit->getPermitId() + " is NOT valid (" + permit->getStatus() + ").");
    return OpResult::success("Permit " + permit->getPermitId() + " is VALID.");
}

std::string EnforcementController::describePermit(const Permit& permit) const {
    ParkingSystem& system = context_.system();
    std::string text = "Permit ID     : " + permit.getPermitId() + "\n" +
                       "Type          : " + permit.getCredentialType() + "\n" +
                       "Status        : " + permit.getStatus() + (permit.isValid() ? "  (valid now)" : "  (NOT valid now)") +
                       "\n" + "Issued        : " + Clock::format(permit.getIssueDate()) + "\n" +
                       "Expires       : " + Clock::format(permit.getExpiryDate()) + "\n";
    if (const auto* university = dynamic_cast<const UniversityPermit*>(&permit)) {
        text += "RFID card     : " + university->getRfidCardId() + "\n";
        if (const auto holder = system.holderOf(permit)) {
            text += "Holder        : " + holder->getFullName() + " (" + holder->getCategory() + ", " +
                    holder->getUniversityId() + ")\n";
            text += "Account       : " + holder->getAccountStatus() + "\n";
            text += "Vehicles      :\n";
            for (const auto& vehicle : holder->getVehicles())
                if (vehicle->getPermit().get() == &permit)
                    text += "  - " + vehicle->getLicensePlate() + "  " + vehicle->getMake() + " " + vehicle->getModel() +
                            ", " + vehicle->getColor() + "  [" + vehicle->getRegistrationStatus() + "]\n";
        }
    } else if (const auto* pass = dynamic_cast<const VisitorPermit*>(&permit)) {
        const auto visitor = pass->getVisitor();
        const auto zone = pass->getZone();
        text += "Visitor       : " + (visitor ? visitor->getFullName() + " (ID " + visitor->getVisitorId() + ")" : "?") + "\n";
        text += "Vehicle plate : " + pass->getVisitorPlate() + "\n";
        text += "Valid         : " + Clock::format(pass->getValidFrom()) + "  ->  " + Clock::format(pass->getValidTo()) + "\n";
        text += "Zone          : " + (zone ? zone->getName() : std::string("-")) + "\n";
    }
    return text;
}

// --------------------------------------------------------------- violations ---
std::shared_ptr<Vehicle> EnforcementController::lookupVehicle(const std::string& plate) const {
    return context_.system().findVehicleByPlate(plate);
}

OpResult EnforcementController::recordViolation(const std::string& plate, const std::string& type,
                                                const std::string& description, const std::string& location,
                                                const std::string& evidencePath) {
    const auto officer = auth_.currentOfficer();
    if (!officer) return OpResult::failure("Only authorized security personnel can record violations.");   // AT-36
    if (TextUtil::trim(evidencePath).empty()) return OpResult::failure("Attach photographic evidence.");

    std::string reference;
    try {
        reference = context_.importFile(evidencePath, "evidence", context_.system().nextId("EVD"));
        const auto violation = officer->recordViolation(plate, type, description, location, reference);
        context_.commit();
        std::string message = "Violation " + violation->getViolationId() + " recorded for " + violation->getPlateNumber() + ".";
        if (const auto fine = violation->getFine())
            message += "\nFine " + fine->getFineId() + ": " + TextUtil::formatMoney(fine->getAmount()) + " (Unpaid), due " +
                       Clock::format(fine->getDueDate()) + ".\nThe owner was notified by SMS and on the portal.";
        else
            message += "\nThe vehicle is NOT registered: a security alert was raised for on-site immobilization.";
        return OpResult::success(message);
    } catch (const DomainError& error) {
        context_.removeFile(reference);
        return OpResult::failure(error.what());
    } catch (const std::exception& error) {
        context_.removeFile(reference);
        return OpResult::failure(std::string("Could not store the evidence photo: ") + error.what());
    }
}

std::vector<std::shared_ptr<SecurityAlert>> EnforcementController::alerts() const { return context_.system().alerts(); }

OpResult EnforcementController::acknowledgeAlert(const std::string& alertId) {
    if (!auth_.currentOfficer() && !auth_.currentAdmin()) return OpResult::failure("Not authorized.");
    const auto alert = context_.system().findAlert(alertId);
    if (!alert) return OpResult::failure("Alert not found.");
    alert->acknowledge();
    context_.commit();
    return OpResult::success("Alert " + alertId + " acknowledged.");
}

// ------------------------------------------------------------------- fines ---
std::vector<std::shared_ptr<Fine>> EnforcementController::myFines() const {
    const auto user = auth_.currentUser();
    return user ? user->viewFines() : std::vector<std::shared_ptr<Fine>>{};
}

OpResult EnforcementController::payFines(const std::vector<std::string>& fineIds, const std::string& method,
                                         PaymentGateway::SimulatedOutcome outcome, std::shared_ptr<Payment>& payment) {
    const auto user = auth_.currentUser();
    if (!user) return OpResult::failure("Please log in first.");
    try {
        context_.system().paymentGateway().setSimulatedOutcome(outcome);
        payment = user->payFines(fineIds, method);
        context_.commit();
        if (payment->isPaid()) return OpResult::success("Payment successful.\n\n" + payment->receiptText());
        return OpResult::failure("Payment " + payment->getStatus() + ". The fine(s) remain unpaid; you can retry.");
    } catch (const DomainError& error) {
        return OpResult::failure(error.what());
    }
}

std::string EnforcementController::evidencePath(const Violation& violation) const {
    return context_.absolutePath(violation.getEvidenceRef());
}
