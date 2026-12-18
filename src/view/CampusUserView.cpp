#include "CampusUserView.h"

#include "ApplicationController.h"
#include "Faculty.h"
#include "Fine.h"
#include "NavigationService.h"
#include "Notification.h"
#include "ParkingMapWidget.h"
#include "ParkingSpace.h"
#include "ParkingZone.h"
#include "Payment.h"
#include "PaymentDialog.h"
#include "QrCodeWidget.h"
#include "RegisterVehicleDialog.h"
#include "Reservation.h"
#include "UniversityPermit.h"
#include "User.h"
#include "Vehicle.h"
#include "VehicleRegistrationRequest.h"
#include "ViewUtils.h"
#include "Violation.h"
#include "support/ParkingRules.h"
#include "support/TextUtil.h"

#include <QComboBox>
#include <QDateTimeEdit>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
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

CampusUserView::CampusUserView(ApplicationController& app, QWidget* parent) : QWidget(parent), app_(app) {
    auto* layout = new QVBoxLayout(this);
    tabs_ = new QTabWidget(this);
    tabs_->addTab(scrollablePage(buildPermitTab()), tr("My Permit"));
    tabs_->addTab(scrollablePage(buildVehiclesTab()), tr("My Vehicles"));
    tabs_->addTab(scrollablePage(buildAvailabilityTab()), tr("Parking Availability"));
    tabs_->addTab(scrollablePage(buildMapTab()), tr("Map && Navigation"));
    tabs_->addTab(scrollablePage(buildReservationsTab()), tr("Reservations"));
    tabs_->addTab(scrollablePage(buildFinesTab()), tr("Fines && Violations"));
    tabs_->addTab(scrollablePage(buildNotificationsTab()), tr("Notifications"));
    layout->addWidget(tabs_);
}

void CampusUserView::showFirstTab() { tabs_->setCurrentIndex(0); }

void CampusUserView::refresh() {
    if (!app_.auth().currentUser()) return;
    refreshPermit();
    refreshVehicles();
    refreshAvailability();
    refreshMap();
    refreshReservations();
    refreshFines();
    refreshNotifications();
}

// ===================================================================== permit ==
QWidget* CampusUserView::buildPermitTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(pageTitle(tr("My parking permit"), page));
    auto* row = new QHBoxLayout();
    permitQr_ = new QrCodeWidget(page);
    permitQr_->setMinimumSize(240, 240);
    row->addWidget(permitQr_);
    auto* right = new QVBoxLayout();
    permitDetails_ = new QLabel(page);
    permitDetails_->setObjectName("card");
    permitDetails_->setWordWrap(true);
    permitDetails_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    permitDetails_->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    right->addWidget(permitDetails_, 1);
    openPassButton_ = new QPushButton(tr("Open QR pass (display / print / save / share)"), page);
    right->addWidget(openPassButton_);
    row->addLayout(right, 1);
    layout->addLayout(row);
    layout->addWidget(hint(tr("At the gate you can tap your university RFID card or show this QR code - both identify the "
                              "same permit (FR-16, FR-17)."),
                           page));
    layout->addStretch();
    connect(openPassButton_, &QPushButton::clicked, this, &CampusUserView::openPermitPass);
    return page;
}

void CampusUserView::refreshPermit() {
    const auto user = app_.auth().currentUser();
    const auto permit = user->getPermit();
    if (!permit) {
        permitQr_->setText({});
        openPassButton_->setEnabled(false);
        permitDetails_->setText(tr("<b>No permit yet.</b><br><br>Register a vehicle under <i>My Vehicles</i> and pay the fee. "
                                   "Once the parking administration approves it, your permit appears here, linked to your "
                                   "university RFID card <b>%1</b> and a unique QR code.")
                                    .arg(qs(user->getRfidCardId())));
        return;
    }
    permitQr_->setText(qs(permit->getQrCode()));
    openPassButton_->setEnabled(true);
    QStringList vehicles;
    for (const auto& vehicle : user->getVehicles())
        if (vehicle->getPermit() == permit) vehicles << qs(vehicle->getLicensePlate() + " (" + vehicle->getMake() + " " + vehicle->getModel() + ")");
    QStringList zones;
    for (const auto& zone : user->viewZoneAvailability()) zones << qs(zone->getName());
    const QString status = qs(permit->getStatus());
    QString warning;
    if (permit->getStatus() == Permit::kSuspended)
        warning = tr("<br><br><span style='color:#c02323'><b>Suspended because of overdue fines.</b> Pay them under "
                     "<i>Fines &amp; Violations</i> to restore access.</span>");
    permitDetails_->setText(tr("<b>Permit %1</b> &nbsp; <span style='color:%2'><b>%3</b></span><br><br>"
                               "Holder: %4 (%5)<br>RFID card: %6<br>Issued: %7<br>Valid until: %8<br>"
                               "Vehicles: %9<br>Permitted zones: %10%11")
                                .arg(qs(permit->getPermitId()), statusColor(status).name(), status,
                                     qs(user->getFullName()), qs(user->getCategory()), qs(permit->getRfidCardId()),
                                     formatTime(permit->getIssueDate()), formatTime(permit->getExpiryDate()),
                                     vehicles.isEmpty() ? tr("-") : vehicles.join(", "),
                                     zones.isEmpty() ? tr("-") : zones.join(", "), warning));
}

