#pragma once
// ---------------------------------------------------------------------------
// RegisterVehicleDialog  (EXTRA - View)  UC-02 Register Vehicle:
// plate, make, model, colour and the license document, then <<include>>
// UC-03 Pay Registration / Permit Fee through the PaymentDialog.
// ---------------------------------------------------------------------------
#include <QDialog>

class ApplicationController;
class QLabel;
class QLineEdit;

class RegisterVehicleDialog : public QDialog {
    Q_OBJECT
public:
    RegisterVehicleDialog(ApplicationController& app, QWidget* parent = nullptr);

private:
    void browse();
    void continueToPayment();

    ApplicationController& app_;
    QLineEdit* plate_;
    QLineEdit* make_;
    QLineEdit* model_;
    QLineEdit* color_;
    QLabel* document_;
    QString documentPath_;
};
