#pragma once
// ---------------------------------------------------------------------------
// MainWindow  (EXTRA - View shell)
// Hosts one page per role (login, campus user, administrator, security,
// management), the header with the simulated clock, and the simulator
// window. It listens to the controllers' change notification and refreshes
// the visible views, and drives the periodic time-based rules.
// ---------------------------------------------------------------------------
#include <QMainWindow>

class AdminView;
class ApplicationController;
class CampusUserView;
class LoginView;
class ManagerView;
class MobileServer;
class QLabel;
class QPushButton;
class QStackedWidget;
class SecurityView;
class SimulatorWindow;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(ApplicationController& app, const QString& dataDirectory, QWidget* parent = nullptr);

    // Exposed for the demo/screenshot tooling.
    SimulatorWindow* simulator() const { return simulator_; }

public slots:
    void refreshAll();
    void showPageForRole();

private:
    void buildMenus();
    void fitToScreen();
    QWidget* buildHeader();
    void scheduleRefresh();
    void logout();
    void openSimulator();
    void openMobileConnection();
    void updateMobileStatus();
    void resetDemoData();
    void openDataFolder();
    void tickClock();

    ApplicationController& app_;
    QString dataDirectory_;
    QStackedWidget* pages_ = nullptr;
    LoginView* login_ = nullptr;
    CampusUserView* campus_ = nullptr;
    AdminView* admin_ = nullptr;
    SecurityView* security_ = nullptr;
    ManagerView* manager_ = nullptr;
    SimulatorWindow* simulator_ = nullptr;
    MobileServer* mobileServer_ = nullptr;   // Wi-Fi server for the mobile app
    QLabel* mobileStatus_ = nullptr;
    QLabel* userLabel_ = nullptr;
    QLabel* clockLabel_ = nullptr;
    QPushButton* logoutButton_ = nullptr;
    bool refreshPending_ = false;
    int secondsSinceTick_ = 0;
};
