#pragma once
// ---------------------------------------------------------------------------
// MobileConnectionDialog  (EXTRA - View)
// Turns the Wi-Fi server for the mobile app on or off and shows what to
// type on the phone: the PC's address and the 6-digit pairing code.
// ---------------------------------------------------------------------------
#include <QDialog>

class ApiRouter;
class MobileServer;
class QLabel;
class QListWidget;
class QPushButton;

class MobileConnectionDialog : public QDialog {
    Q_OBJECT
public:
    MobileConnectionDialog(MobileServer& server, ApiRouter& router, QWidget* parent = nullptr);

private:
    void toggle();
    void newCode();
    void refresh();

    MobileServer& server_;
    ApiRouter& router_;
    QLabel* status_;
    QLabel* address_;
    QLabel* code_;
    QLabel* devices_;
    QPushButton* toggleButton_;
    QListWidget* activity_;
};
