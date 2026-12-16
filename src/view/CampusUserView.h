#pragma once
// ---------------------------------------------------------------------------
// CampusUserView  (EXTRA - View) for Students, Faculty and Staff:
// permit + QR, vehicles (UC-02/03), availability (UC-04), map & navigation,
// reservations (UC-05), fines (UC-07) and notifications.
// ---------------------------------------------------------------------------
#include <QWidget>

class ApplicationController;
class ParkingMapWidget;
class QrCodeWidget;
class QComboBox;
class QDateTimeEdit;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTabWidget;
class QTableWidget;

class CampusUserView : public QWidget {
    Q_OBJECT
public:
    CampusUserView(ApplicationController& app, QWidget* parent = nullptr);

    void refresh();
    void showFirstTab();

private:
    QWidget* buildPermitTab();
    QWidget* buildVehiclesTab();
    QWidget* buildAvailabilityTab();
    QWidget* buildMapTab();
    QWidget* buildReservationsTab();
    QWidget* buildFinesTab();
    QWidget* buildNotificationsTab();

    void refreshPermit();
    void refreshVehicles();
    void refreshAvailability();
    void refreshMap();
    void refreshReservations();
    void refreshFines();
    void refreshNotifications();

    void registerVehicle();
    void editVehicle();
    void openPermitPass();
    void navigate();
    void findSpaces();
    void reserve();
    void cancelReservation();
    void showFineDetails();
    void payFines();
    void markAllRead();

    ApplicationController& app_;
    QTabWidget* tabs_ = nullptr;
    // permit
    QrCodeWidget* permitQr_ = nullptr;
    QLabel* permitDetails_ = nullptr;
    QPushButton* openPassButton_ = nullptr;
    // vehicles
    QTableWidget* vehicles_ = nullptr;
    QTableWidget* requests_ = nullptr;
    QLabel* vehicleLimit_ = nullptr;
    // availability
    QTableWidget* zones_ = nullptr;
    QLabel* availabilityNotice_ = nullptr;
    QLabel* facultyZones_ = nullptr;
    // map
    ParkingMapWidget* map_ = nullptr;
    QLabel* mapSelection_ = nullptr;
    QComboBox* landmark_ = nullptr;
    QPlainTextEdit* route_ = nullptr;
    // reservations
    QComboBox* reserveZone_ = nullptr;
    QDateTimeEdit* reserveStart_ = nullptr;
    QDateTimeEdit* reserveEnd_ = nullptr;
    QComboBox* reserveSpace_ = nullptr;
    QTableWidget* reservations_ = nullptr;
    // fines
    QTableWidget* fines_ = nullptr;
    QLabel* evidence_ = nullptr;
    QLabel* fineDescription_ = nullptr;
    QLabel* finesNotice_ = nullptr;
    QPushButton* payButton_ = nullptr;
    // notifications
    QTableWidget* notifications_ = nullptr;
};
