#pragma once
// ---------------------------------------------------------------------------
// ManagerView  (EXTRA - View) for University Management:
// UR-MG-01 view parking reports, UR-MG-02 identify peak demand periods.
// ---------------------------------------------------------------------------
#include <QWidget>

class ApplicationController;
class QDateEdit;
class QLabel;
class QPlainTextEdit;
class QTabWidget;
class QTableWidget;

class ManagerView : public QWidget {
    Q_OBJECT
public:
    ManagerView(ApplicationController& app, QWidget* parent = nullptr);

    void refresh();

private:
    void viewReports();

    ApplicationController& app_;
    QDateEdit* from_ = nullptr;
    QDateEdit* to_ = nullptr;
    QLabel* peak_ = nullptr;
    QTabWidget* reportTabs_ = nullptr;
    QPlainTextEdit* usage_ = nullptr;
    QPlainTextEdit* violations_ = nullptr;
    QPlainTextEdit* peakReport_ = nullptr;
    QTableWidget* history_ = nullptr;
    QPlainTextEdit* historyText_ = nullptr;
};
