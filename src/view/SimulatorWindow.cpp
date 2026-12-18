#include "SimulatorWindow.h"

#include "AccessLog.h"
#include "ApplicationController.h"
#include "GateBarrier.h"
#include "Notification.h"
#include "ParkingSensor.h"
#include "ParkingSpace.h"
#include "ParkingZone.h"
#include "ViewUtils.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>

using namespace ViewUtils;

namespace {
QLabel* hint(const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    label->setObjectName("hint");
    label->setWordWrap(true);
    return label;
}
} // namespace

SimulatorWindow::SimulatorWindow(ApplicationController& app, QWidget* parent) : QWidget(parent, Qt::Window), app_(app) {
    setWindowTitle(tr("Erkenly - Hardware & External Systems Simulator"));
    auto* layout = new QVBoxLayout(this);
    auto* intro = hint(tr("The RFID/QR readers, gates, parking sensors, payment gateway, SMS and e-mail services are "
                          "outside the scope of the software, so this window simulates them."),
                       this);
    layout->addWidget(intro);
    auto* tabs = new QTabWidget(this);
    tabs->addTab(scrollablePage(buildGateTab()), tr("Gate scanner"));
    tabs->addTab(scrollablePage(buildSensorTab()), tr("Parking sensors"));
    tabs->addTab(scrollablePage(buildClockTab()), tr("Clock"));
    tabs->addTab(scrollablePage(buildOutboxTab()), tr("SMS / e-mail outbox"));
    layout->addWidget(tabs);
    resize(1000, 680);
}

void SimulatorWindow::refresh() {
    // Gates.
    const QString currentGate = gate_->currentData().toString();
    gate_->blockSignals(true);
    gate_->clear();
    const auto gates = app_.simulation().gates();
    gates_->setRowCount(static_cast<int>(gates.size()));
    for (int row = 0; row < static_cast<int>(gates.size()); ++row) {
        const auto& g = gates[static_cast<std::size_t>(row)];
        const auto zone = g->getZone();
        gate_->addItem(tr("%1 - %2").arg(qs(g->getGateId()), zone ? qs(zone->getName()) : "-"), qs(g->getGateId()));
        fillRow(gates_, row,
                {qs(g->getGateId()), zone ? qs(zone->getName()) : "-", qs(g->getGateStatus()),
                 QString::number(g->getVerifier().getFailedAttempts()), qs(g->getLastMessage())});
    }
    colorizeColumn(gates_, 2);
    const int gateIndex = gate_->findData(currentGate);
    if (gateIndex >= 0) gate_->setCurrentIndex(gateIndex);
    gate_->blockSignals(false);

    // Credentials drop-down (stays editable for unknown / forged credentials).
    const QString typed = credential_->currentText();
    credential_->blockSignals(true);
    credential_->clear();
    for (const auto& value : rfid_->isChecked() ? app_.simulation().knownRfidCards() : app_.simulation().knownQrCodes())
        credential_->addItem(qs(value));
    credential_->setEditText(typed);
    credential_->blockSignals(false);

    // Access log.
    const auto& logs = app_.system().accessLogs();
    const int count = static_cast<int>(std::min<std::size_t>(logs.size(), 100));
    log_->setRowCount(count);
    for (int i = 0; i < count; ++i) {
        const auto& entry = logs[logs.size() - 1 - static_cast<std::size_t>(i)];
        fillRow(log_, i, {formatTime(entry.getTimestamp()), qs(entry.getEventType()), qs(entry.getMethod()), qs(entry.getResult())});
    }
    colorizeColumn(log_, 1);

    // Sensors.
    const QString currentZone = sensorZone_->currentData().toString();
    sensorZone_->blockSignals(true);
    sensorZone_->clear();
    for (const auto& zone : app_.system().zones()) sensorZone_->addItem(qs(zone->getName()), qs(zone->getZoneId()));
    const int zoneIndex = sensorZone_->findData(currentZone);
    if (zoneIndex >= 0) sensorZone_->setCurrentIndex(zoneIndex);
    sensorZone_->blockSignals(false);
    refreshSensors();

    // Clock.
    const long long offsetMinutes = Clock::offset().count() / 60;
    clockLabel_->setText(tr("Simulated time: <b>%1</b> &nbsp; (offset %2 min from real time)")
                             .arg(formatTime(Clock::now()))
                             .arg(offsetMinutes));

    // Outbox (newest first).
    const auto& outbox = app_.simulation().outbox();
    outbox_->setRowCount(static_cast<int>(outbox.size()));
    for (int i = 0; i < static_cast<int>(outbox.size()); ++i) {
        const auto& entry = outbox[outbox.size() - 1 - static_cast<std::size_t>(i)];
        fillRow(outbox_, i,
                {formatTime(entry.notification->getSentAt()), qs(entry.notification->getChannel()), qs(entry.recipient),
                 qs(entry.contact), qs(entry.notification->getMessage())});
    }
}

