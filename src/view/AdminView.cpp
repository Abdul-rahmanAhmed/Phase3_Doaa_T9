#include "AdminView.h"

#include "AccessLog.h"
#include "Administrator.h"
#include "ApplicationController.h"
#include "Fine.h"
#include "GateBarrier.h"
#include "ParkingZone.h"
#include "Payment.h"
#include "QrCodeWidget.h"
#include "Report.h"
#include "SecurityAlert.h"
#include "UniversityPermit.h"
#include "User.h"
#include "Vehicle.h"
#include "VehicleRegistrationRequest.h"
#include "ViewUtils.h"
#include "Violation.h"
#include "Visitor.h"
#include "VisitorPermit.h"
#include "support/ParkingRules.h"
#include "support/TextUtil.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDateTimeEdit>
#include <QDesktopServices>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QTabWidget>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

using namespace ViewUtils;

namespace {
const QStringList kCategories{"Student", "Faculty", "Staff", "Administrator", "Security", "Visitor"};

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

QPushButton* button(const QString& text, QWidget* parent, const char* role = nullptr) {
    auto* b = new QPushButton(text, parent);
    if (role) b->setProperty(role, true);
    return b;
}

std::vector<std::string> checkedCategories(const QList<QCheckBox*>& boxes) {
    std::vector<std::string> result;
    for (auto* box : boxes)
        if (box->isChecked()) result.push_back(box->text().toStdString());
    return result;
}
} // namespace

AdminView::AdminView(ApplicationController& app, QWidget* parent) : QWidget(parent), app_(app) {
    auto* layout = new QVBoxLayout(this);
    tabs_ = new QTabWidget(this);
    tabs_->addTab(scrollablePage(buildRequestsTab()), tr("Vehicle Requests"));
    tabs_->addTab(scrollablePage(buildUsersTab()), tr("Users"));
    tabs_->addTab(scrollablePage(buildVehiclesTab()), tr("Vehicles && Permits"));
    tabs_->addTab(scrollablePage(buildZonesTab()), tr("Zones && Rules"));
    tabs_->addTab(scrollablePage(buildVisitorsTab()), tr("Visitors"));
    tabs_->addTab(scrollablePage(buildEnforcementTab()), tr("Violations && Alerts"));
    tabs_->addTab(scrollablePage(buildGatesTab()), tr("Gates && Access Log"));
    tabs_->addTab(scrollablePage(buildReportsTab()), tr("Reports"));
    layout->addWidget(tabs_);
}

void AdminView::showFirstTab() { tabs_->setCurrentIndex(0); }

void AdminView::refresh() {
    if (!app_.auth().currentAdmin()) return;
    refreshRequests();
    refreshUsers();
    refreshVehicles();
    refreshZones();
    refreshVisitors();
    refreshEnforcement();
    refreshGates();
    refreshReports();
}

// ================================================================ requests ==
QWidget* AdminView::buildRequestsTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(pageTitle(tr("Vehicle registration requests"), page));
    layout->addWidget(hint(tr("Review paid requests and approve or reject them (FR-13). Approval links one permit per user to "
                              "the owner's RFID card and generates a unique QR code (FR-14, FR-15)."),
                           page));
    requests_ = makeTable({tr("Request"), tr("Plate"), tr("Vehicle"), tr("Owner"), tr("Category"), tr("Fee"), tr("Payment"),
                           tr("Status"), tr("Document"), tr("Note")},
                          page);
    layout->addWidget(requests_, 1);
    auto* row = new QHBoxLayout();
    auto* approve = button(tr("Approve"), page);
    auto* reject = button(tr("Reject..."), page, "danger");
    auto* open = button(tr("Open license document"), page, "secondary");
    row->addWidget(approve);
    row->addWidget(reject);
    row->addWidget(open);
    row->addStretch();
    layout->addLayout(row);

    connect(approve, &QPushButton::clicked, this, [this] {
        const QString id = selectedText(requests_);
        if (id.isEmpty()) return;
        showResult(this, app_.admin().approveRequest(ss(id)), tr("Approve request"));
    });
    connect(reject, &QPushButton::clicked, this, [this] {
        const QString id = selectedText(requests_);
        if (id.isEmpty()) return;
        bool ok = false;
        const QString reason = QInputDialog::getText(this, tr("Reject request"), tr("Reason (sent to the owner):"),
                                                     QLineEdit::Normal, tr("Document unreadable"), &ok);
        if (ok) showResult(this, app_.admin().rejectRequest(ss(id), ss(reason)), tr("Reject request"));
    });
    connect(open, &QPushButton::clicked, this, [this] {
        const auto request = app_.system().findRequest(ss(selectedText(requests_)));
        if (!request) return;
        const QString path = qs(app_.admin().documentPath(*request));
        if (!QFileInfo::exists(path)) {
            QMessageBox::warning(this, tr("Document"), tr("The document file is missing:\n%1").arg(path));
            return;
        }
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    });
    return page;
}

