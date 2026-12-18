#include "PaymentDialog.h"

#include "ViewUtils.h"

#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

#include <algorithm>

using Outcome = PaymentGateway::SimulatedOutcome;
using namespace ViewUtils;

PaymentDialog::PaymentDialog(const QString& title, const QString& breakdown, PayFunction pay, QWidget* parent)
    : QDialog(parent), pay_(std::move(pay)) {
    setWindowTitle(title);
    auto* layout = new QVBoxLayout(this);

    auto* heading = new QLabel(title, this);
    heading->setObjectName("pageTitle");
    layout->addWidget(heading);

    auto* summary = new QLabel(breakdown, this);
    summary->setObjectName("card");
    summary->setTextInteractionFlags(Qt::TextSelectableByMouse);
    summary->setStyleSheet("QLabel{font-family:monospace;}");
    layout->addWidget(summary);

    auto* form = new QFormLayout();
    method_ = new QComboBox(this);
    method_->addItems({"Credit / Debit Card", "Fawry", "Mobile Wallet"});
    form->addRow(tr("Payment method:"), method_);
    layout->addLayout(form);

    auto* simulation = new QGroupBox(tr("Payment gateway simulation (external system)"), this);
    auto* simLayout = new QFormLayout(simulation);
    outcome_ = new QComboBox(simulation);
    outcome_->addItem(tr("Approve the charge"), static_cast<int>(Outcome::Approve));
    outcome_->addItem(tr("Decline (insufficient funds)"), static_cast<int>(Outcome::Decline));
    outcome_->addItem(tr("Timeout - but the charge went through"), static_cast<int>(Outcome::TimeoutButCharged));
    outcome_->addItem(tr("Timeout - not charged, automatic retry succeeds"), static_cast<int>(Outcome::TimeoutNotCharged));
    outcome_->addItem(tr("Gateway unavailable (all attempts fail)"), static_cast<int>(Outcome::Unavailable));
    simLayout->addRow(tr("Gateway response:"), outcome_);
    auto* note = new QLabel(tr("After a timeout the system first queries the original transaction before any new "
                               "attempt, so a successful charge is never repeated (FR-12)."),
                            simulation);
    note->setObjectName("hint");
    note->setWordWrap(true);
    simLayout->addRow(note);
    layout->addWidget(simulation);

    status_ = new QLabel(this);
    status_->setVisible(false);
    layout->addWidget(status_);

    receipt_ = new QPlainTextEdit(this);
    receipt_->setReadOnly(true);
    receipt_->setVisible(false);
    receipt_->setMinimumHeight(170);
    receipt_->setStyleSheet("QPlainTextEdit{font-family:monospace;}");
    layout->addWidget(receipt_);

    layout->addStretch(1);   // keep the form compact; spare height goes below it

    auto* buttons = new QHBoxLayout();
    payButton_ = new QPushButton(tr("Pay now"), this);
    closeButton_ = new QPushButton(tr("Cancel"), this);
    closeButton_->setProperty("secondary", true);
    buttons->addStretch();
    buttons->addWidget(closeButton_);
    buttons->addWidget(payButton_);
    layout->addLayout(buttons);

    connect(payButton_, &QPushButton::clicked, this, &PaymentDialog::payNow);
    connect(closeButton_, &QPushButton::clicked, this, [this] { paid_ ? accept() : reject(); });
    resize(520, 420);
}

void PaymentDialog::payNow() {
    const auto outcome = static_cast<Outcome>(outcome_->currentData().toInt());
    const OpResult result = pay_(ss(method_->currentText()), outcome);
    status_->setVisible(true);
    if (result.ok) {
        paid_ = true;
        setBanner(status_, true, tr("Payment approved."));
        receipt_->setPlainText(qs(result.message));
        receipt_->setVisible(true);
        payButton_->hide();   // nothing left to pay: only "Done" remains
        method_->setEnabled(false);
        outcome_->setEnabled(false);
        closeButton_->setText(tr("Done"));
        closeButton_->setProperty("secondary", false);
        closeButton_->style()->unpolish(closeButton_);
        closeButton_->style()->polish(closeButton_);
        closeButton_->setDefault(true);
    } else {
        setBanner(status_, false, qs(result.message));
        payButton_->setText(tr("Retry payment"));
    }
    // Grow (never shrink) so the banner / receipt never overlap the buttons.
    resize(width(), std::max(height(), sizeHint().height()));
}
