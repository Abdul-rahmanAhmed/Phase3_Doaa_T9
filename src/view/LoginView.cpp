#include "LoginView.h"

#include "ApplicationController.h"
#include "ParkingZone.h"
#include "QrCodeWidget.h"
#include "ViewUtils.h"
#include "VisitorPermit.h"

#include <QComboBox>
#include <QDateTimeEdit>
#include <QDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>

using namespace ViewUtils;

namespace {
QLineEdit* passwordField(QWidget* parent) {
    auto* field = new QLineEdit(parent);
    field->setEchoMode(QLineEdit::Password);
    return field;
}

QPushButton* linkButton(const QString& text, QWidget* parent) {
    auto* button = new QPushButton(text, parent);
    button->setProperty("secondary", true);
    return button;
}
} // namespace

LoginView::LoginView(ApplicationController& app, QWidget* parent) : QWidget(parent), app_(app) {
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(24);
    layout->addWidget(buildBrandPanel(), 2);

    tabs_ = new QTabWidget(this);
    tabs_->addTab(scrollablePage(buildLoginTab()), tr("Log in"));
    tabs_->addTab(scrollablePage(buildRegisterTab()), tr("Create account"));
    tabs_->addTab(scrollablePage(buildManagerTab()), tr("University management"));
    tabs_->addTab(scrollablePage(buildVisitorTab()), tr("Visitors"));
    layout->addWidget(tabs_, 3);
}

QWidget* LoginView::buildBrandPanel() {
    auto* panel = new QFrame(this);
    panel->setObjectName("brandPanel");
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(26, 26, 26, 26);

    auto* title = new QLabel("Erkenly", panel);
    title->setStyleSheet("font-size:30pt;font-weight:800;");
    auto* subtitle = new QLabel(tr("Smart Campus Parking & Permit Management System"), panel);
    subtitle->setWordWrap(true);
    subtitle->setStyleSheet("font-size:13pt;font-weight:600;");
    auto* features = new QLabel(tr("- Vehicle registration and digital permits\n"
                                   "- Real-time availability, map and reservations\n"
                                   "- RFID / QR gate verification\n"
                                   "- Visitor passes, violations and fines"),
                                panel);
    features->setWordWrap(true);
    layout->addWidget(title);
    layout->addWidget(subtitle);
    layout->addSpacing(10);
    layout->addWidget(features);
    layout->addSpacing(14);

    auto* demoTitle = new QLabel(tr("Demo accounts (double-click to fill in):"), panel);
    demoTitle->setStyleSheet("font-weight:700;");
    layout->addWidget(demoTitle);

    auto* demo = new QListWidget(panel);
    demo->setStyleSheet("QListWidget{background:rgba(255,255,255,0.12);color:white;border:none;border-radius:6px;}"
                        "QListWidget::item{padding:4px;} QListWidget::item:selected{background:rgba(255,255,255,0.25);}");
    const QList<QStringList> accounts{
        {"Student", "ahmed.hassan@cu.edu.eg", "Student@123"}, {"Faculty", "sara.nabil@cu.edu.eg", "Faculty@123"},
        {"Staff", "hany.mostafa@cu.edu.eg", "Staff@123"},      {"Administrator", "admin@cu.edu.eg", "Admin@123"},
        {"Security", "security@cu.edu.eg", "Security@123"},    {"Management", "MGR-001", "Manager@123"}};
    for (const auto& account : accounts) {
        auto* item = new QListWidgetItem(QStringLiteral("%1:  %2  /  %3").arg(account[0], account[1], account[2]), demo);
        item->setData(Qt::UserRole, account);
    }
    connect(demo, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        const QStringList account = item->data(Qt::UserRole).toStringList();
        if (account[0] == "Management") {
            tabs_->setCurrentIndex(2);
            managerId_->setText(account[1]);
            managerPassword_->setText(account[2]);
        } else {
            tabs_->setCurrentIndex(0);
            loginEmail_->setText(account[1]);
            loginPassword_->setText(account[2]);
        }
    });
    layout->addWidget(demo, 1);

    auto* note = new QLabel(tr("Not yet registered (try \"Create account\"): 20230003 / omar.khaled@cu.edu.eg (Student), "
                               "F1002 / youssef.ali@cu.edu.eg (Faculty - TA), S5002 / nour.samir@cu.edu.eg (Staff)."),
                            panel);
    note->setWordWrap(true);
    note->setStyleSheet("font-size:9pt;");
    layout->addWidget(note);
    return panel;
}

