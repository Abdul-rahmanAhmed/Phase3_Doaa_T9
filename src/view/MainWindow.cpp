#include "MainWindow.h"

#include "AdminView.h"
#include "ApplicationController.h"
#include "CampusUserView.h"
#include "LoginView.h"
#include "ManagerView.h"
#include "MobileConnectionDialog.h"
#include "MobileServer.h"
#include "SampleAssets.h"
#include "SecurityView.h"
#include "SimulatorWindow.h"
#include "ViewUtils.h"

#include <QAction>
#include <QApplication>
#include <QDesktopServices>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QScreen>
#include <QSettings>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

using namespace ViewUtils;

namespace {
constexpr int kRuleTickSeconds = 15;   // how often the time-based rules run
}

MainWindow::MainWindow(ApplicationController& app, const QString& dataDirectory, QWidget* parent)
    : QMainWindow(parent), app_(app), dataDirectory_(dataDirectory) {
    setWindowTitle(tr("Erkenly - Smart Campus Parking & Permit Management System"));

    auto* central = new QWidget(this);
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(buildHeader());

    pages_ = new QStackedWidget(central);
    login_ = new LoginView(app_, pages_);
    campus_ = new CampusUserView(app_, pages_);
    admin_ = new AdminView(app_, pages_);
    security_ = new SecurityView(app_, pages_);
    manager_ = new ManagerView(app_, pages_);
    for (QWidget* page : std::initializer_list<QWidget*>{login_, campus_, admin_, security_, manager_}) pages_->addWidget(page);
    layout->addWidget(pages_, 1);
    setCentralWidget(central);

    simulator_ = new SimulatorWindow(app_, this);
    mobileServer_ = new MobileServer(app_.api(), this);
    buildMenus();
    statusBar()->showMessage(tr("Data folder: %1").arg(dataDirectory_));
    mobileStatus_ = new QLabel(this);
    statusBar()->addPermanentWidget(mobileStatus_);
    connect(mobileServer_, &MobileServer::runningChanged, this, &MainWindow::updateMobileStatus);
    connect(mobileServer_, &MobileServer::requestHandled, this, &MainWindow::updateMobileStatus);
    if (QSettings().value("mobile/enabled", false).toBool()) mobileServer_->start();   // was on last time
    updateMobileStatus();

    connect(login_, &LoginView::authenticated, this, &MainWindow::showPageForRole);
    app_.setChangeListener([this] { scheduleRefresh(); });

    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &MainWindow::tickClock);
    timer->start(1000);

    showPageForRole();
    fitToScreen();
}

void MainWindow::fitToScreen() {
    // 1280 x 820 preferred, but never larger than the usable screen area
    // (laptops with 125-150 % display scaling have only ~700-820 points of height).
    const QRect available = screen()->availableGeometry();
    const int frame = 40;   // room for the Windows title bar
    const QSize size(std::min(1280, available.width() - 24), std::min(820, available.height() - frame));
    resize(size);
    move(available.x() + (available.width() - size.width()) / 2,
         available.y() + std::max(0, (available.height() - size.height() - frame) / 2));
}

void MainWindow::buildMenus() {
    auto* file = menuBar()->addMenu(tr("&File"));
    file->addAction(tr("Open data folder"), this, &MainWindow::openDataFolder);
    file->addAction(tr("Reset demo data..."), this, &MainWindow::resetDemoData);
    file->addSeparator();
    file->addAction(tr("Quit"), qApp, &QApplication::quit);
    auto* tools = menuBar()->addMenu(tr("&Tools"));
    tools->addAction(tr("Hardware && external systems simulator"), this, &MainWindow::openSimulator);
    tools->addAction(tr("Mobile app connection (Wi-Fi)..."), this, &MainWindow::openMobileConnection);
    auto* help = menuBar()->addMenu(tr("&Help"));
    help->addAction(tr("About Erkenly"), this, [this] {
        QMessageBox::about(this, tr("About Erkenly"),
                           tr("<b>Erkenly</b> - Smart Campus Parking &amp; Permit Management System<br>"
                              "Software Engineering course project, Phase 3 prototype (C++17, Qt 6, MVC).<br><br>"
                              "Data is stored as JSON files in:<br>%1")
                               .arg(dataDirectory_.toHtmlEscaped()));
    });
}