// ===================================================================== gates ==
QWidget* SimulatorWindow::buildGateTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    auto* grid = new QGridLayout();
    gate_ = new QComboBox(page);
    rfid_ = new QRadioButton(tr("RFID card"), page);
    qr_ = new QRadioButton(tr("QR code"), page);
    rfid_->setChecked(true);
    credential_ = new QComboBox(page);
    credential_->setEditable(true);
    credential_->setMinimumWidth(420);
    auto* in = new QPushButton(tr("Scan at ENTRY"), page);
    auto* out = new QPushButton(tr("Scan at EXIT"), page);
    out->setProperty("secondary", true);
    grid->addWidget(new QLabel(tr("Gate:"), page), 0, 0);
    grid->addWidget(gate_, 0, 1, 1, 3);
    grid->addWidget(new QLabel(tr("Credential:"), page), 1, 0);
    grid->addWidget(rfid_, 1, 1);
    grid->addWidget(qr_, 1, 2);
    grid->addWidget(credential_, 2, 1, 1, 3);
    grid->addWidget(in, 3, 1);
    grid->addWidget(out, 3, 2);
    layout->addLayout(grid);
    gateResult_ = new QLabel(page);
    gateResult_->setVisible(false);
    layout->addWidget(gateResult_);
    gates_ = makeTable({tr("Gate"), tr("Zone"), tr("Barrier"), tr("Failed scans"), tr("Last result")}, page);
    layout->addWidget(gates_, 1);
    log_ = makeTable({tr("Time"), tr("Event"), tr("Method"), tr("Details")}, page);
    layout->addWidget(log_, 2);

    connect(in, &QPushButton::clicked, this, [this] { scan(true); });
    connect(out, &QPushButton::clicked, this, [this] { scan(false); });
    connect(rfid_, &QRadioButton::toggled, this, [this] {
        credential_->setEditText({});
        refresh();
    });
    return page;
}

void SimulatorWindow::scan(bool entry) {
    const std::string gateId = ss(gate_->currentData().toString());
    const std::string credential = ss(credential_->currentText());
    const std::string method = rfid_->isChecked() ? "RFID" : "QR";
    const OpResult result = entry ? app_.simulation().scanEntry(gateId, credential, method)
                                  : app_.simulation().scanExit(gateId, credential, method);
    gateResult_->setVisible(true);
    setBanner(gateResult_, result.ok, qs(result.message));
}

// =================================================================== sensors ==
QWidget* SimulatorWindow::buildSensorTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    auto* row = new QHBoxLayout();
    sensorZone_ = new QComboBox(page);
    row->addWidget(new QLabel(tr("Zone:"), page));
    row->addWidget(sensorZone_, 1);
    layout->addLayout(row);
    layout->addWidget(hint(tr("Toggle a car arriving / leaving a space, or take a sensor offline. An offline sensor sends "
                              "no readings, so the zone shows its last known counts with a \"Status delayed\" warning "
                              "(FR-22)."),
                           page));
    sensors_ = makeTable({tr("Space"), tr("Space status"), tr("Sensor"), tr("Feed"), tr("Car detected"), tr("Last reading")}, page);
    sensors_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    layout->addWidget(sensors_, 1);
    auto* buttons = new QHBoxLayout();
    auto* arrive = new QPushButton(tr("Car arrives"), page);
    auto* leave = new QPushButton(tr("Car leaves"), page);
    auto* offline = new QPushButton(tr("Sensor offline"), page);
    offline->setProperty("danger", true);
    auto* online = new QPushButton(tr("Sensor online"), page);
    online->setProperty("secondary", true);
    for (auto* b : {arrive, leave, offline, online}) buttons->addWidget(b);
    buttons->addStretch();
    layout->addLayout(buttons);

    auto forSelected = [this](const std::function<void(const std::string&)>& action) {
        for (const auto& sensorId : selectedKeys(sensors_, 2)) action(ss(sensorId));
    };
    connect(arrive, &QPushButton::clicked, this,
            [this, forSelected] { forSelected([this](const std::string& id) { app_.simulation().setVehiclePresent(id, true); }); });
    connect(leave, &QPushButton::clicked, this,
            [this, forSelected] { forSelected([this](const std::string& id) { app_.simulation().setVehiclePresent(id, false); }); });
    connect(offline, &QPushButton::clicked, this,
            [this, forSelected] { forSelected([this](const std::string& id) { app_.simulation().setSensorOnline(id, false); }); });
    connect(online, &QPushButton::clicked, this,
            [this, forSelected] { forSelected([this](const std::string& id) { app_.simulation().setSensorOnline(id, true); }); });
    connect(sensorZone_, &QComboBox::currentIndexChanged, this, &SimulatorWindow::refreshSensors);
    return page;
}