QWidget* LoginView::buildLoginTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(30, 30, 30, 30);
    auto* heading = new QLabel(tr("Log in to your parking portal"), page);
    heading->setObjectName("pageTitle");
    layout->addWidget(heading);

    auto* form = new QFormLayout();
    loginEmail_ = new QLineEdit(page);
    loginEmail_->setPlaceholderText("name@cu.edu.eg");
    loginPassword_ = passwordField(page);
    form->addRow(tr("University e-mail:"), loginEmail_);
    form->addRow(tr("Password:"), loginPassword_);
    layout->addLayout(form);

    auto* loginButton = new QPushButton(tr("Log in"), page);
    layout->addWidget(loginButton);
    auto* links = new QHBoxLayout();
    auto* verify = linkButton(tr("Verify my account"), page);
    auto* forgot = linkButton(tr("Forgot password?"), page);
    links->addWidget(verify);
    links->addWidget(forgot);
    links->addStretch();
    layout->addLayout(links);
    auto* hint = new QLabel(tr("After 5 consecutive failed attempts the account is locked for 15 minutes (FR-04)."), page);
    hint->setObjectName("hint");
    hint->setWordWrap(true);
    layout->addWidget(hint);
    layout->addStretch();

    connect(loginButton, &QPushButton::clicked, this, &LoginView::login);
    connect(loginPassword_, &QLineEdit::returnPressed, this, &LoginView::login);
    connect(verify, &QPushButton::clicked, this, [this] { openVerifyDialog(loginEmail_->text()); });
    connect(forgot, &QPushButton::clicked, this, &LoginView::openResetDialog);
    return page;
}

QWidget* LoginView::buildRegisterTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(30, 30, 30, 30);
    auto* heading = new QLabel(tr("Create an account with your university information"), page);
    heading->setObjectName("pageTitle");
    heading->setWordWrap(true);
    layout->addWidget(heading);

    auto* form = new QFormLayout();
    regRole_ = new QComboBox(page);
    regRole_->addItem(tr("Student"), "Student");
    regRole_->addItem(tr("Faculty (Professor / Teaching Assistant)"), "Faculty");
    regRole_->addItem(tr("Staff"), "Staff");
    regUniversityId_ = new QLineEdit(page);
    regEmail_ = new QLineEdit(page);
    regEmail_->setPlaceholderText("name@cu.edu.eg");
    regPhone_ = new QLineEdit(page);
    regPhone_->setPlaceholderText(tr("optional - taken from the directory if empty"));
    regPassword_ = passwordField(page);
    regConfirm_ = passwordField(page);
    form->addRow(tr("Role:"), regRole_);
    form->addRow(tr("University ID:"), regUniversityId_);
    form->addRow(tr("University e-mail:"), regEmail_);
    form->addRow(tr("Mobile phone:"), regPhone_);
    form->addRow(tr("Password:"), regPassword_);
    form->addRow(tr("Confirm password:"), regConfirm_);
    layout->addLayout(form);

    auto* hint = new QLabel(tr("Your ID and e-mail are checked against the university directory and a verification code "
                               "is e-mailed to you (FR-02). Passwords need 8+ characters with a letter and a digit."),
                            page);
    hint->setObjectName("hint");
    hint->setWordWrap(true);
    layout->addWidget(hint);
    auto* registerButton = new QPushButton(tr("Create account"), page);
    layout->addWidget(registerButton);
    layout->addStretch();
    connect(registerButton, &QPushButton::clicked, this, &LoginView::registerAccount);
    return page;
}

QWidget* LoginView::buildManagerTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(30, 30, 30, 30);
    auto* heading = new QLabel(tr("University management sign-in"), page);
    heading->setObjectName("pageTitle");
    layout->addWidget(heading);
    auto* form = new QFormLayout();
    managerId_ = new QLineEdit(page);
    managerId_->setPlaceholderText("MGR-001");
    managerPassword_ = passwordField(page);
    form->addRow(tr("Manager ID:"), managerId_);
    form->addRow(tr("Password:"), managerPassword_);
    layout->addLayout(form);
    auto* button = new QPushButton(tr("Sign in"), page);
    layout->addWidget(button);
    auto* hint = new QLabel(tr("For university managers who monitor parking reports and peak demand (UR-MG-01/02)."), page);
    hint->setObjectName("hint");
    hint->setWordWrap(true);
    layout->addWidget(hint);
    layout->addStretch();
    connect(button, &QPushButton::clicked, this, &LoginView::managerLogin);
    connect(managerPassword_, &QLineEdit::returnPressed, this, &LoginView::managerLogin);
    return page;
}

