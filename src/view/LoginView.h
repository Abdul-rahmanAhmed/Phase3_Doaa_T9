#pragma once
// ---------------------------------------------------------------------------
// LoginView  (EXTRA - View)
// UC-01 Register Account & Authenticate (register, verify code, log in,
// reset password), the separate University Management sign-in and the
// visitor's online pass request / "show my pass" (FR-31, FR-35).
// ---------------------------------------------------------------------------
#include <QWidget>

class ApplicationController;
class QComboBox;
class QDateTimeEdit;
class QLineEdit;
class QTabWidget;

class LoginView : public QWidget {
    Q_OBJECT
public:
    LoginView(ApplicationController& app, QWidget* parent = nullptr);

    void clearSensitiveFields();

signals:
    void authenticated();

private:
    QWidget* buildBrandPanel();
    QWidget* buildLoginTab();
    QWidget* buildRegisterTab();
    QWidget* buildManagerTab();
    QWidget* buildVisitorTab();

    void login();
    void registerAccount();
    void managerLogin();
    void openVerifyDialog(const QString& email);
    void openResetDialog();
    void submitVisitorRequest();
    void showVisitorPass();

    ApplicationController& app_;
    QTabWidget* tabs_ = nullptr;
    // log in
    QLineEdit* loginEmail_ = nullptr;
    QLineEdit* loginPassword_ = nullptr;
    // register
    QComboBox* regRole_ = nullptr;
    QLineEdit* regUniversityId_ = nullptr;
    QLineEdit* regEmail_ = nullptr;
    QLineEdit* regPhone_ = nullptr;
    QLineEdit* regPassword_ = nullptr;
    QLineEdit* regConfirm_ = nullptr;
    // management
    QLineEdit* managerId_ = nullptr;
    QLineEdit* managerPassword_ = nullptr;
    // visitor
    QLineEdit* visId_ = nullptr;
    QLineEdit* visName_ = nullptr;
    QLineEdit* visPhone_ = nullptr;
    QLineEdit* visPlate_ = nullptr;
    QLineEdit* visHost_ = nullptr;
    QLineEdit* visPurpose_ = nullptr;
    QDateTimeEdit* visFrom_ = nullptr;
    QDateTimeEdit* visTo_ = nullptr;
    QLineEdit* lookupId_ = nullptr;
    QLineEdit* lookupPhone_ = nullptr;
};