void CampusUserView::openPermitPass() {
    const auto user = app_.auth().currentUser();
    const auto permit = user ? user->getPermit() : nullptr;
    if (!permit) return;
    const QString details = tr("Permit %1 - %2\nHolder: %3\nRFID card: %4\nValid until: %5")
                                .arg(qs(permit->getPermitId()), qs(permit->getStatus()), qs(user->getFullName()),
                                     qs(permit->getRfidCardId()), formatTime(permit->getExpiryDate()));
    QrPassDialog(tr("Erkenly parking permit"), qs(permit->getQrCode()), details, this).exec();
}

// =================================================================== vehicles ==
QWidget* CampusUserView::buildVehiclesTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(pageTitle(tr("My vehicles"), page));
    vehicleLimit_ = hint({}, page);
    layout->addWidget(vehicleLimit_);
    vehicles_ = makeTable({tr("Vehicle ID"), tr("Plate"), tr("Make"), tr("Model"), tr("Colour"), tr("Status"), tr("Permit")}, page);
    layout->addWidget(vehicles_, 1);
    auto* buttons = new QHBoxLayout();
    auto* add = new QPushButton(tr("Register new vehicle"), page);
    auto* edit = new QPushButton(tr("Edit model / colour"), page);
    edit->setProperty("secondary", true);
    buttons->addWidget(add);
    buttons->addWidget(edit);
    buttons->addStretch();
    layout->addLayout(buttons);
    layout->addWidget(new QLabel(tr("Registration requests"), page));
    requests_ = makeTable({tr("Request"), tr("Plate"), tr("Fee"), tr("Status"), tr("Receipt"), tr("Note")}, page);
    layout->addWidget(requests_, 1);
    connect(add, &QPushButton::clicked, this, &CampusUserView::registerVehicle);
    connect(edit, &QPushButton::clicked, this, &CampusUserView::editVehicle);
    return page;
}

void CampusUserView::refreshVehicles() {
    const auto user = app_.auth().currentUser();
    const QString selected = selectedText(vehicles_);
    const auto vehicles = app_.vehicles().myVehicles();
    vehicles_->setRowCount(static_cast<int>(vehicles.size()));
    for (int row = 0; row < static_cast<int>(vehicles.size()); ++row) {
        const auto& v = vehicles[static_cast<std::size_t>(row)];
        fillRow(vehicles_, row,
                {qs(v->getVehicleId()), qs(v->getLicensePlate()), qs(v->getMake()), qs(v->getModel()), qs(v->getColor()),
                 qs(v->getRegistrationStatus()), v->getPermit() ? qs(v->getPermit()->getPermitId()) : "-"});
    }
    colorizeColumn(vehicles_, 5);
    reselect(vehicles_, selected);

    const auto requests = app_.vehicles().myRequests();
    requests_->setRowCount(static_cast<int>(requests.size()));
    for (int row = 0; row < static_cast<int>(requests.size()); ++row) {
        const auto& r = requests[static_cast<std::size_t>(row)];
        fillRow(requests_, row,
                {qs(r->getRequestId()), qs(r->getPlateNumber()), qs(TextUtil::formatMoney(r->getFeeAmount())),
                 qs(r->getStatus()), r->getPayment() ? qs(r->getPayment()->getPaymentId()) : "-", qs(r->getRejectionReason())});
    }
    colorizeColumn(requests_, 3);
    vehicleLimit_->setText(tr("%1 accounts may register up to %2 vehicle(s); you currently have %3. Fee: %4 per registration.")
                               .arg(qs(user->getCategory()))
                               .arg(ParkingRules::maxVehicles(user->getCategory()))
                               .arg(user->countActiveVehicles())
                               .arg(qs(TextUtil::formatMoney(ParkingRules::registrationFee(user->getCategory())))));
}

