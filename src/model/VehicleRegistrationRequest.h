#pragma once
// ---------------------------------------------------------------------------
// Class diagram: VehicleRegistrationRequest
//
// Lifecycle follows the "Vehicle Registration" state diagram:
//   Draft -> PaymentPending -> (PaymentFailed -> retry) -> PendingReview
//         -> Approved | Rejected
// Extra operations (all taken from SD-02 / SD-04 / the state diagram):
//   confirmFeePayment(method)  SD-02 "confirmFeePayment(method)"
//   reject(reason)             SD-04 "reject(adminId, reason)"
// ---------------------------------------------------------------------------
#include <memory>
#include <string>

class Vehicle;
class User;
class Payment;

class VehicleRegistrationRequest : public std::enable_shared_from_this<VehicleRegistrationRequest> {
public:
    static inline const std::string kDraft = "Draft";
    static inline const std::string kPaymentPending = "PaymentPending";
    static inline const std::string kPaymentFailed = "PaymentFailed";
    static inline const std::string kPendingReview = "PendingReview";
    static inline const std::string kApproved = "Approved";
    static inline const std::string kRejected = "Rejected";

    VehicleRegistrationRequest(std::string requestId, std::string plate, double fee);
    ~VehicleRegistrationRequest();

    // Moves a paid request into the admin review queue and saves the vehicle
    // with status "Pending Approval" (UC-02 step 5).
    bool submit();
    // Admin approval: the vehicle becomes Approved and is returned (SD-04).
    std::shared_ptr<Vehicle> markApproved();

    // SD-02: create the REGISTRATION_FEE Payment and process it through the gateway.
    bool confirmFeePayment(const std::string& method);
    // SD-04 alternative flow.
    void reject(const std::string& reason);

    const std::string& getRequestId() const { return requestId_; }
    const std::string& getPlateNumber() const { return plateNumber_; }
    const std::string& getLicenseDocRef() const { return licenseDocRef_; }
    double getFeeAmount() const { return feeAmount_; }
    const std::string& getStatus() const { return status_; }
    const std::string& getRejectionReason() const { return rejectionReason_; }
    void setLicenseDocRef(const std::string& ref) { licenseDocRef_ = ref; }

    // associations
    std::shared_ptr<Vehicle> getVehicle() const { return vehicle_; }
    void setVehicle(const std::shared_ptr<Vehicle>& vehicle) { vehicle_ = vehicle; }
    std::shared_ptr<User> getRequester() const { return requester_.lock(); }
    void setRequester(const std::shared_ptr<User>& user) { requester_ = user; }
    std::shared_ptr<Payment> getPayment() const { return payment_; }

private:
    std::string requestId_;
    std::string plateNumber_;
    std::string licenseDocRef_;
    double feeAmount_;
    std::string status_;
    std::string rejectionReason_;   // shown to the user in the rejection notification

    std::shared_ptr<Vehicle> vehicle_;
    std::weak_ptr<User> requester_;
    std::shared_ptr<Payment> payment_;

    friend class JsonDataStore;
};
