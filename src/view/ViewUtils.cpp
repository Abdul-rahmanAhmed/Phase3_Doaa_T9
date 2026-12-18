#include "ViewUtils.h"

#include "ControllerContext.h"

#include <QAbstractItemView>
#include <QDateTimeEdit>
#include <QFont>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPixmap>
#include <QScrollArea>
#include <QSet>
#include <QTableWidget>

namespace ViewUtils {

QDateTime toQDateTime(Clock::TimePoint tp) { return QDateTime::fromSecsSinceEpoch(Clock::toEpochSeconds(tp)); }

Clock::TimePoint fromQDateTime(const QDateTime& dateTime) { return Clock::fromEpochSeconds(dateTime.toSecsSinceEpoch()); }

QDateTime simulatedNow() { return toQDateTime(Clock::now()); }

QString formatTime(Clock::TimePoint tp) {
    if (Clock::toEpochSeconds(tp) == 0) return QStringLiteral("-");
    return qs(Clock::format(tp));
}

bool showResult(QWidget* parent, const OpResult& result, const QString& title) {
    if (result.ok) {
        if (!result.message.empty()) QMessageBox::information(parent, title, qs(result.message));
    } else {
        QMessageBox::warning(parent, title, qs(result.message));
    }
    return result.ok;
}

QTableWidget* makeTable(const QStringList& headers, QWidget* parent) {
    auto* table = new QTableWidget(0, headers.size(), parent);
    table->setHorizontalHeaderLabels(headers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setStretchLastSection(true);
    table->setWordWrap(false);
    return table;
}

void fillRow(QTableWidget* table, int row, const QStringList& values) {
    for (int column = 0; column < values.size() && column < table->columnCount(); ++column) {
        auto* item = new QTableWidgetItem(values.at(column));
        item->setToolTip(values.at(column));
        table->setItem(row, column, item);
    }
}

QString selectedText(const QTableWidget* table, int column) {
    const auto rows = table->selectionModel() ? table->selectionModel()->selectedRows(column) : QModelIndexList{};
    if (rows.isEmpty()) return {};
    const auto* item = table->item(rows.first().row(), column);
    return item ? item->text() : QString();
}

QStringList selectedKeys(const QTableWidget* table, int column) {
    QStringList keys;
    if (!table->selectionModel()) return keys;
    for (const auto& index : table->selectionModel()->selectedRows(column))
        if (const auto* item = table->item(index.row(), column)) keys << item->text();
    return keys;
}

void reselect(QTableWidget* table, const QString& key, int column) {
    if (key.isEmpty()) return;
    for (int row = 0; row < table->rowCount(); ++row) {
        const auto* item = table->item(row, column);
        if (item && item->text() == key) {
            table->selectRow(row);
            return;
        }
    }
}

void wrapText(QTableWidget* table) {
    table->setWordWrap(true);
    table->setTextElideMode(Qt::ElideNone);
    table->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
}

QWidget* scrollablePage(QWidget* page) {
    auto* area = new QScrollArea;
    area->setWidget(page);
    area->setWidgetResizable(true);
    area->setFrameShape(QFrame::NoFrame);
    area->setObjectName("pageScroll");
    return area;
}

void fitPixmap(QLabel* label, const QPixmap& photo) {
    const QSize space = label->contentsRect().size().boundedTo(QSize(480, 340)) - QSize(2, 2);
    label->setPixmap(photo.scaled(space, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

QColor statusColor(const QString& status) {
    static const QSet<QString> good{"Active", "Approved", "Paid", "Available", "Online", "Granted", "Completed",
                                    "Acknowledged", "Free", "VALID", "ENTRY", "EXIT", "Open"};
    static const QSet<QString> waiting{"Pending", "PendingReview", "Pending Approval", "PendingVerification",
                                       "Reserved", "Nearly Full", "PaymentPending", "Draft", "Unpaid", "Raised", "New",
                                       "Occupied", "MANUAL_OVERRIDE", "Cancelled"};
    static const QSet<QString> bad{"Rejected", "Revoked", "Expired", "Full", "Overdue", "Suspended", "Deactivated",
                                   "PaymentFailed", "Declined", "Failed", "Blacklisted", "Offline", "DENIED"};
    if (good.contains(status)) return QColor(0x1b, 0x7f, 0x3a);
    if (waiting.contains(status)) return QColor(0xb2, 0x6a, 0x00);
    if (bad.contains(status)) return QColor(0xc0, 0x23, 0x23);
    return {};
}

void colorizeColumn(QTableWidget* table, int column) {
    for (int row = 0; row < table->rowCount(); ++row) {
        auto* item = table->item(row, column);
        if (!item) continue;
        const QColor color = statusColor(item->text());
        if (color.isValid()) {
            item->setForeground(color);
            QFont font = item->font();
            font.setBold(true);
            item->setFont(font);
        }
    }
}

void setBanner(QLabel* label, bool ok, const QString& text) {
    label->setText(text);
    label->setWordWrap(true);
    label->setStyleSheet(ok ? "QLabel{background:#e3f4e8;color:#145c2a;border:1px solid #8fd1a4;border-radius:6px;"
                              "padding:10px;font-weight:600;}"
                            : "QLabel{background:#fdecea;color:#8a1c1c;border:1px solid #f0a8a8;border-radius:6px;"
                              "padding:10px;font-weight:600;}");
}

QDateTimeEdit* makeDateTimeEdit(const QDateTime& value, QWidget* parent) {
    auto* edit = new QDateTimeEdit(value, parent);
    edit->setCalendarPopup(true);
    edit->setDisplayFormat("yyyy-MM-dd hh:mm");
    return edit;
}

QDateTime nextHour(int hours) {
    QDateTime now = simulatedNow();
    now.setTime(QTime(now.time().hour(), 0));
    return now.addSecs(3600LL * (hours + 1));
}

QString methodLabel(const QString& method) { return method == "RFID" ? QStringLiteral("RFID card") : QStringLiteral("QR code"); }

} // namespace ViewUtils