void CampusUserView::registerVehicle() {
    RegisterVehicleDialog dialog(app_, this);
    dialog.exec();
    refresh();
}

void CampusUserView::editVehicle() {
    const QString vehicleId = selectedText(vehicles_);
    if (vehicleId.isEmpty()) {
        QMessageBox::information(this, tr("Edit vehicle"), tr("Select a vehicle first."));
        return;
    }
    const auto row = vehicles_->currentRow();
    bool ok = false;
    const QString model = QInputDialog::getText(this, tr("Edit vehicle"), tr("Model:"), QLineEdit::Normal,
                                                vehicles_->item(row, 3)->text(), &ok);
    if (!ok) return;
    const QString color = QInputDialog::getText(this, tr("Edit vehicle"), tr("Colour:"), QLineEdit::Normal,
                                                vehicles_->item(row, 4)->text(), &ok);
    if (!ok) return;
    showResult(this, app_.vehicles().updateVehicleDetails(ss(vehicleId), ss(model), ss(color)), tr("Edit vehicle"));
}

// =============================================================== availability ==
QWidget* CampusUserView::buildAvailabilityTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(pageTitle(tr("Real-time parking availability"), page));
    layout->addWidget(hint(tr("Only the zones your permit category may use are listed (FR-23). Counts come from the parking "
                              "sensors and gate events (FR-20, FR-21)."),
                           page));
    facultyZones_ = hint({}, page);
    layout->addWidget(facultyZones_);
    zones_ = makeTable({tr("Zone ID"), tr("Zone"), tr("Capacity"), tr("Occupied"), tr("Reserved"), tr("Available"),
                        tr("Occupancy"), tr("Status"), tr("Sensor feed"), tr("Reservations")},
                       page);
    layout->addWidget(zones_, 1);
    availabilityNotice_ = new QLabel(page);
    availabilityNotice_->setVisible(false);
    layout->addWidget(availabilityNotice_);
    auto* reserve = new QPushButton(tr("Reserve a space in the selected zone"), page);
    layout->addWidget(reserve, 0, Qt::AlignLeft);
    connect(reserve, &QPushButton::clicked, this, [this] {
        const QString zoneId = selectedText(zones_);
        tabs_->setCurrentIndex(4);
        const int index = reserveZone_->findData(zoneId);
        if (index >= 0) reserveZone_->setCurrentIndex(index);
    });
    return page;
}

void CampusUserView::refreshAvailability() {
    const auto user = app_.auth().currentUser();
    const QString selected = selectedText(zones_);
    const auto zones = app_.parking().authorizedZones();
    zones_->setRowCount(static_cast<int>(zones.size()));
    bool allFull = !zones.empty();
    bool anyDelayed = false;
    for (int row = 0; row < static_cast<int>(zones.size()); ++row) {
        const auto& zone = zones[static_cast<std::size_t>(row)];
        const bool delayed = app_.parking().isFeedDelayed(*zone);
        anyDelayed = anyDelayed || delayed;
        allFull = allFull && zone->getAvailableSpaces() == 0;
        const int percent = zone->getCapacity() == 0 ? 0
                                                     : (zone->getCapacity() - zone->getAvailableSpaces()) * 100 / zone->getCapacity();
        fillRow(zones_, row,
                {qs(zone->getZoneId()), qs(zone->getName()), QString::number(zone->getCapacity()),
                 QString::number(zone->getOccupiedSpaces()), QString::number(zone->getReservedSpaces()),
                 QString::number(zone->getAvailableSpaces()), QString::number(percent) + "%", qs(zone->getStatusLabel()),
                 delayed ? tr("Status delayed (last known)") : tr("Live"),
                 zone->isReservationEnabled() ? tr("Enabled") : tr("Disabled")});
        if (delayed) zones_->item(row, 8)->setForeground(QColor(0xc0, 0x23, 0x23));
    }
    colorizeColumn(zones_, 7);
    reselect(zones_, selected);

    QStringList notices;
    if (zones.empty()) notices << tr("No parking zone is currently open to your category.");
    if (allFull) notices << tr("All zones you may use are full right now - try off-peak hours or the overflow lot (UC-04 4a).");
    if (anyDelayed) notices << tr("(!) Some sensor feeds are offline: those zones show the last known counts (FR-22).");
    availabilityNotice_->setVisible(!notices.isEmpty());
    if (!notices.isEmpty()) setBanner(availabilityNotice_, false, notices.join('\n'));

    if (const auto faculty = std::dynamic_pointer_cast<Faculty>(user)) {
        QStringList names;
        for (const auto& zone : faculty->viewFacultyZones()) names << qs(zone->getName());
        facultyZones_->setText(tr("Designated teaching-staff zones for verified faculty (UR-TS-01): %1")
                                   .arg(names.isEmpty() ? tr("none") : names.join(", ")));
        facultyZones_->setVisible(true);
    } else {
        facultyZones_->setVisible(false);
    }
}

