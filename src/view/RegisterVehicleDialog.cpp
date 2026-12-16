#include "RegisterVehicleDialog.h"

#include "ApplicationController.h"
#include "PaymentDialog.h"
#include "ViewUtils.h"
#include "support/ParkingRules.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

using namespace ViewUtils;

RegisterVehicleDialog::RegisterVehicleDialog(ApplicationController& app, QWidget* parent) : QDialog(parent), app_(app) {
    setWindowTitle(tr("Register a vehicle"));
    auto* layout = new QVBoxLayout(this);
    auto* heading = new QLabel(tr("Register a new vehicle"), this);
    heading->setObjectName("pageTitle");
    layout->addWidget(heading);

    auto* form = new QFormLayout();
    plate_ = new QLineEdit(this);
    plate_->setPlaceholderText(tr("e.g. ABC 123"));
    make_ = new QLineEdit(this);
    model_ = new QLineEdit(this);
    color_ = new QLineEdit(this);
    form->addRow(tr("License plate:"), plate_);
    form->addRow(tr("Make:"), make_);
    form->addRow(tr("Model:"), model_);
    form->addRow(tr("Colour:"), color_);
    auto* docRow = new QHBoxLayout();
    document_ = new QLabel(tr("No file selected"), this);
    auto* browse = new QPushButton(tr("Browse..."), this);
    browse->setProperty("secondary", true);
    docRow->addWidget(document_, 1);
    docRow->addWidget(browse);
    form->addRow(tr("Registration license:"), docRow);
    layout->addLayout(form);

    auto* hint = new QLabel(tr("Accepted: PDF, JPG or PNG up to %1 MB. Each plate can be registered only once (FR-08).")
                                .arg(ParkingRules::kMaxDocumentBytes / (1024 * 1024)),
                            this);
    hint->setObjectName("hint");
    hint->setWordWrap(true);
    layout->addWidget(hint);

    auto* buttons = new QHBoxLayout();
    auto* cancel = new QPushButton(tr("Cancel"), this);
    cancel->setProperty("secondary", true);
    auto* next = new QPushButton(tr("Continue to payment"), this);
    buttons->addStretch();
    buttons->addWidget(cancel);
    buttons->addWidget(next);
    layout->addLayout(buttons);

    connect(browse, &QPushButton::clicked, this, &RegisterVehicleDialog::browse);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(next, &QPushButton::clicked, this, &RegisterVehicleDialog::continueToPayment);
    resize(480, 300);
}

void RegisterVehicleDialog::browse() {
    const QString path = QFileDialog::getOpenFileName(this, tr("Vehicle registration license"), QString(),
                                                      tr("Documents (*.pdf *.jpg *.jpeg *.png);;All files (*)"));
    if (path.isEmpty()) return;
    documentPath_ = path;
    document_->setText(QFileInfo(path).fileName());
}

void RegisterVehicleDialog::continueToPayment() {
    // Step 1 (UC-02 steps 2-3): validate details, document, plate and limits.
    const OpResult started = app_.vehicles().startRegistration(ss(plate_->text()), ss(make_->text()), ss(model_->text()),
                                                               ss(color_->text()), documentPath_.toStdString());
    if (!started.ok) {
        QMessageBox::warning(this, tr("Register vehicle"), qs(started.message));
        return;
    }
    // Step 2 (<<include>> UC-03): pay the fee. Abandoning the payment saves nothing (UC-02 4a).
    PaymentDialog payment(tr("Pay registration / permit fee"), qs(app_.vehicles().feeBreakdown()),
                          [this](const std::string& method, PaymentGateway::SimulatedOutcome outcome) {
                              return app_.vehicles().payDraftFee(method, outcome);
                          },
                          this);
    payment.exec();
    if (payment.wasPaid()) {
        accept();
    } else {
        app_.vehicles().cancelDraft();
        QMessageBox::information(this, tr("Register vehicle"),
                                 tr("The fee was not paid, so the registration was not submitted."));
    }
}
