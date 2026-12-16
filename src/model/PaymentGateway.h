#pragma once
// ---------------------------------------------------------------------------
// Class diagram: <<external>> PaymentGateway
// Adapter for the external payment provider (Fawry / card).  The provider
// is out of scope, so the adapter simulates it.  The payment dialog chooses
// the outcome to demonstrate success and failure paths (agreed with owner).
//
// Responses returned by getResponse():
//   "SUCCESS" | "DECLINED" | "FAILED" | "TIMEOUT"
// ---------------------------------------------------------------------------
#include <map>
#include <string>

class PaymentGateway {
public:
    enum class SimulatedOutcome {
        Approve,             // charge approved
        Decline,             // insufficient funds / card declined (UC-03 4a)
        TimeoutButCharged,   // gateway timed out but the charge went through (FR-12)
        TimeoutNotCharged,   // timed out, charge failed, automatic retry succeeds
        Unavailable          // every attempt times out and fails
    };

    explicit PaymentGateway(std::string gatewayName);
    virtual ~PaymentGateway();

    virtual std::string submitPayment(double amount, const std::string& paymentDetails);
    virtual std::string getResponse(const std::string& transactionRef);

    void setSimulatedOutcome(SimulatedOutcome outcome);
    SimulatedOutcome getSimulatedOutcome() const { return outcome_; }
    const std::string& getGatewayName() const { return gatewayName_; }
    // Number of real charges made (lets tests prove there is no duplicate charge).
    int chargedCount() const { return charged_; }

private:
    struct Transaction {
        std::string finalResponse;   // SUCCESS | DECLINED | FAILED
        bool timesOutFirst = false;
        int queries = 0;
    };

    std::string gatewayName_;
    SimulatedOutcome outcome_ = SimulatedOutcome::Approve;
    int submissionsForOutcome_ = 0;
    int sequence_ = 0;
    int charged_ = 0;
    std::map<std::string, Transaction> transactions_;
};