void AdminView::refreshRequests() {
    const QString selected = selectedText(requests_);
    auto requests = app_.admin().requests();
    // Pending review first, newest first.
    std::stable_sort(requests.begin(), requests.end(), [](const auto& a, const auto& b) {
        return (a->getStatus() == VehicleRegistrationRequest::kPendingReview) >
               (b->getStatus() == VehicleRegistrationRequest::kPendingReview);
    });
    requests_->setRowCount(static_cast<int>(requests.size()));
    for (int row = 0; row < static_cast<int>(requests.size()); ++row) {
        const auto& r = requests[static_cast<std::size_t>(row)];
        const auto owner = r->getRequester();
        const auto vehicle = r->getVehicle();
        fillRow(requests_, row,
                {qs(r->getRequestId()), qs(r->getPlateNumber()),
                 vehicle ? qs(vehicle->getMake() + " " + vehicle->getModel() + ", " + vehicle->getColor()) : "-",
                 owner ? qs(owner->getFullName()) : "-", owner ? qs(owner->getCategory()) : "-",
                 qs(TextUtil::formatMoney(r->getFeeAmount())),
                 r->getPayment() ? qs(r->getPayment()->getPaymentId() + " (" + r->getPayment()->getStatus() + ")") : "-",
                 qs(r->getStatus()), QFileInfo(qs(r->getLicenseDocRef())).fileName(), qs(r->getRejectionReason())});
    }
    colorizeColumn(requests_, 7);
    reselect(requests_, selected);
    int pending = 0;
    for (const auto& r : requests)
        if (r->getStatus() == VehicleRegistrationRequest::kPendingReview) ++pending;
    tabs_->setTabText(0, pending ? tr("Vehicle Requests (%1)").arg(pending) : tr("Vehicle Requests"));
}

// =================================================================== users ==
QWidget* AdminView::buildUsersTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(pageTitle(tr("User accounts and authorization"), page));
    users_ = makeTable({tr("User ID"), tr("Name"), tr("Category"), tr("E-mail"), tr("University ID"), tr("RFID card"),
                        tr("Phone"), tr("Vehicles"), tr("Status")},
                       page);
    layout->addWidget(users_, 1);
    auto* row = new QHBoxLayout();
    userStatus_ = new QComboBox(page);
    userStatus_->addItems({"Active", "Suspended", "Deactivated"});
    auto* apply = button(tr("Set authorization status"), page);
    row->addWidget(new QLabel(tr("New status:"), page));
    row->addWidget(userStatus_);
    row->addWidget(apply);
    row->addStretch();
    layout->addLayout(row);
    connect(apply, &QPushButton::clicked, this, [this] {
        const QString id = selectedText(users_);
        if (id.isEmpty()) return;
        showResult(this, app_.admin().setUserStatus(ss(id), ss(userStatus_->currentText())), tr("User status"));
    });
    return page;
}

void AdminView::refreshUsers() {
    const QString selected = selectedText(users_);
    const auto& users = app_.system().users();
    users_->setRowCount(static_cast<int>(users.size()));
    for (int row = 0; row < static_cast<int>(users.size()); ++row) {
        const auto& u = users[static_cast<std::size_t>(row)];
        fillRow(users_, row,
                {qs(u->getUserId()), qs(u->getFullName()), qs(u->getCategory()), qs(u->getEmail()), qs(u->getUniversityId()),
                 qs(u->getRfidCardId()), qs(u->getPhone()), QString::number(u->countActiveVehicles()), qs(u->getAccountStatus())});
    }
    colorizeColumn(users_, 8);
    reselect(users_, selected);
}

