// Implementation of the enforcement and payment classes of the class diagram:
// Violation, Fine, Payment and <<external>> PaymentGateway (SD-02, SD-03).
#include "Fine.h"
#include "Notification.h"
#include "ParkingSystem.h"
#include "Payment.h"
#include "PaymentGateway.h"
#include "User.h"
#include "Vehicle.h"
#include "Violation.h"
#include "support/ParkingRules.h"
#include "support/TextUtil.h"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <utility>

// ================================================================ Violation ==
Violation::Violation(std::string violationId, std::string type, std::string location)
    : violationId_(std::move(violationId)),
      violationType_(TextUtil::trim(type)),
      location_(TextUtil::trim(location)) {}

Violation::~Violation() = default;

void Violation::setPlateNumber(const std::string& plate) { plateNumber_ = TextUtil::normalizePlate(plate); }

bool Violation::record() {
    // FR-38: category, location and photographic evidence are mandatory.
    if (plateNumber_.empty() || !ParkingRules::isKnownViolationType(violationType_) || location_.empty() ||
        TextUtil::trim(evidenceRef_).empty())
        return false;
    recordedAt_ = Clock::now();
    return true;
}

std::shared_ptr<Fine> Violation::generateFine(double amount) {
    ParkingSystem& system = ParkingSystem::current();
    fine_ = std::make_shared<Fine>(system.nextId("FIN"), amount,
                                   Clock::now() + std::chrono::hours(24 * ParkingRules::kFineDueDays));
    fine_->setViolation(shared_from_this());
    return fine_;
}

void Violation::notifyOwner() {
    const auto vehicle = vehicle_.lock();
    const auto owner = vehicle ? vehicle->getOwner() : nullptr;
    if (!owner) return;
    std::string message = "Parking violation " + violationId_ + " recorded for vehicle " + plateNumber_ + ": " +
                          violationType_ + " at " + location_ + " on " + Clock::format(recordedAt_) + ".";
    if (fine_)
        message += " Fine " + fine_->getFineId() + ": " + TextUtil::formatMoney(fine_->getAmount()) + ", due " +
                   Clock::format(fine_->getDueDate()) + ".";
    // FR-40: SMS and the online portal.
    ParkingSystem& system = ParkingSystem::current();
    system.notifyUser(owner, message, Notification::kSms);
    system.notifyUser(owner, message, Notification::kPortal);
}

// ===================================================================== Fine ==
Fine::Fine(std::string fineId, double amount, Clock::TimePoint dueDate)
    : fineId_(std::move(fineId)), amount_(amount), issueDate_(Clock::now()), dueDate_(dueDate), status_(kUnpaid) {}

Fine::~Fine() = default;

void Fine::markPaid() { status_ = kPaid; }

bool Fine::isPaid() const { return status_ == kPaid; }

void Fine::markOverdue() {
    if (status_ == kUnpaid) status_ = kOverdue;
}

void Fine::markPaymentPending() {
    if (!isPaid()) status_ = kPaymentPending;
}

void Fine::markPaymentFailed() {
    if (!isPaid()) status_ = kPaymentFailed;
}

void Fine::retryPayment(Clock::TimePoint now) {
    if (status_ == kPaymentFailed) status_ = now > dueDate_ ? kOverdue : kUnpaid;
}

bool Fine::isOverdue(Clock::TimePoint now) const { return !isPaid() && now > dueDate_; }

// ================================================================== Payment ==
Payment::Payment(std::string paymentId, std::string purpose, double amount, std::string method)
    : paymentId_(std::move(paymentId)),
      paymentPurpose_(std::move(purpose)),
      amount_(amount),
      method_(std::move(method)),
      status_(kInitiated) {}

Payment::~Payment() = default;