// ======================================================================== map ==
QWidget* CampusUserView::buildMapTab() {
    auto* page = new QWidget(this);
    auto* layout = new QHBoxLayout(page);
    map_ = new ParkingMapWidget(page);
    layout->addWidget(map_, 3);

    auto* side = new QVBoxLayout();
    side->addWidget(pageTitle(tr("Navigation"), page));
    mapSelection_ = new QLabel(tr("Click a zone on the map."), page);
    mapSelection_->setObjectName("card");
    mapSelection_->setWordWrap(true);
    side->addWidget(mapSelection_);
    auto* form = new QFormLayout();
    landmark_ = new QComboBox(page);
    for (const auto& landmark : NavigationService::landmarks()) landmark_->addItem(qs(landmark.name));
    form->addRow(tr("Start from:"), landmark_);
    side->addLayout(form);
    auto* go = new QPushButton(tr("Get directions"), page);
    side->addWidget(go);
    route_ = new QPlainTextEdit(page);
    route_->setReadOnly(true);
    side->addWidget(route_, 1);
    side->addWidget(hint(tr("Directions are only given to zones you are authorized to use (FR-24)."), page));
    layout->addLayout(side, 2);

    connect(map_, &ParkingMapWidget::zoneClicked, this, [this](const QString& zoneId) {
        const auto zone = app_.system().findZone(ss(zoneId));
        if (!zone) return;
        const bool authorized = app_.parking().isAuthorized(*zone);
        mapSelection_->setText(tr("<b>%1</b><br>%2 of %3 spaces free - %4<br>%5")
                                   .arg(qs(zone->getName()))
                                   .arg(zone->getAvailableSpaces())
                                   .arg(zone->getCapacity())
                                   .arg(qs(zone->getStatusLabel()))
                                   .arg(authorized ? tr("You may park here.") : tr("<span style='color:#c02323'>Not permitted for your category.</span>")));
        map_->clearRoute();
        route_->clear();
    });
    connect(go, &QPushButton::clicked, this, &CampusUserView::navigate);
    return page;
}

void CampusUserView::refreshMap() {
    QVector<ParkingMapWidget::ZoneMarker> markers;
    for (const auto& zone : app_.parking().mapZones()) {
        ParkingMapWidget::ZoneMarker marker;
        marker.zoneId = qs(zone->getZoneId());
        marker.name = qs(zone->getName());
        marker.latitude = zone->getLatitude();
        marker.longitude = zone->getLongitude();
        marker.available = zone->getAvailableSpaces();
        marker.capacity = zone->getCapacity();
        marker.status = qs(zone->getStatusLabel());
        marker.authorized = app_.parking().isAuthorized(*zone);
        marker.delayed = app_.parking().isFeedDelayed(*zone);
        markers.push_back(marker);
    }
    QVector<ParkingMapWidget::Landmark> landmarks;
    for (const auto& landmark : NavigationService::landmarks())
        landmarks.push_back({qs(landmark.name), landmark.latitude, landmark.longitude});
    map_->setData(markers, landmarks);
}

void CampusUserView::navigate() {
    const QString zoneId = map_->selectedZone();
    if (zoneId.isEmpty()) {
        QMessageBox::information(this, tr("Navigation"), tr("Click a zone on the map first."));
        return;
    }
    std::string route;
    const OpResult result = app_.parking().navigate(ss(zoneId), ss(landmark_->currentText()), route);
    if (!result.ok) {
        map_->clearRoute();
        route_->setPlainText(qs(result.message));
        return;
    }
    map_->showRoute(landmark_->currentText(), zoneId);
    route_->setPlainText(qs(route));
}

