#include "SecurityView.h"

#include "ApplicationController.h"
#include "Fine.h"
#include "ParkingZone.h"
#include "SecurityAlert.h"
#include "SecurityPersonnel.h"
#include "User.h"
#include "Vehicle.h"
#include "ViewUtils.h"
#include "Violation.h"
#include "support/ParkingRules.h"
#include "support/TextUtil.h"

#include <QComboBox>
#include <QDateTimeEdit>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

using namespace ViewUtils;

namespace {
QLabel* pageTitle(const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    label->setObjectName("pageTitle");
    return label;
}

QLabel* hint(const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    label->setObjectName("hint");
    label->setWordWrap(true);
    return label;
}
} // namespace

SecurityView::SecurityView(ApplicationController& app, QWidget* parent) : QWidget(parent), app_(app) {
    auto* layout = new QVBoxLayout(this);
    tabs_ = new QTabWidget(this);
    tabs_->addTab(scrollablePage(buildVerifyTab()), tr("Verify Permit"));
    tabs_->addTab(scrollablePage(buildViolationTab()), tr("Log Violation"));
    tabs_->addTab(scrollablePage(buildVisitorTab()), tr("Visitor at Gate"));
    tabs_->addTab(scrollablePage(buildAlertsTab()), tr("Security Alerts"));
    layout->addWidget(tabs_);
}

void SecurityView::showFirstTab() { tabs_->setCurrentIndex(0); }

void SecurityView::refresh() {
    const auto officer = app_.auth().currentOfficer();
    if (!officer) return;

    // Scanner convenience list: known RFID cards or QR codes (the field stays editable).
    const QString typed = credential_->currentText();
    credential_->blockSignals(true);
    credential_->clear();
    const auto values = rfid_->isChecked() ? app_.simulation().knownRfidCards() : app_.simulation().knownQrCodes();
    for (const auto& value : values) credential_->addItem(qs(value));
    credential_->setEditText(typed);
    credential_->blockSignals(false);

    // Zone names as locations.
    const QString location = location_->currentText();
    location_->clear();
    for (const auto& zone : app_.system().zones()) location_->addItem(qs(zone->getName()));
    if (!location.isEmpty()) location_->setEditText(location);

    const auto& violations = app_.system().violations();
    violations_->setRowCount(static_cast<int>(violations.size()));
    for (int i = 0; i < static_cast<int>(violations.size()); ++i) {
        const auto& v = violations[violations.size() - 1 - static_cast<std::size_t>(i)];
        const auto fine = v->getFine();
        fillRow(violations_, i,
                {qs(v->getViolationId()), qs(v->getPlateNumber()), qs(v->getViolationType()), qs(v->getLocation()),
                 formatTime(v->getRecordedAt()),
                 fine ? qs(fine->getFineId() + " " + TextUtil::formatMoney(fine->getAmount())) : tr("no fine (unregistered)")});
    }

    const QString selected = selectedText(alerts_);
    const auto& alerts = officer->getAlerts();
    alerts_->setRowCount(static_cast<int>(alerts.size()));
    int open = 0;
    for (int i = 0; i < static_cast<int>(alerts.size()); ++i) {
        const auto& a = alerts[alerts.size() - 1 - static_cast<std::size_t>(i)];
        if (a->getStatus() != SecurityAlert::kAcknowledged) ++open;
        fillRow(alerts_, i,
                {qs(a->getAlertId()), qs(a->getAlertType()), formatTime(a->getCreatedAt()), qs(a->getStatus()),
                 qs(a->getDescription())});
    }
    colorizeColumn(alerts_, 3);
    reselect(alerts_, selected);
    tabs_->setTabText(3, open ? tr("Security Alerts (%1)").arg(open) : tr("Security Alerts"));
}

// ==================================================================== verify ==
QWidget* SecurityView::buildVerifyTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(pageTitle(tr("Verify a parking permit"), page));
    layout->addWidget(hint(tr("Tap the driver's university RFID card or scan the permit / visitor QR code. Both methods "
                              "return the same permit record (FR-17). Repeated failures raise a security alert (FR-43)."),
                           page));
    auto* row = new QHBoxLayout();
    rfid_ = new QRadioButton(tr("RFID card"), page);
    qr_ = new QRadioButton(tr("QR code"), page);
    rfid_->setChecked(true);
    credential_ = new QComboBox(page);
    credential_->setEditable(true);
    credential_->setMinimumWidth(380);
    auto* scan = new QPushButton(tr("Scan / verify"), page);
    row->addWidget(rfid_);
    row->addWidget(qr_);
    row->addWidget(credential_, 1);
    row->addWidget(scan);
    layout->addLayout(row);
    verifyBanner_ = new QLabel(page);
    verifyBanner_->setVisible(false);
    layout->addWidget(verifyBanner_);
    verifyDetails_ = new QPlainTextEdit(page);
    verifyDetails_->setReadOnly(true);
    verifyDetails_->setStyleSheet("QPlainTextEdit{font-family:monospace;}");
    layout->addWidget(verifyDetails_, 1);
    connect(scan, &QPushButton::clicked, this, &SecurityView::verify);
    connect(rfid_, &QRadioButton::toggled, this, [this] {
        credential_->setEditText({});
        refresh();
    });
    return page;
}

