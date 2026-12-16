#pragma once
// ---------------------------------------------------------------------------
// ViewUtils  (EXTRA - View helpers)
// Conversions between the model types (std::string, Clock::TimePoint) and
// Qt types, plus small table / message-box helpers shared by all views.
// ---------------------------------------------------------------------------
#include <QColor>
#include <QDateTime>
#include <QString>
#include <QStringList>

#include <string>

#include "support/Clock.h"

class QDateTimeEdit;
class QTableWidget;
class QWidget;
class QLabel;
struct OpResult;

namespace ViewUtils {

inline QString qs(const std::string& text) { return QString::fromStdString(text); }
inline std::string ss(const QString& text) { return text.trimmed().toStdString(); }

QDateTime toQDateTime(Clock::TimePoint tp);
Clock::TimePoint fromQDateTime(const QDateTime& dateTime);
QDateTime simulatedNow();
QString formatTime(Clock::TimePoint tp);

// Shows the result of a controller operation; returns result.ok.
bool showResult(QWidget* parent, const OpResult& result, const QString& title);

// Table helpers.
QTableWidget* makeTable(const QStringList& headers, QWidget* parent = nullptr);
void fillRow(QTableWidget* table, int row, const QStringList& values);
QString selectedText(const QTableWidget* table, int column = 0);
void reselect(QTableWidget* table, const QString& key, int column = 0);
QStringList selectedKeys(const QTableWidget* table, int column = 0);

// Status colouring (green = good, amber = waiting, red = problem).
QColor statusColor(const QString& status);
void colorizeColumn(QTableWidget* table, int column);

// A coloured banner label used for verification / scan results.
void setBanner(QLabel* label, bool ok, const QString& text);

QString methodLabel(const QString& method);

// Date-time editor with calendar popup and "yyyy-MM-dd hh:mm" format.
QDateTimeEdit* makeDateTimeEdit(const QDateTime& value, QWidget* parent = nullptr);
// Next whole hour after the simulated "now" plus `hours`.
QDateTime nextHour(int hours = 0);

} // namespace ViewUtils