void SimulatorWindow::refreshSensors() {
    const QStringList selected = selectedKeys(sensors_, 2);
    const auto sensors = app_.simulation().sensorsOfZone(ss(sensorZone_->currentData().toString()));
    sensors_->setRowCount(static_cast<int>(sensors.size()));
    for (int row = 0; row < static_cast<int>(sensors.size()); ++row) {
        const auto& sensor = sensors[static_cast<std::size_t>(row)];
        const auto space = sensor->getSpace();
        fillRow(sensors_, row,
                {space ? qs(space->getSpaceNumber()) : "-", space ? qs(space->getStatus()) : "-", qs(sensor->getSensorId()),
                 qs(sensor->getSensorStatus()), sensor->isVehiclePresent() ? tr("yes") : tr("no"),
                 formatTime(sensor->getLastReadingTime())});
    }
    colorizeColumn(sensors_, 1);
    colorizeColumn(sensors_, 3);
    for (int row = 0; row < sensors_->rowCount(); ++row)
        if (selected.contains(sensors_->item(row, 2)->text()))
            sensors_->selectionModel()->select(sensors_->model()->index(row, 0),
                                               QItemSelectionModel::Select | QItemSelectionModel::Rows);
}

// ===================================================================== clock ==
QWidget* SimulatorWindow::buildClockTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    clockLabel_ = new QLabel(page);
    clockLabel_->setObjectName("card");
    layout->addWidget(clockLabel_);
    layout->addWidget(hint(tr("Move time forward to demonstrate the reservation grace period (FR-30), fines becoming "
                              "overdue and suspending permits (UC-07), account lock expiry (FR-04) and permit / pass "
                              "expiry."),
                           page));
    auto* buttons = new QHBoxLayout();
    const QList<QPair<QString, int>> steps{{tr("+15 minutes"), 15}, {tr("+1 hour"), 60}, {tr("+1 day"), 24 * 60},
                                           {tr("+15 days"), 15 * 24 * 60}};
    for (const auto& [label, minutes] : steps) {
        auto* b = new QPushButton(label, page);
        connect(b, &QPushButton::clicked, this, [this, minutes = minutes] { advance(minutes); });
        buttons->addWidget(b);
    }
    auto* reset = new QPushButton(tr("Back to real time"), page);
    reset->setProperty("secondary", true);
    connect(reset, &QPushButton::clicked, this, [this] { logChanges(app_.simulation().resetClock(), tr("Reset to real time")); });
    buttons->addWidget(reset);
    buttons->addStretch();
    layout->addLayout(buttons);
    clockLog_ = new QPlainTextEdit(page);
    clockLog_->setReadOnly(true);
    layout->addWidget(clockLog_, 1);
    return page;
}

void SimulatorWindow::advance(int minutes) { logChanges(app_.simulation().advanceClock(minutes), tr("Advanced %1 min").arg(minutes)); }

void SimulatorWindow::logChanges(const std::vector<std::string>& changes, const QString& action) {
    clockLog_->appendPlainText(tr("[%1] %2").arg(formatTime(Clock::now()), action));
    if (changes.empty()) clockLog_->appendPlainText(tr("    no time-based changes"));
    for (const auto& change : changes) clockLog_->appendPlainText("    - " + qs(change));
}

// ==================================================================== outbox ==
QWidget* SimulatorWindow::buildOutboxTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(hint(tr("Messages the system sent through the simulated SMS and e-mail gateways - including account "
                              "verification and password-reset codes."),
                           page));
    outbox_ = makeTable({tr("Sent"), tr("Channel"), tr("Recipient"), tr("Contact"), tr("Message")}, page);
    wrapText(outbox_);
    layout->addWidget(outbox_, 1);
    return page;
}