void SecurityView::verify() {
    std::shared_ptr<Permit> permit;
    const std::string method = rfid_->isChecked() ? "RFID" : "QR";
    const OpResult result = app_.enforcement().scanPermit(ss(credential_->currentText()), method, permit);
    verifyBanner_->setVisible(true);
    setBanner(verifyBanner_, result.ok, qs(result.message));
    verifyDetails_->setPlainText(permit ? qs(app_.enforcement().describePermit(*permit)) : QString());
}

// ================================================================= violation ==
QWidget* SecurityView::buildViolationTab() {
    auto* page = new QWidget(this);
    auto* layout = new QHBoxLayout(page);

    auto* left = new QVBoxLayout();
    left->addWidget(pageTitle(tr("Log a parking violation (UC-06)"), page));
    auto* form = new QFormLayout();
    auto* plateRow = new QHBoxLayout();
    plate_ = new QLineEdit(page);
    plate_->setPlaceholderText(tr("enter or scan the plate"));
    auto* lookup = new QPushButton(tr("Look up"), page);
    lookup->setProperty("secondary", true);
    plateRow->addWidget(plate_, 1);
    plateRow->addWidget(lookup);
    form->addRow(tr("License plate:"), plateRow);
    lookupResult_ = new QLabel(page);
    lookupResult_->setWordWrap(true);
    lookupResult_->setVisible(false);
    form->addRow(QString(), lookupResult_);
    violationType_ = new QComboBox(page);
    for (const auto& type : ParkingRules::violationTypes())
        violationType_->addItem(tr("%1  (fine %2)").arg(qs(type), qs(TextUtil::formatMoney(ParkingRules::fineAmount(type)))),
                                qs(type));
    form->addRow(tr("Category:"), violationType_);
    location_ = new QComboBox(page);
    location_->setEditable(true);
    form->addRow(tr("Location:"), location_);
    description_ = new QPlainTextEdit(page);
    description_->setMaximumHeight(80);
    form->addRow(tr("Description:"), description_);
    auto* evidenceRow = new QHBoxLayout();
    auto* choose = new QPushButton(tr("Attach photo..."), page);
    choose->setProperty("secondary", true);
    evidenceRow->addWidget(choose);
    evidenceRow->addStretch();
    form->addRow(tr("Evidence:"), evidenceRow);
    left->addLayout(form);
    evidencePreview_ = new QLabel(tr("No photo attached"), page);
    evidencePreview_->setObjectName("card");
    evidencePreview_->setAlignment(Qt::AlignCenter);
    evidencePreview_->setMinimumHeight(170);
    left->addWidget(evidencePreview_, 1);
    auto* submit = new QPushButton(tr("Submit violation"), page);
    left->addWidget(submit);
    layout->addLayout(left, 2);

    auto* right = new QVBoxLayout();
    right->addWidget(pageTitle(tr("Recorded violations"), page));
    violations_ = makeTable({tr("Violation"), tr("Plate"), tr("Type"), tr("Location"), tr("Recorded"), tr("Fine")}, page);
    right->addWidget(violations_, 1);
    layout->addLayout(right, 3);

    connect(lookup, &QPushButton::clicked, this, &SecurityView::lookupPlate);
    connect(plate_, &QLineEdit::returnPressed, this, &SecurityView::lookupPlate);
    connect(choose, &QPushButton::clicked, this, &SecurityView::chooseEvidence);
    connect(submit, &QPushButton::clicked, this, &SecurityView::submitViolation);
    return page;
}

void SecurityView::lookupPlate() {
    lookupResult_->setVisible(true);
    const auto vehicle = app_.enforcement().lookupVehicle(ss(plate_->text()));   // FR-37
    if (!vehicle) {
        setBanner(lookupResult_, false,
                  tr("Not registered on campus. The violation will be logged against the plate and security will be "
                     "alerted for on-site immobilization (UC-06 2a)."));
        return;
    }
    const auto owner = vehicle->getOwner();
    setBanner(lookupResult_, true,
              tr("%1 %2, %3 - %4\nOwner: %5 (%6, %7)\nPrevious violations: %8")
                  .arg(qs(vehicle->getMake()), qs(vehicle->getModel()), qs(vehicle->getColor()),
                       qs(vehicle->getRegistrationStatus()), owner ? qs(owner->getFullName()) : "-",
                       owner ? qs(owner->getCategory()) : "-", owner ? qs(owner->getPhone()) : "-")
                  .arg(app_.system().countViolationsForPlate(vehicle->getLicensePlate())));
}