// ======================================================= vehicles & permits ==
QWidget* AdminView::buildVehiclesTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    auto* splitter = new QSplitter(Qt::Vertical, page);

    auto* top = new QWidget(splitter);
    auto* topLayout = new QVBoxLayout(top);
    topLayout->addWidget(pageTitle(tr("Registered vehicles"), top));
    vehicles_ = makeTable({tr("Vehicle ID"), tr("Plate"), tr("Make / model"), tr("Colour"), tr("Owner"), tr("Status"),
                           tr("Permit"), tr("Violations")},
                          top);
    topLayout->addWidget(vehicles_, 1);
    auto* vRow = new QHBoxLayout();
    auto* blacklist = button(tr("Blacklist vehicle"), top, "danger");
    auto* unblacklist = button(tr("Remove from blacklist"), top, "secondary");
    vRow->addWidget(blacklist);
    vRow->addWidget(unblacklist);
    vRow->addStretch();
    topLayout->addLayout(vRow);

    auto* bottom = new QWidget(splitter);
    auto* bottomLayout = new QVBoxLayout(bottom);
    bottomLayout->addWidget(pageTitle(tr("Permits"), bottom));
    permits_ = makeTable({tr("Permit"), tr("Type"), tr("Holder"), tr("RFID card"), tr("Issued"), tr("Expires"), tr("Status")},
                         bottom);
    bottomLayout->addWidget(permits_, 1);
    auto* pRow = new QHBoxLayout();
    auto* revoke = button(tr("Revoke"), bottom, "danger");
    auto* reactivate = button(tr("Reactivate"), bottom);
    auto* renew = button(tr("Renew 1 year"), bottom);
    auto* showQr = button(tr("Show QR"), bottom, "secondary");
    pRow->addWidget(revoke);
    pRow->addWidget(reactivate);
    pRow->addWidget(renew);
    pRow->addWidget(showQr);
    pRow->addStretch();
    bottomLayout->addLayout(pRow);
    layout->addWidget(splitter);

    connect(blacklist, &QPushButton::clicked, this, [this] {
        const QString id = selectedText(vehicles_);
        if (!id.isEmpty()) showResult(this, app_.admin().setVehicleBlacklisted(ss(id), true), tr("Vehicle"));
    });
    connect(unblacklist, &QPushButton::clicked, this, [this] {
        const QString id = selectedText(vehicles_);
        if (!id.isEmpty()) showResult(this, app_.admin().setVehicleBlacklisted(ss(id), false), tr("Vehicle"));
    });
    auto permitAction = [this](const std::string& action) {
        const QString id = selectedText(permits_);
        if (!id.isEmpty()) showResult(this, app_.admin().managePermit(ss(id), action), tr("Permit"));
    };
    connect(revoke, &QPushButton::clicked, this, [permitAction] { permitAction(Administrator::kRevoke); });
    connect(reactivate, &QPushButton::clicked, this, [permitAction] { permitAction(Administrator::kReactivate); });
    connect(renew, &QPushButton::clicked, this, [permitAction] { permitAction(Administrator::kRenew); });
    connect(showQr, &QPushButton::clicked, this, [this] {
        const auto permit = app_.system().findPermit(ss(selectedText(permits_)));
        if (!permit || permit->getQrCode().empty()) return;
        QrPassDialog(tr("Permit %1").arg(qs(permit->getPermitId())), qs(permit->getQrCode()),
                     tr("Status: %1\nExpires: %2").arg(qs(permit->getStatus()), formatTime(permit->getExpiryDate())), this)
            .exec();
    });
    return page;
}

void AdminView::refreshVehicles() {
    QString selected = selectedText(vehicles_);
    const auto& vehicles = app_.system().vehicles();
    vehicles_->setRowCount(static_cast<int>(vehicles.size()));
    for (int row = 0; row < static_cast<int>(vehicles.size()); ++row) {
        const auto& v = vehicles[static_cast<std::size_t>(row)];
        const auto owner = v->getOwner();
        fillRow(vehicles_, row,
                {qs(v->getVehicleId()), qs(v->getLicensePlate()), qs(v->getMake() + " " + v->getModel()), qs(v->getColor()),
                 owner ? qs(owner->getFullName()) : "-", qs(v->getRegistrationStatus()),
                 v->getPermit() ? qs(v->getPermit()->getPermitId()) : "-",
                 QString::number(app_.system().countViolationsForPlate(v->getLicensePlate()))});
    }
    colorizeColumn(vehicles_, 5);
    reselect(vehicles_, selected);

    selected = selectedText(permits_);
    const auto& permits = app_.system().permits();
    permits_->setRowCount(static_cast<int>(permits.size()));
    for (int row = 0; row < static_cast<int>(permits.size()); ++row) {
        const auto& p = permits[static_cast<std::size_t>(row)];
        QString holder = "-";
        QString card = "-";
        if (const auto university = std::dynamic_pointer_cast<UniversityPermit>(p)) {
            card = qs(university->getRfidCardId());
            if (const auto user = app_.system().holderOf(*p)) holder = qs(user->getFullName());
        } else if (const auto pass = std::dynamic_pointer_cast<VisitorPermit>(p)) {
            if (const auto visitor = pass->getVisitor()) holder = qs(visitor->getFullName()) + tr(" (visitor)");
        }
        fillRow(permits_, row,
                {qs(p->getPermitId()), qs(p->getCredentialType()), holder, card, formatTime(p->getIssueDate()),
                 formatTime(p->getExpiryDate()), qs(p->getStatus())});
    }
    colorizeColumn(permits_, 6);
    reselect(permits_, selected);
}