// =============================================================== reservations ==
QWidget* CampusUserView::buildReservationsTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(pageTitle(tr("Reserve a parking space"), page));
    auto* box = new QGroupBox(tr("New reservation"), page);
    auto* form = new QFormLayout(box);
    reserveZone_ = new QComboBox(box);
    reserveStart_ = makeDateTimeEdit(nextHour(0), box);
    reserveEnd_ = makeDateTimeEdit(nextHour(2), box);
    reserveSpace_ = new QComboBox(box);
    form->addRow(tr("Zone:"), reserveZone_);
    form->addRow(tr("Arrival (start):"), reserveStart_);
    form->addRow(tr("Leave (end):"), reserveEnd_);
    form->addRow(tr("Space:"), reserveSpace_);
    auto* buttons = new QHBoxLayout();
    auto* find = new QPushButton(tr("Refresh free spaces"), box);
    find->setProperty("secondary", true);
    auto* reserve = new QPushButton(tr("Reserve"), box);
    buttons->addWidget(find);
    buttons->addStretch();
    buttons->addWidget(reserve);
    form->addRow(buttons);
    layout->addWidget(box);
    layout->addWidget(hint(tr("Requires an active approved permit and no overdue fines (FR-27). Arrive within %1 minutes of the "
                              "start time or the space is released automatically (FR-30). Reservations start within %2 h and "
                              "last up to %3 h.")
                               .arg(ParkingRules::kReservationGraceMinutes)
                               .arg(ParkingRules::kReservationMaxLeadHours)
                               .arg(ParkingRules::kReservationMaxHours),
                           page));
    reservations_ = makeTable({tr("Confirmation code"), tr("Zone"), tr("Space"), tr("From"), tr("To"), tr("Status")}, page);
    layout->addWidget(reservations_, 1);
    auto* cancel = new QPushButton(tr("Cancel selected reservation"), page);
    cancel->setProperty("danger", true);
    layout->addWidget(cancel, 0, Qt::AlignLeft);

    connect(find, &QPushButton::clicked, this, &CampusUserView::findSpaces);
    connect(reserveZone_, &QComboBox::currentIndexChanged, this, &CampusUserView::findSpaces);
    connect(reserveStart_, &QDateTimeEdit::dateTimeChanged, this, &CampusUserView::findSpaces);
    connect(reserveEnd_, &QDateTimeEdit::dateTimeChanged, this, &CampusUserView::findSpaces);
    connect(reserve, &QPushButton::clicked, this, &CampusUserView::reserve);
    connect(cancel, &QPushButton::clicked, this, &CampusUserView::cancelReservation);
    return page;
}

void CampusUserView::refreshReservations() {
    const QString currentZone = reserveZone_->currentData().toString();
    reserveZone_->blockSignals(true);
    reserveZone_->clear();
    for (const auto& zone : app_.parking().authorizedZones())
        if (zone->isReservationEnabled()) reserveZone_->addItem(qs(zone->getName()), qs(zone->getZoneId()));
    const int index = reserveZone_->findData(currentZone);
    reserveZone_->setCurrentIndex(index >= 0 ? index : 0);
    reserveZone_->blockSignals(false);
    findSpaces();

    const QString selected = selectedText(reservations_);
    const auto reservations = app_.parking().myReservations();
    reservations_->setRowCount(static_cast<int>(reservations.size()));
    for (int row = 0; row < static_cast<int>(reservations.size()); ++row) {
        const auto& r = reservations[static_cast<std::size_t>(row)];
        const auto space = r->getSpace();
        const auto zone = space ? app_.system().zoneOfSpace(space->getSpaceId()) : nullptr;
        fillRow(reservations_, row,
                {qs(r->getReservationId()), zone ? qs(zone->getName()) : "-", space ? qs(space->getSpaceNumber()) : "-",
                 formatTime(r->getStartTime()), formatTime(r->getEndTime()), qs(r->getStatus())});
    }
    colorizeColumn(reservations_, 5);
    reselect(reservations_, selected);
}