QWidget* MainWindow::buildHeader() {
    auto* header = new QFrame(this);
    header->setObjectName("header");
    auto* layout = new QHBoxLayout(header);
    layout->setContentsMargins(18, 10, 18, 10);
    auto* title = new QLabel(tr("Erkenly"), header);
    title->setStyleSheet("font-size:17pt;font-weight:800;");
    auto* subtitle = new QLabel(tr("Smart Campus Parking"), header);
    subtitle->setStyleSheet("font-size:11pt;");
    userLabel_ = new QLabel(header);
    userLabel_->setStyleSheet("font-weight:600;");
    clockLabel_ = new QLabel(header);
    auto* simulatorButton = new QPushButton(tr("Simulator"), header);
    simulatorButton->setStyleSheet("QPushButton{background:#1d6fa5;} QPushButton:hover{background:#2a86c4;}");
    auto* mobileButton = new QPushButton(tr("Mobile"), header);
    mobileButton->setToolTip(tr("Let the Erkenly mobile app connect over Wi-Fi"));
    mobileButton->setStyleSheet("QPushButton{background:#1d6fa5;} QPushButton:hover{background:#2a86c4;}");
    logoutButton_ = new QPushButton(tr("Log out"), header);
    logoutButton_->setStyleSheet("QPushButton{background:#b42318;} QPushButton:hover{background:#d03b2f;}");
    layout->addWidget(title);
    layout->addWidget(subtitle);
    layout->addStretch();
    layout->addWidget(userLabel_);
    layout->addSpacing(16);
    layout->addWidget(clockLabel_);
    layout->addSpacing(16);
    layout->addWidget(mobileButton);
    layout->addWidget(simulatorButton);
    layout->addWidget(logoutButton_);
    connect(simulatorButton, &QPushButton::clicked, this, &MainWindow::openSimulator);
    connect(mobileButton, &QPushButton::clicked, this, &MainWindow::openMobileConnection);
    connect(logoutButton_, &QPushButton::clicked, this, &MainWindow::logout);
    return header;
}

void MainWindow::showPageForRole() {
    using Role = AuthController::Role;
    switch (app_.auth().currentRole()) {
    case Role::CampusUser:
        campus_->showFirstTab();
        pages_->setCurrentWidget(campus_);
        break;
    case Role::Administrator:
        admin_->showFirstTab();
        pages_->setCurrentWidget(admin_);
        break;
    case Role::Security:
        security_->showFirstTab();
        pages_->setCurrentWidget(security_);
        break;
    case Role::Manager:
        pages_->setCurrentWidget(manager_);
        break;
    case Role::None:
        pages_->setCurrentWidget(login_);
        break;
    }
    refreshAll();
}

void MainWindow::scheduleRefresh() {
    // Coalesce several model changes into one refresh after the current event.
    if (refreshPending_) return;
    refreshPending_ = true;
    QTimer::singleShot(0, this, &MainWindow::refreshAll);
}

void MainWindow::refreshAll() {
    refreshPending_ = false;
    const QString name = qs(app_.auth().currentDisplayName());
    userLabel_->setText(name.isEmpty() ? tr("Not signed in") : name);
    logoutButton_->setVisible(app_.auth().currentRole() != AuthController::Role::None);
    clockLabel_->setText(formatTime(Clock::now()) + (Clock::offset().count() != 0 ? tr("  (simulated)") : QString()));

    QWidget* current = pages_->currentWidget();
    if (current == campus_) campus_->refresh();
    else if (current == admin_) admin_->refresh();
    else if (current == security_) security_->refresh();
    else if (current == manager_) manager_->refresh();
    if (simulator_->isVisible()) simulator_->refresh();
}

void MainWindow::logout() {
    app_.vehicles().cancelDraft();
    app_.auth().logout();   // FR-05
    login_->clearSensitiveFields();
    showPageForRole();
    statusBar()->showMessage(tr("Logged out."), 4000);
}

void MainWindow::openSimulator() {
    simulator_->refresh();
    simulator_->show();
    simulator_->raise();
    simulator_->activateWindow();
}

void MainWindow::openMobileConnection() {
    MobileConnectionDialog dialog(*mobileServer_, app_.api(), this);
    dialog.exec();
    updateMobileStatus();
}

void MainWindow::updateMobileStatus() {
    if (!mobileServer_->isRunning()) {
        mobileStatus_->setText(tr("Mobile app: off"));
        return;
    }
    const QStringList addresses = mobileServer_->addresses();
    mobileStatus_->setText(tr("Mobile app: on  %1  code %2  (%3 paired)")
                               .arg(addresses.isEmpty() ? QString() : addresses.first(),
                                    qs(app_.api().pairingCode()))
                               .arg(app_.api().pairedDevices()));
}

void MainWindow::resetDemoData() {
    if (QMessageBox::question(this, tr("Reset demo data"),
                              tr("Replace ALL saved data with fresh demo data? This cannot be undone.")) != QMessageBox::Yes)
        return;
    app_.resetToDemoData(SampleAssets::create(dataDirectory_));   // also disconnects paired phones
    showPageForRole();
    updateMobileStatus();
    statusBar()->showMessage(tr("Demo data restored."), 4000);
}

void MainWindow::openDataFolder() { QDesktopServices::openUrl(QUrl::fromLocalFile(dataDirectory_)); }

void MainWindow::tickClock() {
    clockLabel_->setText(formatTime(Clock::now()) + (Clock::offset().count() != 0 ? tr("  (simulated)") : QString()));
    if (++secondsSinceTick_ < kRuleTickSeconds) return;
    secondsSinceTick_ = 0;
    const auto changes = app_.tick();   // FR-30 no-shows, overdue fines, expiry
    if (!changes.empty()) statusBar()->showMessage(qs(changes.back()), 6000);
}
