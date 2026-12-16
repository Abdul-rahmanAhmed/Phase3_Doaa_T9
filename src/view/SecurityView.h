#pragma once
// ---------------------------------------------------------------------------
// SecurityView  (EXTRA - View) for Campus Security:
// verify permits by RFID / QR (FR-16..FR-18), log violations with evidence
// (UC-06, FR-36..FR-38), register visitors at the gate (FR-31, UR-SE-07)
// and receive security alerts (FR-43, FR-44).
// ---------------------------------------------------------------------------
#include <QWidget>

class ApplicationController;
class QComboBox;
class QDateTimeEdit;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QRadioButton;
class QTabWidget;
class QTableWidget;

class SecurityView : public QWidget {
    Q_OBJECT
public:
    SecurityView(ApplicationController& app, QWidget* parent = nullptr);

    void refresh();
    void showFirstTab();

private:
    QWidget* buildVerifyTab();
    QWidget* buildViolationTab();
    QWidget* buildVisitorTab();
    QWidget* buildAlertsTab();

    void verify();
    void lookupPlate();
    void chooseEvidence();
    void submitViolation();
    void registerVisitor();

    ApplicationController& app_;
    QTabWidget* tabs_ = nullptr;
    // verify
    QRadioButton* rfid_ = nullptr;
    QRadioButton* qr_ = nullptr;
    QComboBox* credential_ = nullptr;
    QLabel* verifyBanner_ = nullptr;
    QPlainTextEdit* verifyDetails_ = nullptr;
    // violation
    QLineEdit* plate_ = nullptr;
    QLabel* lookupResult_ = nullptr;
    QComboBox* violationType_ = nullptr;
    QComboBox* location_ = nullptr;
    QPlainTextEdit* description_ = nullptr;
    QLabel* evidencePreview_ = nullptr;
    QString evidencePath_;
    QTableWidget* violations_ = nullptr;
    // visitor
    QLineEdit* visId_ = nullptr;
    QLineEdit* visName_ = nullptr;
    QLineEdit* visPhone_ = nullptr;
    QLineEdit* visPlate_ = nullptr;
    QLineEdit* visHost_ = nullptr;
    QLineEdit* visPurpose_ = nullptr;
    QDateTimeEdit* visFrom_ = nullptr;
    QDateTimeEdit* visTo_ = nullptr;
    // alerts
    QTableWidget* alerts_ = nullptr;
};
