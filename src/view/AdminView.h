#pragma once
// ---------------------------------------------------------------------------
// AdminView  (EXTRA - View) for "Parking Admin Staff":
// registration review (FR-13, SD-04), users / vehicles / permits (FR-45),
// zones & access rules (FR-46), visitor passes (UC-08), violations, alerts,
// gates (manual override) and reports.
// ---------------------------------------------------------------------------
#include <QWidget>

class ApplicationController;
class QCheckBox;
class QComboBox;
class QDateEdit;
class QDateTimeEdit;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QSpinBox;
class QTabWidget;
class QTableWidget;

class AdminView : public QWidget {
    Q_OBJECT
public:
    AdminView(ApplicationController& app, QWidget* parent = nullptr);

    void refresh();
    void showFirstTab();

private:
    QWidget* buildRequestsTab();
    QWidget* buildUsersTab();
    QWidget* buildVehiclesTab();
    QWidget* buildZonesTab();
    QWidget* buildVisitorsTab();
    QWidget* buildEnforcementTab();
    QWidget* buildGatesTab();
    QWidget* buildReportsTab();

    void refreshRequests();
    void refreshUsers();
    void refreshVehicles();
    void refreshZones();
    void refreshVisitors();
    void refreshEnforcement();
    void refreshGates();
    void refreshReports();

    void loadZoneIntoEditor();
    void showVisitorPass(const QString& permitId);

    ApplicationController& app_;
    QTabWidget* tabs_ = nullptr;
    QTableWidget* requests_ = nullptr;
    QTableWidget* users_ = nullptr;
    QComboBox* userStatus_ = nullptr;
    QTableWidget* vehicles_ = nullptr;
    QTableWidget* permits_ = nullptr;
    // zones
    QTableWidget* zones_ = nullptr;
    QLineEdit* zoneName_ = nullptr;
    QSpinBox* zoneCapacity_ = nullptr;
    QCheckBox* zoneReservations_ = nullptr;
    QWidget* zoneEditor_ = nullptr;
    QList<QCheckBox*> zoneCategories_;
    QLineEdit* newZoneId_ = nullptr;
    QLineEdit* newZoneName_ = nullptr;
    QSpinBox* newZoneCapacity_ = nullptr;
    QDoubleSpinBox* newZoneLat_ = nullptr;
    QDoubleSpinBox* newZoneLon_ = nullptr;
    QList<QCheckBox*> newZoneCategories_;
    QCheckBox* newZoneReservations_ = nullptr;
    // visitors
    QTableWidget* visitorRequests_ = nullptr;
    QTableWidget* visitorPasses_ = nullptr;
    QComboBox* visitorZone_ = nullptr;
    QComboBox* directZone_ = nullptr;
    QLineEdit* visId_ = nullptr;
    QLineEdit* visName_ = nullptr;
    QLineEdit* visPhone_ = nullptr;
    QLineEdit* visPlate_ = nullptr;
    QLineEdit* visHost_ = nullptr;
    QLineEdit* visPurpose_ = nullptr;
    QDateTimeEdit* visFrom_ = nullptr;
    QDateTimeEdit* visTo_ = nullptr;
    // enforcement
    QTableWidget* violations_ = nullptr;
    QTableWidget* alerts_ = nullptr;
    // gates
    QTableWidget* gates_ = nullptr;
    QTableWidget* accessLog_ = nullptr;
    // reports
    QComboBox* reportType_ = nullptr;
    QDateEdit* reportFrom_ = nullptr;
    QDateEdit* reportTo_ = nullptr;
    QPlainTextEdit* reportText_ = nullptr;
    QTableWidget* reportHistory_ = nullptr;
};
