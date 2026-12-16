#pragma once
// ---------------------------------------------------------------------------
// PaymentDialog  (EXTRA - View)  UC-03 / UC-07 payment screen.
// Shows the fee breakdown, lets the payer choose a method, and - because
// the payment gateway is simulated - the outcome to simulate. A failed
// payment can be retried (state diagrams: PaymentFailed -> retryPayment).
// ---------------------------------------------------------------------------
#include <QDialog>

#include <functional>

#include "ControllerContext.h"
#include "PaymentGateway.h"

class QComboBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;

class PaymentDialog : public QDialog {
    Q_OBJECT
public:
    using PayFunction = std::function<OpResult(const std::string& method, PaymentGateway::SimulatedOutcome outcome)>;

    PaymentDialog(const QString& title, const QString& breakdown, PayFunction pay, QWidget* parent = nullptr);

    bool wasPaid() const { return paid_; }

private:
    void payNow();

    PayFunction pay_;
    bool paid_ = false;
    QComboBox* method_;
    QComboBox* outcome_;
    QLabel* status_;
    QPlainTextEdit* receipt_;
    QPushButton* payButton_;
    QPushButton* closeButton_;
};
