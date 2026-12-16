#pragma once
// ---------------------------------------------------------------------------
// Class diagram: Fine   (Fine --> Payment "paid by")
// States follow the "Pay Parking Fine" state diagram:
//   Unpaid -> Overdue (dueDatePassed) ; Unpaid/Overdue -> PaymentPending
//   PaymentPending -> Paid | PaymentFailed ; PaymentFailed -> retry
// Extra transition operations: markOverdue(), markPaymentPending(),
// markPaymentFailed(); isOverdue() answers "unpaid and past due date".
// ---------------------------------------------------------------------------
#include <memory>
#include <string>

#include "support/Clock.h"

class Payment;
class Violation;

class Fine {
public:
    static inline const std::string kUnpaid = "Unpaid";
    static inline const std::string kOverdue = "Overdue";
    static inline const std::string kPaymentPending = "PaymentPending";
    static inline const std::string kPaymentFailed = "PaymentFailed";
    static inline const std::string kPaid = "Paid";

    Fine(std::string fineId, double amount, Clock::TimePoint dueDate);
    ~Fine();

    void markPaid();
    bool isPaid() const;

    void markOverdue();
    void markPaymentPending();
    void markPaymentFailed();
    bool isOverdue(Clock::TimePoint now) const;

    const std::string& getFineId() const { return fineId_; }
    double getAmount() const { return amount_; }
    Clock::TimePoint getIssueDate() const { return issueDate_; }
    Clock::TimePoint getDueDate() const { return dueDate_; }
    const std::string& getStatus() const { return status_; }

    std::shared_ptr<Payment> getPayment() const { return payment_; }
    void setPayment(const std::shared_ptr<Payment>& payment) { payment_ = payment; }
    std::shared_ptr<Violation> getViolation() const { return violation_.lock(); }
    void setViolation(const std::shared_ptr<Violation>& violation) { violation_ = violation; }

private:
    std::string fineId_;
    double amount_;
    Clock::TimePoint issueDate_;
    Clock::TimePoint dueDate_;
    std::string status_;

    std::shared_ptr<Payment> payment_;
    std::weak_ptr<Violation> violation_;

    friend class JsonDataStore;
};