void CampusUserView::findSpaces() {
    const QString previous = reserveSpace_->currentData().toString();
    reserveSpace_->clear();
    reserveSpace_->addItem(tr("Auto-assign a free space"), QString());
    const QString zoneId = reserveZone_->currentData().toString();
    if (zoneId.isEmpty()) return;
    for (const auto& space : app_.parking().reservableSpaces(ss(zoneId), fromQDateTime(reserveStart_->dateTime()),
                                                              fromQDateTime(reserveEnd_->dateTime())))
        reserveSpace_->addItem(tr("Space %1").arg(qs(space->getSpaceNumber())), qs(space->getSpaceId()));
    const int index = reserveSpace_->findData(previous);
    if (index >= 0) reserveSpace_->setCurrentIndex(index);
}

void CampusUserView::reserve() {
    const QString zoneId = reserveZone_->currentData().toString();
    if (zoneId.isEmpty()) {
        QMessageBox::information(this, tr("Reserve"), tr("No zone you may use has reservations enabled (FR-26)."));
        return;
    }
    showResult(this,
               app_.parking().reserve(ss(zoneId), ss(reserveSpace_->currentData().toString()),
                                      fromQDateTime(reserveStart_->dateTime()), fromQDateTime(reserveEnd_->dateTime())),
               tr("Reserve parking space"));
}

void CampusUserView::cancelReservation() {
    const QString id = selectedText(reservations_);
    if (id.isEmpty()) {
        QMessageBox::information(this, tr("Cancel reservation"), tr("Select a reservation first."));
        return;
    }
    showResult(this, app_.parking().cancelReservation(ss(id)), tr("Cancel reservation"));
}

// ====================================================================== fines ==
QWidget* CampusUserView::buildFinesTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(pageTitle(tr("Fines & violations"), page));
    finesNotice_ = new QLabel(page);
    layout->addWidget(finesNotice_);
    auto* splitter = new QSplitter(page);
    fines_ = makeTable({tr("Fine"), tr("Violation"), tr("Plate"), tr("Type"), tr("Location"), tr("Recorded"), tr("Amount"),
                        tr("Due"), tr("Status")},
                       splitter);
    fines_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    splitter->addWidget(fines_);
    auto* detail = new QWidget(splitter);
    auto* detailLayout = new QVBoxLayout(detail);
    evidence_ = new QLabel(tr("Select a fine to see its evidence."), detail);
    evidence_->setAlignment(Qt::AlignCenter);
    evidence_->setMinimumSize(260, 180);
    evidence_->setObjectName("card");
    fineDescription_ = new QLabel(detail);
    fineDescription_->setWordWrap(true);
    detailLayout->addWidget(evidence_, 1);
    detailLayout->addWidget(fineDescription_);
    splitter->addWidget(detail);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    splitter->setSizes({880, 400});
    layout->addWidget(splitter, 1);
    payButton_ = new QPushButton(tr("Pay selected fine(s)"), page);
    layout->addWidget(payButton_, 0, Qt::AlignLeft);
    connect(fines_, &QTableWidget::itemSelectionChanged, this, &CampusUserView::showFineDetails);
    connect(payButton_, &QPushButton::clicked, this, &CampusUserView::payFines);
    return page;
}

