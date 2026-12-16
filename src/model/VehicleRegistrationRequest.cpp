#include "VehicleRegistrationRequest.h"

#include "Notification.h"
#include "ParkingSystem.h"
#include "Payment.h"
#include "User.h"
#include "Vehicle.h"
#include "support/TextUtil.h"

#include <utility>

VehicleRegistrationRequest::VehicleRegistrationRequest(std::string requestId, std::string plate, double fee)
    : requestId_(std::move(requestId)),
      plateNumber_(TextUtil::normalizePlate(plate)),
      feeAmount_(fee),
      status_(kDraft) {}

VehicleRegistrationRequest::~VehicleRegistrationRequest() = default;

bool VehicleRegistrationRequest::confirmFeePayment(const std::string& method) {
    // State diagram: Draft/PaymentFailed --submit()/retryPayment()--> PaymentPending
    if (status_ != kDraft && status_ != kPaymentFailed) return false;
    ParkingSystem& system = ParkingSystem::current();
    status_ = kPaymentPending;

    payment_ = std::make_shared<Payment>(system.nextId("PAY"), Payment::kRegistrationFee, feeAmount_, method);
    payment_->setGateway(&system.paymentGateway());
    const bool paid = payment_->process();
    system.addPayment(payment_);   // every attempt is kept for auditing

    if (!paid) {
        status_ = kPaymentFailed;  // UC-02 4a: nothing is queued for review
        return false;
    }
    return submit();
}

bool VehicleRegistrationRequest::submit() {
    if (status_ == kPendingReview) return true;
    if (status_ != kPaymentPending || !payment_ || !payment_->isPaid() || !vehicle_) return false;
    const auto owner = requester_.lock();
    if (!owner) return false;

    ParkingSystem& system = ParkingSystem::current();
    status_ = kPendingReview;
    vehicle_->setRegistrationStatus(Vehicle::kPendingApproval);   // UC-02 step 5
    owner->addVehicle(vehicle_);
    system.addVehicle(vehicle_);
    system.addRequest(shared_from_this());
    system.notifyUser(owner,
                      "Request " + requestId_ + " for vehicle " + plateNumber_ +
                          " is Pending Approval. Fee paid: " + TextUtil::formatMoney(feeAmount_) + " (receipt " +
                          payment_->getPaymentId() + ").",
                      Notification::kPortal);
    return true;
}

std::shared_ptr<Vehicle> VehicleRegistrationRequest::markApproved() {
    if (status_ != kPendingReview || !vehicle_) return nullptr;
    status_ = kApproved;
    vehicle_->setRegistrationStatus(Vehicle::kApproved);
    return vehicle_;
}

void VehicleRegistrationRequest::reject(const std::string& reason) {
    status_ = kRejected;
    rejectionReason_ = reason;
    if (vehicle_) vehicle_->setRegistrationStatus(Vehicle::kRejected);
}