bool Payment::process() {
    if (gateway_ == nullptr) gateway_ = &ParkingSystem::current().paymentGateway();
    const std::string details = paymentPurpose_ + ";method=" + method_ + ";payment=" + paymentId_;

    // loop [gateway timeout & retries < 3]
    for (attempts_ = 1; attempts_ <= ParkingRules::kPaymentMaxAttempts; ++attempts_) {
        transactionRef_ = gateway_->submitPayment(amount_, details);
        std::string response = gateway_->getResponse(transactionRef_);
        if (response == "TIMEOUT") {
            // opt [no response yet] - FR-12: query the original transaction
            // before any new attempt so a successful charge is never repeated.
            updateStatus(response);
            response = gateway_->getResponse(transactionRef_);
        }
        updateStatus(response);
        if (status_ == kPaid || status_ == kDeclined) break;
    }
    attempts_ = std::min(attempts_, ParkingRules::kPaymentMaxAttempts);
    timestamp_ = Clock::now();
    return status_ == kPaid;
}

void Payment::updateStatus(const std::string& gatewayResponse) {
    if (gatewayResponse == "SUCCESS")
        status_ = kPaid;
    else if (gatewayResponse == "DECLINED")
        status_ = kDeclined;
    else if (gatewayResponse == "TIMEOUT")
        status_ = kPending;
    else
        status_ = kFailed;
}

std::string Payment::receiptText() const {
    std::ostringstream out;
    out << "ERKENLY - PAYMENT RECEIPT\n"
        << "------------------------------\n"
        << "Receipt no.   : " << paymentId_ << '\n'
        << "Purpose       : " << paymentPurpose_ << '\n'
        << "Amount        : " << TextUtil::formatMoney(amount_) << '\n'
        << "Method        : " << method_ << '\n'
        << "Transaction   : " << transactionRef_ << '\n'
        << "Status        : " << status_ << '\n'
        << "Date          : " << Clock::format(timestamp_) << '\n'
        << "Gateway tries : " << attempts_ << '\n';
    return out.str();
}

// =========================================================== PaymentGateway ==
PaymentGateway::PaymentGateway(std::string gatewayName) : gatewayName_(std::move(gatewayName)) {}

PaymentGateway::~PaymentGateway() = default;

void PaymentGateway::setSimulatedOutcome(SimulatedOutcome outcome) {
    outcome_ = outcome;
    submissionsForOutcome_ = 0;
}

std::string PaymentGateway::submitPayment(double amount, const std::string& paymentDetails) {
    (void)paymentDetails;   // a real provider would receive the payer's details
    std::ostringstream ref;
    // Unique across application runs: wall-clock seconds + per-run sequence.
    ref << "TXN-" << Clock::toEpochSeconds(Clock::now()) << '-' << std::setw(3) << std::setfill('0') << ++sequence_;

    Transaction transaction;
    if (amount <= 0.0) {
        transaction.finalResponse = "DECLINED";
    } else {
        switch (outcome_) {
        case SimulatedOutcome::Approve:
            transaction.finalResponse = "SUCCESS";
            break;
        case SimulatedOutcome::Decline:
            transaction.finalResponse = "DECLINED";
            break;
        case SimulatedOutcome::TimeoutButCharged:
            transaction.finalResponse = "SUCCESS";
            transaction.timesOutFirst = true;
            break;
        case SimulatedOutcome::TimeoutNotCharged:
            // the first attempt times out without charging; the retry succeeds
            transaction.finalResponse = submissionsForOutcome_ == 0 ? "FAILED" : "SUCCESS";
            transaction.timesOutFirst = submissionsForOutcome_ == 0;
            break;
        case SimulatedOutcome::Unavailable:
            transaction.finalResponse = "FAILED";
            transaction.timesOutFirst = true;
            break;
        }
    }
    if (transaction.finalResponse == "SUCCESS") ++charged_;
    ++submissionsForOutcome_;
    transactions_[ref.str()] = transaction;
    return ref.str();
}

std::string PaymentGateway::getResponse(const std::string& transactionRef) {
    const auto it = transactions_.find(transactionRef);
    if (it == transactions_.end()) return "FAILED";
    Transaction& transaction = it->second;
    ++transaction.queries;
    if (transaction.timesOutFirst && transaction.queries == 1) return "TIMEOUT";
    return transaction.finalResponse;
}
