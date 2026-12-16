#include "ManagerView.h"

#include "ApplicationController.h"
#include "Report.h"
#include "ViewUtils.h"

#include <QDateEdit>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

using namespace ViewUtils;

namespace {
QPlainTextEdit* reportView(QWidget* parent) {
    auto* view = new QPlainTextEdit(parent);
    view->setReadOnly(true);
    view->setStyleSheet("QPlainTextEdit{font-family:monospace;}");
    return view;
}
} // namespace

ManagerView::ManagerView(ApplicationController& app, QWidget* parent) : QWidget(parent), app_(app) {
    auto* layout = new QVBoxLayout(this);
    auto* title = new QLabel(tr("Parking operations overview"), this);
    title->setObjectName("pageTitle");
    layout->addWidget(title);

    auto* row = new QHBoxLayout();
    from_ = new QDateEdit(simulatedNow().date().addDays(-7), this);
    to_ = new QDateEdit(simulatedNow().date(), this);
    for (auto* edit : {from_, to_}) {
        edit->setCalendarPopup(true);
        edit->setDisplayFormat("yyyy-MM-dd");
    }
    auto* view = new QPushButton(tr("View reports for this period"), this);
    row->addWidget(new QLabel(tr("From:"), this));
    row->addWidget(from_);
    row->addWidget(new QLabel(tr("To:"), this));
    row->addWidget(to_);
    row->addWidget(view);
    row->addStretch();
    layout->addLayout(row);

    peak_ = new QLabel(tr("Choose a period and press \"View reports\" to identify peak demand."), this);
    peak_->setObjectName("card");
    peak_->setWordWrap(true);
    layout->addWidget(peak_);

    auto* tabs = new QTabWidget(this);
    reportTabs_ = new QTabWidget(tabs);
    usage_ = reportView(reportTabs_);
    violations_ = reportView(reportTabs_);
    peakReport_ = reportView(reportTabs_);
    reportTabs_->addTab(usage_, tr("Usage"));
    reportTabs_->addTab(violations_, tr("Violations"));
    reportTabs_->addTab(peakReport_, tr("Peak demand"));
    tabs->addTab(reportTabs_, tr("Reports for the period"));

    auto* historyPage = new QSplitter(tabs);
    history_ = makeTable({tr("Report"), tr("Type"), tr("Generated")}, historyPage);
    historyText_ = reportView(historyPage);
    historyPage->addWidget(history_);
    historyPage->addWidget(historyText_);
    historyPage->setStretchFactor(1, 3);
    tabs->addTab(historyPage, tr("All saved reports"));
    layout->addWidget(tabs, 1);

    connect(view, &QPushButton::clicked, this, &ManagerView::viewReports);
    connect(history_, &QTableWidget::itemSelectionChanged, this, [this] {
        const QString id = selectedText(history_);
        for (const auto& report : app_.reports().history())
            if (qs(report->getReportId()) == id) historyText_->setPlainText(qs(report->getContent()));
    });
}

void ManagerView::viewReports() {
    const auto start = fromQDateTime(QDateTime(from_->date(), QTime(0, 0)));
    const auto end = fromQDateTime(QDateTime(to_->date(), QTime(23, 59, 59)));
    std::vector<std::shared_ptr<Report>> reports;
    const OpResult result = app_.reports().managerReports(start, end, reports);
    if (!result.ok) {
        QMessageBox::warning(this, tr("Reports"), qs(result.message));
        return;
    }
    for (const auto& report : reports) {
        if (report->getReportType() == Report::kUsage) usage_->setPlainText(qs(report->getContent()));
        if (report->getReportType() == Report::kViolations) violations_->setPlainText(qs(report->getContent()));
        if (report->getReportType() == Report::kPeakDemand) peakReport_->setPlainText(qs(report->getContent()));
    }
    std::string summary;
    app_.reports().peakDemand(start, end, summary);
    peak_->setText(tr("<b>%1</b>").arg(qs(summary).toHtmlEscaped()));
}

void ManagerView::refresh() {
    const QString selected = selectedText(history_);
    history_->blockSignals(true);
    const auto history = app_.reports().history();
    history_->setRowCount(static_cast<int>(history.size()));
    for (int i = 0; i < static_cast<int>(history.size()); ++i) {
        const auto& r = history[history.size() - 1 - static_cast<std::size_t>(i)];
        fillRow(history_, i, {qs(r->getReportId()), qs(r->getReportType()), formatTime(r->getGeneratedAt())});
    }
    reselect(history_, selected);
    history_->blockSignals(false);
}