QWidget* LoginView::buildVisitorTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 20, 20, 20);

    auto* request = new QGroupBox(tr("Request a temporary visitor parking pass (FR-31)"), page);
    auto* form = new QFormLayout(request);
    visId_ = new QLineEdit(request);
    visId_->setPlaceholderText(tr("national ID or passport number"));
    visName_ = new QLineEdit(request);
    visPhone_ = new QLineEdit(request);
    visPlate_ = new QLineEdit(request);
    visHost_ = new QLineEdit(request);
    visHost_->setPlaceholderText(tr("e.g. Faculty of Computers & AI"));
    visPurpose_ = new QLineEdit(request);
    visFrom_ = makeDateTimeEdit(nextHour(0), request);
    visTo_ = makeDateTimeEdit(nextHour(3), request);
    form->addRow(tr("ID number:"), visId_);
    form->addRow(tr("Full name:"), visName_);
    form->addRow(tr("Mobile phone:"), visPhone_);
    form->addRow(tr("Vehicle plate:"), visPlate_);
    form->addRow(tr("Host department:"), visHost_);
    form->addRow(tr("Purpose (optional):"), visPurpose_);
    form->addRow(tr("Visit from:"), visFrom_);
    form->addRow(tr("Visit until:"), visTo_);
    auto* submit = new QPushButton(tr("Submit request"), request);
    form->addRow(submit);
    layout->addWidget(request);

    auto* lookup = new QGroupBox(tr("Already issued? Show my QR pass (FR-35)"), page);
    auto* lookupForm = new QFormLayout(lookup);
    lookupId_ = new QLineEdit(lookup);
    lookupPhone_ = new QLineEdit(lookup);
    lookupForm->addRow(tr("ID number:"), lookupId_);
    lookupForm->addRow(tr("Mobile phone:"), lookupPhone_);
    auto* show = new QPushButton(tr("Show my pass"), lookup);
    lookupForm->addRow(show);
    layout->addWidget(lookup);
    layout->addStretch();

    connect(submit, &QPushButton::clicked, this, &LoginView::submitVisitorRequest);
    connect(show, &QPushButton::clicked, this, &LoginView::showVisitorPass);
    return page;
}

// -------------------------------------------------------------------- actions --
void LoginView::login() {
    const OpResult result = app_.auth().login(ss(loginEmail_->text()), loginPassword_->text().toStdString());
    if (!result.ok) {
        QMessageBox::warning(this, tr("Log in"), qs(result.message));
        return;
    }
    clearSensitiveFields();
    emit authenticated();
}

void LoginView::managerLogin() {
    const OpResult result = app_.auth().managerLogin(ss(managerId_->text()), managerPassword_->text().toStdString());
    if (!result.ok) {
        QMessageBox::warning(this, tr("Management sign-in"), qs(result.message));
        return;
    }
    clearSensitiveFields();
    emit authenticated();
}

void LoginView::registerAccount() {
    const OpResult result = app_.auth().registerAccount(
        ss(regUniversityId_->text()), ss(regEmail_->text()), ss(regPhone_->text()), regPassword_->text().toStdString(),
        regConfirm_->text().toStdString(), regRole_->currentData().toString().toStdString());
    if (!showResult(this, result, tr("Create account"))) return;
    const QString email = regEmail_->text().trimmed();
    regPassword_->clear();
    regConfirm_->clear();
    openVerifyDialog(email);
}