// =================================================================== zones ==
QWidget* AdminView::buildZonesTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(pageTitle(tr("Parking zones, capacity and access rules"), page));
    zones_ = makeTable({tr("Zone ID"), tr("Name"), tr("Capacity"), tr("Occupied"), tr("Reserved"), tr("Available"),
                        tr("Allowed categories"), tr("Reservations"), tr("Gate")},
                       page);
    layout->addWidget(zones_, 1);

    auto* row = new QHBoxLayout();
    auto* edit = new QGroupBox(tr("Edit selected zone (FR-19, FR-26, FR-46)"), page);
    zoneEditor_ = edit;
    edit->setEnabled(false);   // until a zone is selected in the table
    auto* editForm = new QFormLayout(edit);
    zoneName_ = new QLineEdit(edit);
    zoneName_->setPlaceholderText(tr("Select a zone in the table above"));
    zoneCapacity_ = new QSpinBox(edit);
    zoneCapacity_->setRange(1, 999);
    zoneReservations_ = new QCheckBox(tr("Reservations enabled"), edit);
    auto* categories = new QGridLayout();
    for (int i = 0; i < kCategories.size(); ++i) {
        auto* box = new QCheckBox(kCategories[i], edit);
        zoneCategories_ << box;
        categories->addWidget(box, i / 3, i % 3);
    }
    editForm->addRow(tr("Name:"), zoneName_);
    editForm->addRow(tr("Capacity:"), zoneCapacity_);
    editForm->addRow(tr("Allowed categories:"), categories);
    editForm->addRow(zoneReservations_);
    auto* save = button(tr("Save zone"), edit);
    editForm->addRow(save);
    row->addWidget(edit, 1);

    auto* add = new QGroupBox(tr("Add a new zone"), page);
    auto* addForm = new QFormLayout(add);
    newZoneId_ = new QLineEdit(add);
    newZoneId_->setPlaceholderText("Z-E");
    newZoneName_ = new QLineEdit(add);
    newZoneCapacity_ = new QSpinBox(add);
    newZoneCapacity_->setRange(1, 999);
    newZoneCapacity_->setValue(10);
    newZoneLat_ = new QDoubleSpinBox(add);
    newZoneLat_->setDecimals(5);
    newZoneLat_->setRange(-90, 90);
    newZoneLat_->setValue(30.02560);
    newZoneLon_ = new QDoubleSpinBox(add);
    newZoneLon_->setDecimals(5);
    newZoneLon_->setRange(-180, 180);
    newZoneLon_->setValue(31.20600);
    newZoneReservations_ = new QCheckBox(tr("Reservations enabled"), add);
    auto* newCategories = new QGridLayout();
    for (int i = 0; i < kCategories.size(); ++i) {
        auto* box = new QCheckBox(kCategories[i], add);
        newZoneCategories_ << box;
        newCategories->addWidget(box, i / 3, i % 3);
    }
    addForm->addRow(tr("Zone ID:"), newZoneId_);
    addForm->addRow(tr("Name:"), newZoneName_);
    addForm->addRow(tr("Capacity:"), newZoneCapacity_);
    addForm->addRow(tr("Latitude:"), newZoneLat_);
    addForm->addRow(tr("Longitude:"), newZoneLon_);
    addForm->addRow(tr("Allowed categories:"), newCategories);
    addForm->addRow(newZoneReservations_);
    auto* create = button(tr("Create zone"), add);
    addForm->addRow(create);
    row->addWidget(add, 1);
    layout->addLayout(row);

    connect(zones_, &QTableWidget::itemSelectionChanged, this, &AdminView::loadZoneIntoEditor);
    connect(save, &QPushButton::clicked, this, [this] {
        const QString id = selectedText(zones_);
        if (id.isEmpty()) {
            QMessageBox::information(this, tr("Zone"), tr("Select a zone first."));
            return;
        }
        showResult(this,
                   app_.admin().saveZone(ss(id), ss(zoneName_->text()), zoneCapacity_->value(),
                                         checkedCategories(zoneCategories_), zoneReservations_->isChecked()),
                   tr("Save zone"));
    });
    connect(create, &QPushButton::clicked, this, [this] {
        if (showResult(this,
                       app_.admin().addZone(ss(newZoneId_->text()), ss(newZoneName_->text()), newZoneCapacity_->value(),
                                            checkedCategories(newZoneCategories_), newZoneReservations_->isChecked(),
                                            newZoneLat_->value(), newZoneLon_->value()),
                       tr("Create zone"))) {
            newZoneId_->clear();
            newZoneName_->clear();
        }
    });
    return page;
}

