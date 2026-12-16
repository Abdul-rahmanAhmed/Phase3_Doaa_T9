#pragma once
// ---------------------------------------------------------------------------
// Class diagram: Payment   (Payment --> <<external>> PaymentGateway)
// process() implements SD-02:  loop [gateway timeout & retries < 3]
//   submitPayment() -> transactionRef ; opt [no response yet] getResponse()
//   updateStatus(gatewayResponse)
// FR-12: after a timeout the transaction status is queried BEFORE another
// attempt, so a charge that actually succeeded is never repeated.
// ---------------------------------------------------------------------------
#include <string>

#include "support/Clock.h"

class PaymentGateway;

class Payment {
public:
    static inline const std::string kInitiated = "Initiated";
    static inline const std::string kPending = "Pending";
    static inline const std::string kPaid = "Paid";
    static inline const std::string kDeclined = "Declined";
    static inline const std::string kFailed = "Failed";

    static inline const std::string kRegistrationFee = "REGISTRATION_FEE";
    static inline const std::string kFinePayment = "FINE_PAYMENT";

    Payment(std::string paymentId, std::string purpose, double amount, std::string method);
    ~Payment();

    bool process();
    void updateStatus(const std::string& gatewayResponse);

    const std::string& getPaymentId() const { return paymentId_; }
    const std::string& getPaymentPurpose() const { return paymentPurpose_; }
    double getAmount() const { return amount_; }
    const std::string& getMethod() const { return method_; }
    const std::string& getStatus() const { return status_; }
    const std::string& getTransactionRef() const { return transactionRef_; }
    Clock::TimePoint getTimestamp() const { return timestamp_; }
    int getAttempts() const { return attempts_; }
    bool isPaid() const { return status_ == kPaid; }

    void setGateway(PaymentGateway* gateway) { gateway_ = gateway; }

    // Printable receipt (UC-03 step 6, FR-42).
    std::string receiptText() const;

private:
    std::string paymentId_;
    std::string paymentPurpose_;
    double amount_;
    std::string method_;
    std::string status_;
    std::string transactionRef_;
    Clock::TimePoint timestamp_{};
    int attempts_ = 0;

    PaymentGateway* gateway_ = nullptr;   // non-owning; owned by ParkingSystem

    friend class JsonDataStore;
};
