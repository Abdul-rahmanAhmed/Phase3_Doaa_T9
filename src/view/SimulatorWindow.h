#pragma once
// ---------------------------------------------------------------------------
// SimulatorWindow  (EXTRA - View for the agreed in-app simulation)
// Stands in for the out-of-scope hardware and services:
//   - RFID / QR scanner at each electronic gate (SD-01)
//   - parking sensors (occupancy, offline feed - FR-21/22)
//   - simulated clock (grace periods, overdue fines, lock-outs)
//   - SMS / e-mail outbox (verification codes, violation SMS, visitor passes)
// ---------------------------------------------------------------------------
#include <QWidget>

#include <string>
#include <vector>

class ApplicationController;
class QComboBox;
class QLabel;
class QPlainTextEdit;
class QRadioButton;
class QTableWidget;

class SimulatorWindow : public QWidget {
    Q_OBJECT
public:
    SimulatorWindow(ApplicationController& app, QWidget* parent = nullptr);

    void refresh();

private:
    QWidget* buildGateTab();
    QWidget* buildSensorTab();
    QWidget* buildClockTab();
    QWidget* buildOutboxTab();

    void scan(bool entry);
    void refreshSensors();
    void advance(int minutes);
    void logChanges(const std::vector<std::string>& changes, const QString& action);

    ApplicationController& app_;
    // gate
    QComboBox* gate_ = nullptr;
    QRadioButton* rfid_ = nullptr;
    QRadioButton* qr_ = nullptr;
    QComboBox* credential_ = nullptr;
    QLabel* gateResult_ = nullptr;
    QTableWidget* gates_ = nullptr;
    QTableWidget* log_ = nullptr;
    // sensors
    QComboBox* sensorZone_ = nullptr;
    QTableWidget* sensors_ = nullptr;
    // clock
    QLabel* clockLabel_ = nullptr;
    QPlainTextEdit* clockLog_ = nullptr;
    // outbox
    QTableWidget* outbox_ = nullptr;
};