void SecurityView::chooseEvidence() {
    const QString path = QFileDialog::getOpenFileName(this, tr("Photographic evidence"), QString(),
                                                      tr("Images (*.png *.jpg *.jpeg *.bmp);;All files (*)"));
    if (path.isEmpty()) return;
    evidencePath_ = path;
    const QPixmap photo(path);
    if (photo.isNull())
        evidencePreview_->setText(QFileInfo(path).fileName());
    else
        fitPixmap(evidencePreview_, photo);
}

void SecurityView::submitViolation() {
    const OpResult result = app_.enforcement().recordViolation(ss(plate_->text()), ss(violationType_->currentData().toString()),
                                                               ss(description_->toPlainText()), ss(location_->currentText()),
                                                               evidencePath_.toStdString());
    if (!showResult(this, result, tr("Log violation"))) return;
    plate_->clear();
    description_->clear();
    lookupResult_->clear();
    lookupResult_->setVisible(false);
    evidencePath_.clear();
    evidencePreview_->setPixmap({});
    evidencePreview_->setText(tr("No photo attached"));
}

// =================================================================== visitor ==
QWidget* SecurityView::buildVisitorTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(pageTitle(tr("Record a visitor at the gate (FR-31)"), page));
    layout->addWidget(hint(tr("The request is sent to the parking administration, which issues the temporary QR pass "
                              "(UC-08)."),
                           page));
    auto* box = new QGroupBox(tr("Visitor details"), page);
    auto* form = new QFormLayout(box);
    visId_ = new QLineEdit(box);
    visName_ = new QLineEdit(box);
    visPhone_ = new QLineEdit(box);
    visPlate_ = new QLineEdit(box);
    visHost_ = new QLineEdit(box);
    visPurpose_ = new QLineEdit(box);
    visFrom_ = makeDateTimeEdit(simulatedNow(), box);
    visTo_ = makeDateTimeEdit(nextHour(2), box);
    form->addRow(tr("ID number:"), visId_);
    form->addRow(tr("Full name:"), visName_);
    form->addRow(tr("Phone:"), visPhone_);
    form->addRow(tr("Vehicle plate:"), visPlate_);
    form->addRow(tr("Host department:"), visHost_);
    form->addRow(tr("Purpose:"), visPurpose_);
    form->addRow(tr("From:"), visFrom_);
    form->addRow(tr("To:"), visTo_);
    auto* submit = new QPushButton(tr("Record visitor request"), box);
    form->addRow(submit);
    layout->addWidget(box);
    layout->addStretch();
    connect(submit, &QPushButton::clicked, this, &SecurityView::registerVisitor);
    return page;
}

void SecurityView::registerVisitor() {
    const VisitorDetails details{ss(visId_->text()),   ss(visName_->text()), ss(visPhone_->text()),
                                 ss(visPlate_->text()), ss(visHost_->text()), ss(visPurpose_->text())};
    if (showResult(this,
                   app_.visitors().registerAtGate(details, fromQDateTime(visFrom_->dateTime()), fromQDateTime(visTo_->dateTime())),
                   tr("Visitor at gate")))
        for (auto* field : {visId_, visName_, visPhone_, visPlate_, visHost_, visPurpose_}) field->clear();
}

// ==================================================================== alerts ==
QWidget* SecurityView::buildAlertsTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(pageTitle(tr("Security alerts"), page));
    layout->addWidget(hint(tr("Raised for repeated failed verifications, expired or revoked permits, safety hazards, "
                              "blacklisted or repeat offenders and unregistered vehicles (FR-43, FR-44)."),
                           page));
    alerts_ = makeTable({tr("Alert"), tr("Type"), tr("Raised"), tr("Status"), tr("Description")}, page);
    wrapText(alerts_);
    layout->addWidget(alerts_, 1);
    auto* ack = new QPushButton(tr("Acknowledge selected alert"), page);
    layout->addWidget(ack, 0, Qt::AlignLeft);
    connect(ack, &QPushButton::clicked, this, [this] {
        const QString id = selectedText(alerts_);
        if (!id.isEmpty()) showResult(this, app_.enforcement().acknowledgeAlert(ss(id)), tr("Security alert"));
    });
    return page;
}