void AdminView::refreshZones() {
    const QString selected = selectedText(zones_);
    const auto& zones = app_.system().zones();
    zones_->blockSignals(true);
    zones_->setRowCount(static_cast<int>(zones.size()));
    for (int row = 0; row < static_cast<int>(zones.size()); ++row) {
        const auto& z = zones[static_cast<std::size_t>(row)];
        QStringList categories;
        for (const auto& c : z->getAllowedCategories()) categories << qs(c);
        QStringList gates;
        for (const auto& g : z->getGates()) gates << qs(g->getGateId());
        fillRow(zones_, row,
                {qs(z->getZoneId()), qs(z->getName()), QString::number(z->getCapacity()),
                 QString::number(z->getOccupiedSpaces()), QString::number(z->getReservedSpaces()),
                 QString::number(z->getAvailableSpaces()), categories.join(", "),
                 z->isReservationEnabled() ? tr("Enabled") : tr("Disabled"), gates.join(", ")});
    }
    reselect(zones_, selected);
    zones_->blockSignals(false);
    // Only enable/disable here: reloading would overwrite values being typed.
    zoneEditor_->setEnabled(!selectedText(zones_).isEmpty());

    // Visitor-zone pickers.
    for (QComboBox* combo : {visitorZone_, directZone_}) {
        const QString current = combo->currentData().toString();
        combo->clear();
        for (const auto& z : zones)
            if (z->allowsCategory(ParkingRules::kVisitor))
                combo->addItem(tr("%1 (%2 free)").arg(qs(z->getName())).arg(z->getAvailableSpaces()), qs(z->getZoneId()));
        const int index = combo->findData(current);
        if (index >= 0) combo->setCurrentIndex(index);
    }
}

void AdminView::loadZoneIntoEditor() {
    const auto zone = app_.system().findZone(ss(selectedText(zones_)));
    zoneEditor_->setEnabled(zone != nullptr);
    if (!zone) {
        zoneName_->clear();
        return;
    }
    zoneName_->setText(qs(zone->getName()));
    zoneCapacity_->setValue(zone->getCapacity());
    zoneReservations_->setChecked(zone->isReservationEnabled());
    for (auto* box : zoneCategories_) box->setChecked(zone->allowsCategory(box->text().toStdString()));
}