void CampusUserView::refreshFines() {
    const QStringList selected = selectedKeys(fines_);
    const auto fines = app_.enforcement().myFines();
    fines_->setRowCount(static_cast<int>(fines.size()));
    int unpaid = 0;
    double outstanding = 0;
    for (int row = 0; row < static_cast<int>(fines.size()); ++row) {
        const auto& fine = fines[static_cast<std::size_t>(row)];
        const auto violation = fine->getViolation();
        if (!fine->isPaid()) {
            ++unpaid;
            outstanding += fine->getAmount();
        }
        fillRow(fines_, row,
                {qs(fine->getFineId()), violation ? qs(violation->getViolationId()) : "-",
                 violation ? qs(violation->getPlateNumber()) : "-", violation ? qs(violation->getViolationType()) : "-",
                 violation ? qs(violation->getLocation()) : "-", violation ? formatTime(violation->getRecordedAt()) : "-",
                 qs(TextUtil::formatMoney(fine->getAmount())), formatTime(fine->getDueDate()), qs(fine->getStatus())});
    }
    colorizeColumn(fines_, 8);
    for (const auto& key : selected) {
        for (int row = 0; row < fines_->rowCount(); ++row)
            if (fines_->item(row, 0)->text() == key) fines_->selectionModel()->select(
                fines_->model()->index(row, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    }
    if (unpaid == 0) {
        setBanner(finesNotice_, true, tr("No unpaid fines on your account."));   // UC-07 2a
        payButton_->setEnabled(false);
    } else {
        setBanner(finesNotice_, false,
                  tr("%1 unpaid fine(s), %2 outstanding. Overdue fines suspend your permit and reservations until paid.")
                      .arg(unpaid)
                      .arg(qs(TextUtil::formatMoney(outstanding))));
        payButton_->setEnabled(true);
    }
}

void CampusUserView::showFineDetails() {
    const QString fineId = selectedText(fines_);
    const auto fine = app_.system().findFine(ss(fineId));
    const auto violation = fine ? fine->getViolation() : nullptr;
    if (!violation) {
        evidence_->setPixmap({});
        evidence_->setText(tr("Select a fine to see its evidence."));
        fineDescription_->clear();
        return;
    }
    const QString path = qs(app_.enforcement().evidencePath(*violation));
    const QPixmap photo(path);
    if (photo.isNull()) {
        evidence_->setPixmap({});
        evidence_->setText(tr("Evidence file: %1").arg(QFileInfo(path).fileName()));
    } else {
        fitPixmap(evidence_, photo);
    }
    fineDescription_->setText(tr("<b>%1</b> - %2<br>%3<br>Evidence: %4")
                                  .arg(qs(violation->getViolationId()), qs(violation->getViolationType()),
                                       qs(violation->getDescription()), qs(violation->getEvidenceRef())));
}

void CampusUserView::payFines() {
    std::vector<std::string> ids;
    double total = 0;
    for (const auto& key : selectedKeys(fines_)) {
        const auto fine = app_.system().findFine(ss(key));
        if (fine && !fine->isPaid()) {
            ids.push_back(fine->getFineId());
            total += fine->getAmount();
        }
    }
    if (ids.empty()) {
        QMessageBox::information(this, tr("Pay fines"), tr("Select one or more unpaid fines (Ctrl+click for several)."));
        return;
    }
    QString breakdown = tr("Parking fine payment\n");
    for (const auto& id : ids) {
        const auto fine = app_.system().findFine(id);
        breakdown += QStringLiteral("  %1 : %2\n").arg(qs(id), qs(TextUtil::formatMoney(fine->getAmount())));
    }
    breakdown += tr("  Total    : %1").arg(qs(TextUtil::formatMoney(total)));
    PaymentDialog dialog(tr("Pay parking fines"), breakdown,
                         [this, ids](const std::string& method, PaymentGateway::SimulatedOutcome outcome) {
                             std::shared_ptr<Payment> payment;
                             return app_.enforcement().payFines(ids, method, outcome, payment);
                         },
                         this);
    dialog.exec();
}

// ============================================================== notifications ==
QWidget* CampusUserView::buildNotificationsTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(pageTitle(tr("Notifications"), page));
    notifications_ = makeTable({tr("Sent"), tr("Channel"), tr("Read"), tr("Message")}, page);
    wrapText(notifications_);
    layout->addWidget(notifications_, 1);
    auto* markRead = new QPushButton(tr("Mark all as read"), page);
    layout->addWidget(markRead, 0, Qt::AlignLeft);
    connect(markRead, &QPushButton::clicked, this, &CampusUserView::markAllRead);
    return page;
}

void CampusUserView::refreshNotifications() {
    const auto user = app_.auth().currentUser();
    const auto& all = user->getNotifications();
    notifications_->setRowCount(static_cast<int>(all.size()));
    int unread = 0;
    for (int i = 0; i < static_cast<int>(all.size()); ++i) {
        const auto& n = all[all.size() - 1 - static_cast<std::size_t>(i)];   // newest first
        fillRow(notifications_, i,
                {formatTime(n->getSentAt()), qs(n->getChannel()), n->isRead() ? tr("yes") : tr("NEW"), qs(n->getMessage())});
        if (!n->isRead()) {
            ++unread;
            QFont font = notifications_->item(i, 3)->font();
            font.setBold(true);
            notifications_->item(i, 3)->setFont(font);
        }
    }
    tabs_->setTabText(6, unread > 0 ? tr("Notifications (%1)").arg(unread) : tr("Notifications"));
}

void CampusUserView::markAllRead() {
    const auto user = app_.auth().currentUser();
    if (!user) return;
    for (const auto& notification : user->getNotifications()) notification->markAsRead();
    app_.context().commit();
}