void LoginView::openVerifyDialog(const QString& email) {
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Verify your account"));
    auto* layout = new QFormLayout(&dialog);
    auto* emailEdit = new QLineEdit(email, &dialog);
    auto* codeEdit = new QLineEdit(&dialog);
    codeEdit->setPlaceholderText(tr("6-digit code from your e-mail (Simulator > Outbox)"));
    layout->addRow(tr("University e-mail:"), emailEdit);
    layout->addRow(tr("Verification code:"), codeEdit);
    auto* buttons = new QHBoxLayout();
    auto* resend = linkButton(tr("Resend code"), &dialog);
    auto* verify = new QPushButton(tr("Verify"), &dialog);
    buttons->addWidget(resend);
    buttons->addStretch();
    buttons->addWidget(verify);
    layout->addRow(buttons);
    connect(resend, &QPushButton::clicked, &dialog,
            [&] { showResult(&dialog, app_.auth().resendVerificationCode(ss(emailEdit->text())), tr("Resend code")); });
    connect(verify, &QPushButton::clicked, &dialog, [&] {
        if (showResult(&dialog, app_.auth().verifyAccount(ss(emailEdit->text()), ss(codeEdit->text())), tr("Verify"))) {
            loginEmail_->setText(emailEdit->text());
            tabs_->setCurrentIndex(0);
            dialog.accept();
        }
    });
    dialog.resize(460, 160);
    dialog.exec();
}

void LoginView::openResetDialog() {
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Reset password (FR-06)"));
    auto* layout = new QFormLayout(&dialog);
    auto* emailEdit = new QLineEdit(loginEmail_->text(), &dialog);
    auto* send = linkButton(tr("Send reset code"), &dialog);
    auto* codeEdit = new QLineEdit(&dialog);
    auto* password = passwordField(&dialog);
    auto* confirm = passwordField(&dialog);
    auto* reset = new QPushButton(tr("Set new password"), &dialog);
    layout->addRow(tr("University e-mail:"), emailEdit);
    layout->addRow(send);
    layout->addRow(tr("Reset code:"), codeEdit);
    layout->addRow(tr("New password:"), password);
    layout->addRow(tr("Confirm password:"), confirm);
    layout->addRow(reset);
    connect(send, &QPushButton::clicked, &dialog,
            [&] { showResult(&dialog, app_.auth().requestPasswordReset(ss(emailEdit->text())), tr("Reset password")); });
    connect(reset, &QPushButton::clicked, &dialog, [&] {
        const OpResult result = app_.auth().resetPassword(ss(emailEdit->text()), ss(codeEdit->text()),
                                                          password->text().toStdString(), confirm->text().toStdString());
        if (showResult(&dialog, result, tr("Reset password"))) {
            loginEmail_->setText(emailEdit->text());
            dialog.accept();
        }
    });
    dialog.resize(460, 240);
    dialog.exec();
}

void LoginView::submitVisitorRequest() {
    const VisitorDetails details{ss(visId_->text()),   ss(visName_->text()), ss(visPhone_->text()),
                                 ss(visPlate_->text()), ss(visHost_->text()), ss(visPurpose_->text())};
    const OpResult result =
        app_.visitors().submitOnlineRequest(details, fromQDateTime(visFrom_->dateTime()), fromQDateTime(visTo_->dateTime()));
    if (showResult(this, result, tr("Visitor request"))) {
        lookupId_->setText(visId_->text());
        lookupPhone_->setText(visPhone_->text());
    }
}

void LoginView::showVisitorPass() {
    const auto passes = app_.visitors().lookupPasses(ss(lookupId_->text()), ss(lookupPhone_->text()));
    if (passes.empty()) {
        QMessageBox::information(this, tr("Visitor pass"), tr("No visitor requests match this ID number and phone."));
        return;
    }
    // Prefer the most recent issued pass.
    for (auto it = passes.rbegin(); it != passes.rend(); ++it) {
        const auto& pass = *it;
        if (pass->getStatus() != Permit::kActive) continue;
        const auto zone = pass->getZone();
        const QString details = tr("Pass %1\nZone: %2\nValid: %3  ->  %4\nPlate: %5")
                                    .arg(qs(pass->getPermitId()), zone ? qs(zone->getName()) : QString("-"),
                                         formatTime(pass->getValidFrom()), formatTime(pass->getValidTo()),
                                         qs(pass->getVisitorPlate()));
        QrPassDialog(tr("Visitor parking pass"), qs(pass->getQrCode()), details, this).exec();
        return;
    }
    QStringList lines;
    for (const auto& pass : passes)
        lines << tr("%1: %2 (%3 -> %4)").arg(qs(pass->getPermitId()), qs(pass->getStatus()), formatTime(pass->getValidFrom()),
                                            formatTime(pass->getValidTo()));
    QMessageBox::information(this, tr("Visitor pass"), tr("No active pass yet:\n") + lines.join('\n'));
}

void LoginView::clearSensitiveFields() {
    loginPassword_->clear();
    managerPassword_->clear();
    regPassword_->clear();
    regConfirm_->clear();
}