// ================================================================ visitors ==
QWidget* AdminView::buildVisitorsTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(pageTitle(tr("Visitor requests and temporary QR passes (UC-08)"), page));

    auto* top = new QHBoxLayout();
    auto* pending = new QGroupBox(tr("Pending requests (online or from the gate)"), page);
    auto* pendingLayout = new QVBoxLayout(pending);
    // Name + ID number and the visit period share a cell (two lines) so the table fits beside the form.
    visitorRequests_ = makeTable({tr("Request"), tr("Visitor / ID number"), tr("Phone"), tr("Plate"), tr("Host"),
                                  tr("Visit period")},
                                 pending);
    wrapText(visitorRequests_);
    pendingLayout->addWidget(visitorRequests_, 1);
    auto* pendingRow = new QHBoxLayout();
    visitorZone_ = new QComboBox(pending);
    auto* issue = button(tr("Issue QR pass"), pending);
    auto* decline = button(tr("Decline"), pending, "danger");
    pendingRow->addWidget(new QLabel(tr("Zone:"), pending));
    pendingRow->addWidget(visitorZone_, 1);
    pendingRow->addWidget(issue);
    pendingRow->addWidget(decline);
    pendingLayout->addLayout(pendingRow);
    top->addWidget(pending, 3);

    auto* direct = new QGroupBox(tr("Register visitor details and issue (FR-32)"), page);
    auto* form = new QFormLayout(direct);
    visId_ = new QLineEdit(direct);
    visName_ = new QLineEdit(direct);
    visPhone_ = new QLineEdit(direct);
    visPlate_ = new QLineEdit(direct);
    visHost_ = new QLineEdit(direct);
    visPurpose_ = new QLineEdit(direct);
    visFrom_ = makeDateTimeEdit(nextHour(0), direct);
    visTo_ = makeDateTimeEdit(nextHour(3), direct);
    directZone_ = new QComboBox(direct);
    form->addRow(tr("ID number:"), visId_);
    form->addRow(tr("Full name:"), visName_);
    form->addRow(tr("Phone:"), visPhone_);
    form->addRow(tr("Vehicle plate:"), visPlate_);
    form->addRow(tr("Host department:"), visHost_);
    form->addRow(tr("Purpose:"), visPurpose_);
    form->addRow(tr("From:"), visFrom_);
    form->addRow(tr("To:"), visTo_);
    form->addRow(tr("Zone:"), directZone_);
    auto* issueDirect = button(tr("Issue QR pass"), direct);
    form->addRow(issueDirect);
    top->addWidget(direct, 2);
    layout->addLayout(top, 3);

    layout->addWidget(new QLabel(tr("All visitor passes"), page));
    visitorPasses_ = makeTable({tr("Pass"), tr("Visitor"), tr("Plate"), tr("Zone"), tr("From"), tr("To"), tr("Status")}, page);
    layout->addWidget(visitorPasses_, 2);
    auto* show = button(tr("Show / print / share QR pass"), page, "secondary");
    layout->addWidget(show, 0, Qt::AlignLeft);

    connect(issue, &QPushButton::clicked, this, [this] {
        const QString id = selectedText(visitorRequests_);
        if (id.isEmpty()) return;
        std::shared_ptr<VisitorPermit> pass;
        if (showResult(this, app_.visitors().issuePass(ss(id), ss(visitorZone_->currentData().toString()), pass),
                       tr("Visitor pass")))
            showVisitorPass(qs(pass->getPermitId()));
    });
    connect(decline, &QPushButton::clicked, this, [this] {
        const QString id = selectedText(visitorRequests_);
        if (!id.isEmpty()) showResult(this, app_.visitors().rejectRequest(ss(id)), tr("Visitor request"));
    });
    connect(issueDirect, &QPushButton::clicked, this, [this] {
        const VisitorDetails details{ss(visId_->text()),   ss(visName_->text()), ss(visPhone_->text()),
                                     ss(visPlate_->text()), ss(visHost_->text()), ss(visPurpose_->text())};
        std::shared_ptr<VisitorPermit> pass;
        if (showResult(this,
                       app_.visitors().registerAndIssue(details, fromQDateTime(visFrom_->dateTime()),
                                                        fromQDateTime(visTo_->dateTime()),
                                                        ss(directZone_->currentData().toString()), pass),
                       tr("Visitor pass"))) {
            for (auto* field : {visId_, visName_, visPhone_, visPlate_, visHost_, visPurpose_}) field->clear();
            showVisitorPass(qs(pass->getPermitId()));
        }
    });
    connect(show, &QPushButton::clicked, this, [this] { showVisitorPass(selectedText(visitorPasses_)); });
    return page;
}

void AdminView::showVisitorPass(const QString& permitId) {
    const auto pass = std::dynamic_pointer_cast<VisitorPermit>(app_.system().findPermit(ss(permitId)));
    if (!pass || pass->getQrCode().empty()) return;
    const auto visitor = pass->getVisitor();
    const auto zone = pass->getZone();
    const QString details = tr("Visitor: %1\nPlate: %2\nZone: %3\nValid: %4  ->  %5")
                                .arg(visitor ? qs(visitor->getFullName()) : "-", qs(pass->getVisitorPlate()),
                                     zone ? qs(zone->getName()) : "-", formatTime(pass->getValidFrom()),
                                     formatTime(pass->getValidTo()));
    QrPassDialog(tr("Visitor pass %1").arg(permitId), qs(pass->getQrCode()), details, this).exec();
}

void AdminView::refreshVisitors() {
    QString selected = selectedText(visitorRequests_);
    const auto pending = app_.visitors().pendingRequests();
    visitorRequests_->setRowCount(static_cast<int>(pending.size()));
    for (int row = 0; row < static_cast<int>(pending.size()); ++row) {
        const auto& p = pending[static_cast<std::size_t>(row)];
        const auto v = p->getVisitor();
        fillRow(visitorRequests_, row,
                {qs(p->getPermitId()), v ? qs(v->getFullName()) + "\n" + qs(v->getVisitorId()) : "-",
                 v ? qs(v->getPhone()) : "-", qs(p->getVisitorPlate()), v ? qs(v->getHostDepartment()) : "-",
                 formatTime(p->getValidFrom()) + "\n" + tr("to ") + formatTime(p->getValidTo())});
    }
    reselect(visitorRequests_, selected);
    tabs_->setTabText(4, pending.empty() ? tr("Visitors") : tr("Visitors (%1)").arg(pending.size()));

    selected = selectedText(visitorPasses_);
    const auto passes = app_.visitors().allPasses();
    visitorPasses_->setRowCount(static_cast<int>(passes.size()));
    for (int row = 0; row < static_cast<int>(passes.size()); ++row) {
        const auto& p = passes[static_cast<std::size_t>(row)];
        const auto v = p->getVisitor();
        const auto z = p->getZone();
        fillRow(visitorPasses_, row,
                {qs(p->getPermitId()), v ? qs(v->getFullName()) : "-", qs(p->getVisitorPlate()), z ? qs(z->getName()) : "-",
                 formatTime(p->getValidFrom()), formatTime(p->getValidTo()), qs(p->getStatus())});
    }
    colorizeColumn(visitorPasses_, 6);
    reselect(visitorPasses_, selected);
}

