#include "VehicleController.h"

#include "AuthController.h"
#include "ParkingSystem.h"
#include "Payment.h"
#include "User.h"
#include "Vehicle.h"
#include "VehicleRegistrationRequest.h"
#include "support/DomainError.h"
#include "support/ParkingRules.h"
#include "support/TextUtil.h"

#include <filesystem>

namespace fs = std::filesystem;

VehicleController::VehicleController(ControllerContext& context, AuthController& auth)
    : context_(context), auth_(auth) {}

OpResult VehicleController::validateDocument(const std::string& path) {
    if (TextUtil::trim(path).empty()) return OpResult::failure("Upload a copy of the vehicle registration license.");
    if (!ParkingRules::isAcceptedDocumentExtension(path))
        return OpResult::failure("Unsupported file type. Upload the license as PDF, JPG or PNG.");
    std::error_code error;
    const auto size = fs::file_size(fs::u8path(path), error);
    if (error) return OpResult::failure("The document could not be read. Please choose it again.");
    if (size == 0) return OpResult::failure("The document is empty or unreadable.");
    if (static_cast<long long>(size) > ParkingRules::kMaxDocumentBytes)
        return OpResult::failure("The document is larger than the " +
                                 std::to_string(ParkingRules::kMaxDocumentBytes / (1024 * 1024)) + " MB limit.");
    return OpResult::success();
}

OpResult VehicleController::startRegistration(const std::string& plate, const std::string& make,
                                              const std::string& model, const std::string& color,
                                              const std::string& documentPath) {
    const auto user = auth_.currentUser();
    if (!user) return OpResult::failure("Please log in first.");
    cancelDraft();

    const OpResult document = validateDocument(documentPath);
    if (!document.ok) return document;

    std::string reference;
    try {
        reference = context_.importFile(documentPath, "documents", context_.system().nextId("DOC"));
        draft_ = user->submitVehicleRegistration(plate, make, model, color, reference);
    } catch (const DomainError& error) {
        context_.removeFile(reference);
        return OpResult::failure(error.what());
    } catch (const std::exception& error) {
        context_.removeFile(reference);
        return OpResult::failure(std::string("Could not store the document: ") + error.what());
    }
    return OpResult::success("Details are valid. Pay the registration fee to submit the request.");
}

std::string VehicleController::feeBreakdown() const {
    const auto user = auth_.currentUser();
    if (!draft_ || !user) return {};
    return "Vehicle registration / permit fee\n"
           "  Category : " + user->getCategory() + "\n"
           "  Vehicle  : " + draft_->getPlateNumber() + "\n"
           "  Amount   : " + TextUtil::formatMoney(draft_->getFeeAmount());
}

OpResult VehicleController::payDraftFee(const std::string& method, PaymentGateway::SimulatedOutcome outcome) {
    if (!draft_) return OpResult::failure("There is no registration waiting for payment.");
    ParkingSystem& system = context_.system();
    system.paymentGateway().setSimulatedOutcome(outcome);
    const bool submitted = draft_->confirmFeePayment(method);
    const auto payment = draft_->getPayment();
    context_.commit();   // the payment attempt is recorded either way

    if (submitted) {
        const std::string message = "Payment approved. Request " + draft_->getRequestId() + " for " +
                                    draft_->getPlateNumber() + " is Pending Approval.\n\n" +
                                    (payment ? payment->receiptText() : std::string());
        draft_.reset();
        return OpResult::success(message);
    }
    std::string reason = payment ? payment->getStatus() : std::string("Failed");
    if (reason == Payment::kDeclined) reason = "the card was declined (insufficient funds)";
    else if (reason == Payment::kFailed) reason = "the gateway did not complete the payment after " +
                                                  std::to_string(payment ? payment->getAttempts() : 0) + " attempt(s)";
    return OpResult::failure("Payment failed: " + reason + ". You can retry or cancel the registration.");
}

void VehicleController::cancelDraft() {
    if (!draft_) return;
    if (draft_->getStatus() != VehicleRegistrationRequest::kPendingReview) context_.removeFile(draft_->getLicenseDocRef());
    draft_.reset();
}

std::vector<std::shared_ptr<Vehicle>> VehicleController::myVehicles() const {
    const auto user = auth_.currentUser();
    return user ? user->getVehicles() : std::vector<std::shared_ptr<Vehicle>>{};
}

std::vector<std::shared_ptr<VehicleRegistrationRequest>> VehicleController::myRequests() const {
    std::vector<std::shared_ptr<VehicleRegistrationRequest>> result;
    const auto user = auth_.currentUser();
    if (!user) return result;
    for (const auto& request : context_.system().requests())
        if (request->getRequester() == user) result.push_back(request);
    return result;
}

OpResult VehicleController::updateVehicleDetails(const std::string& vehicleId, const std::string& model,
                                                  const std::string& color) {
    const auto user = auth_.currentUser();
    if (!user) return OpResult::failure("Please log in first.");
    for (const auto& vehicle : user->getVehicles()) {
        if (vehicle->getVehicleId() != vehicleId) continue;
        if (!vehicle->updateDetails(model, color)) return OpResult::failure("Model and colour cannot be empty.");
        context_.commit();
        return OpResult::success("Vehicle details updated.");
    }
    return OpResult::failure("Vehicle not found on your account.");
}