// ============================================================= enforcement ==
QWidget* AdminView::buildEnforcementTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(pageTitle(tr("Violations and fines"), page));
    violations_ = makeTable({tr("Violation"), tr("Plate"), tr("Owner"), tr("Type"), tr("Location"), tr("Recorded"), tr("Fine"),
                             tr("Amount"), tr("Due"), tr("Status")},
                            page);
    layout->addWidget(violations_, 2);
    layout->addWidget(pageTitle(tr("Security alerts"), page));
    alerts_ = makeTable({tr("Alert"), tr("Type"), tr("Raised"), tr("Status"), tr("Description")}, page);
    wrapText(alerts_);
    layout->addWidget(alerts_, 1);
    auto* ack = button(tr("Acknowledge alert"), page, "secondary");
    layout->addWidget(ack, 0, Qt::AlignLeft);
    connect(ack, &QPushButton::clicked, this, [this] {
        const QString id = selectedText(alerts_);
        if (!id.isEmpty()) showResult(this, app_.enforcement().acknowledgeAlert(ss(id)), tr("Alert"));
    });
    return page;
}

void AdminView::refreshEnforcement() {
    const auto& violations = app_.system().violations();
    violations_->setRowCount(static_cast<int>(violations.size()));
    for (int i = 0; i < static_cast<int>(violations.size()); ++i) {
        const auto& v = violations[violations.size() - 1 - static_cast<std::size_t>(i)];
        const auto vehicle = v->getVehicle();
        const auto owner = vehicle ? vehicle->getOwner() : nullptr;
        const auto fine = v->getFine();
        fillRow(violations_, i,
                {qs(v->getViolationId()), qs(v->getPlateNumber()), owner ? qs(owner->getFullName()) : tr("UNREGISTERED"),
                 qs(v->getViolationType()), qs(v->getLocation()), formatTime(v->getRecordedAt()),
                 fine ? qs(fine->getFineId()) : "-", fine ? qs(TextUtil::formatMoney(fine->getAmount())) : "-",
                 fine ? formatTime(fine->getDueDate()) : "-", fine ? qs(fine->getStatus()) : tr("no fine")});
    }
    colorizeColumn(violations_, 9);

    const QString selected = selectedText(alerts_);
    const auto& alerts = app_.system().alerts();
    alerts_->setRowCount(static_cast<int>(alerts.size()));
    for (int i = 0; i < static_cast<int>(alerts.size()); ++i) {
        const auto& a = alerts[alerts.size() - 1 - static_cast<std::size_t>(i)];
        fillRow(alerts_, i,
                {qs(a->getAlertId()), qs(a->getAlertType()), formatTime(a->getCreatedAt()), qs(a->getStatus()),
                 qs(a->getDescription())});
    }
    colorizeColumn(alerts_, 3);
    reselect(alerts_, selected);
}

// =================================================================== gates ==
QWidget* AdminView::buildGatesTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(pageTitle(tr("Electronic gates"), page));
    gates_ = makeTable({tr("Gate"), tr("Zone"), tr("Location"), tr("Status"), tr("Failed scans")}, page);
    layout->addWidget(gates_, 1);
    auto* row = new QHBoxLayout();
    auto* overrideButton = button(tr("Manual override - open gate"), page, "danger");
    auto* close = button(tr("Close gate"), page, "secondary");
    row->addWidget(overrideButton);
    row->addWidget(close);
    row->addStretch();
    layout->addLayout(row);
    layout->addWidget(pageTitle(tr("Access log (entries, exits, denials)"), page));
    accessLog_ = makeTable({tr("Time"), tr("Event"), tr("Method"), tr("Details")}, page);
    layout->addWidget(accessLog_, 2);
    connect(overrideButton, &QPushButton::clicked, this, [this] {
        const QString id = selectedText(gates_);
        if (!id.isEmpty()) showResult(this, app_.admin().manualOverride(ss(id)), tr("Manual override"));
    });
    connect(close, &QPushButton::clicked, this, [this] {
        const QString id = selectedText(gates_);
        if (!id.isEmpty()) showResult(this, app_.simulation().closeGate(ss(id)), tr("Gate"));
    });
    return page;
}

void AdminView::refreshGates() {
    const QString selected = selectedText(gates_);
    const auto gates = app_.system().gates();
    gates_->setRowCount(static_cast<int>(gates.size()));
    for (int row = 0; row < static_cast<int>(gates.size()); ++row) {
        const auto& g = gates[static_cast<std::size_t>(row)];
        const auto zone = g->getZone();
        fillRow(gates_, row,
                {qs(g->getGateId()), zone ? qs(zone->getName()) : "-", qs(g->getLocation()), qs(g->getGateStatus()),
                 QString::number(g->getVerifier().getFailedAttempts())});
    }
    colorizeColumn(gates_, 3);
    reselect(gates_, selected);

    const auto& logs = app_.system().accessLogs();
    const int count = static_cast<int>(std::min<std::size_t>(logs.size(), 200));
    accessLog_->setRowCount(count);
    for (int i = 0; i < count; ++i) {
        const auto& log = logs[logs.size() - 1 - static_cast<std::size_t>(i)];
        fillRow(accessLog_, i, {formatTime(log.getTimestamp()), qs(log.getEventType()), qs(log.getMethod()), qs(log.getResult())});
    }
    colorizeColumn(accessLog_, 1);
}

// ================================================================= reports ==
QWidget* AdminView::buildReportsTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(pageTitle(tr("Reports for university management (FR-46)"), page));
    auto* row = new QHBoxLayout();
    reportType_ = new QComboBox(page);
    reportType_->addItems({qs(Report::kUsage), qs(Report::kViolations), qs(Report::kPeakDemand)});
    reportFrom_ = new QDateEdit(simulatedNow().date().addDays(-7), page);
    reportTo_ = new QDateEdit(simulatedNow().date(), page);
    for (auto* edit : {reportFrom_, reportTo_}) {
        edit->setCalendarPopup(true);
        edit->setDisplayFormat("yyyy-MM-dd");
    }
    auto* generate = button(tr("Generate"), page);
    row->addWidget(new QLabel(tr("Report:"), page));
    row->addWidget(reportType_);
    row->addWidget(new QLabel(tr("From:"), page));
    row->addWidget(reportFrom_);
    row->addWidget(new QLabel(tr("To:"), page));
    row->addWidget(reportTo_);
    row->addWidget(generate);
    row->addStretch();
    layout->addLayout(row);
    auto* splitter = new QSplitter(page);
    reportHistory_ = makeTable({tr("Report"), tr("Type"), tr("Generated")}, splitter);
    reportText_ = new QPlainTextEdit(splitter);
    reportText_->setReadOnly(true);
    reportText_->setStyleSheet("QPlainTextEdit{font-family:monospace;}");
    splitter->addWidget(reportHistory_);
    splitter->addWidget(reportText_);
    splitter->setStretchFactor(1, 3);
    layout->addWidget(splitter, 1);

    connect(generate, &QPushButton::clicked, this, [this] {
        std::shared_ptr<Report> report;
        const auto start = fromQDateTime(QDateTime(reportFrom_->date(), QTime(0, 0)));
        const auto end = fromQDateTime(QDateTime(reportTo_->date(), QTime(23, 59, 59)));
        const OpResult result = app_.reports().generate(ss(reportType_->currentText()), start, end, report);
        if (!result.ok) {
            QMessageBox::warning(this, tr("Report"), qs(result.message));
            return;
        }
        reportText_->setPlainText(qs(report->getContent()));
    });
    connect(reportHistory_, &QTableWidget::itemSelectionChanged, this, [this] {
        const QString id = selectedText(reportHistory_);
        for (const auto& report : app_.reports().history())
            if (qs(report->getReportId()) == id) reportText_->setPlainText(qs(report->getContent()));
    });
    return page;
}

void AdminView::refreshReports() {
    const QString selected = selectedText(reportHistory_);
    reportHistory_->blockSignals(true);
    const auto history = app_.reports().history();
    reportHistory_->setRowCount(static_cast<int>(history.size()));
    for (int i = 0; i < static_cast<int>(history.size()); ++i) {
        const auto& r = history[history.size() - 1 - static_cast<std::size_t>(i)];
        fillRow(reportHistory_, i, {qs(r->getReportId()), qs(r->getReportType()), formatTime(r->getGeneratedAt())});
    }
    reselect(reportHistory_, selected);
    reportHistory_->blockSignals(false);
}
