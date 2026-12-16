#include "Report.h"

#include "AccessLog.h"
#include "Fine.h"
#include "ParkingSystem.h"
#include "ParkingZone.h"
#include "Reservation.h"
#include "SecurityAlert.h"
#include "Violation.h"
#include "support/ParkingRules.h"
#include "support/TextUtil.h"

#include <algorithm>
#include <array>
#include <iomanip>
#include <map>
#include <sstream>
#include <utility>

namespace {
std::string hourRange(int hour) {
    std::ostringstream out;
    out << std::setw(2) << std::setfill('0') << hour << ":00-" << std::setw(2) << std::setfill('0') << (hour + 1) % 24
        << ":00";
    return out.str();
}

std::string header(const std::string& title, Clock::TimePoint start, Clock::TimePoint end) {
    return title + "\nPeriod: " + Clock::format(start) + "  ->  " + Clock::format(end) +
           "\nGenerated: " + Clock::format(Clock::now()) + "\n" + std::string(60, '=') + "\n";
}
} // namespace

Report::Report(std::string reportId, std::string type, Clock::TimePoint start, Clock::TimePoint end)
    : reportId_(std::move(reportId)),
      reportType_(std::move(type)),
      generatedAt_(Clock::now()),
      periodStart_(start),
      periodEnd_(end) {}

Report::~Report() = default;

void Report::beginPeriod(const std::string& type, Clock::TimePoint start, Clock::TimePoint end) {
    reportType_ = type;
    periodStart_ = start;
    periodEnd_ = end;
    generatedAt_ = Clock::now();
}

// ------------------------------------------------------------ usage (FR-46) --
Report Report::generateUsageReport(Clock::TimePoint start, Clock::TimePoint end) {
    beginPeriod(kUsage, start, end);
    ParkingSystem& system = ParkingSystem::current();
    const auto events = AccessLog::getEventsByPeriod(start, end);

    std::map<std::string, int> byType;
    std::map<std::string, int> byMethod;
    for (const auto& event : events) {
        ++byType[event.getEventType()];
        if (event.getEventType() == AccessLog::kEntry) ++byMethod[event.getMethod()];
    }

    std::ostringstream out;
    out << header("PARKING USAGE REPORT  (" + reportId_ + ")", start, end);
    out << "Gate events\n"
        << "  Entries granted      : " << byType[AccessLog::kEntry] << "\n"
        << "  Exits                : " << byType[AccessLog::kExit] << "\n"
        << "  Denied attempts      : " << byType[AccessLog::kDenied] << "\n"
        << "  Manual overrides     : " << byType[AccessLog::kManualOverride] << "\n"
        << "  Entries by RFID      : " << byMethod["RFID"] << "\n"
        << "  Entries by QR        : " << byMethod["QR"] << "\n\n";

    out << "Current zone occupancy\n";
    out << "  " << std::left << std::setw(34) << "Zone" << std::right << std::setw(9) << "Capacity" << std::setw(10)
        << "Occupied" << std::setw(10) << "Reserved" << std::setw(11) << "Available" << "  Status\n";
    for (const auto& zone : system.zones()) {
        out << "  " << std::left << std::setw(34) << zone->getName().substr(0, 33) << std::right << std::setw(9)
            << zone->getCapacity() << std::setw(10) << zone->getOccupiedSpaces() << std::setw(10)
            << zone->getReservedSpaces() << std::setw(11) << zone->getAvailableSpaces() << "  "
            << zone->getStatusLabel() << (system.isZoneFeedDelayed(*zone) ? " (status delayed)" : "") << "\n";
    }

    std::map<std::string, int> reservationsByStatus;
    for (const auto& reservation : system.reservations())
        if (reservation->getStartTime() >= start && reservation->getStartTime() <= end)
            ++reservationsByStatus[reservation->getStatus()];
    out << "\nReservations starting in the period\n";
    if (reservationsByStatus.empty()) out << "  none\n";
    for (const auto& [status, count] : reservationsByStatus) out << "  " << std::left << std::setw(21) << status << ": " << count << "\n";

    content_ = out.str();
    return *this;
}

// -------------------------------------------------------- violations (FR-46) --
Report Report::generateViolationReport(Clock::TimePoint start, Clock::TimePoint end) {
    beginPeriod(kViolations, start, end);
    ParkingSystem& system = ParkingSystem::current();
    const auto now = Clock::now();

    std::map<std::string, int> byType;
    int unregistered = 0;
    int fines = 0;
    int overdue = 0;
    double issued = 0.0;
    double collected = 0.0;
    double outstanding = 0.0;
    for (const auto& violation : system.violations()) {
        if (violation->getRecordedAt() < start || violation->getRecordedAt() > end) continue;
        ++byType[violation->getViolationType()];
        const auto fine = violation->getFine();
        if (!fine) {
            ++unregistered;
            continue;
        }
        ++fines;
        issued += fine->getAmount();
        if (fine->isPaid()) {
            collected += fine->getAmount();
        } else {
            outstanding += fine->getAmount();
            if (fine->isOverdue(now)) ++overdue;
        }
    }

    std::map<std::string, int> alertsByType;
    for (const auto& alert : system.alerts())
        if (alert->getCreatedAt() >= start && alert->getCreatedAt() <= end) ++alertsByType[alert->getAlertType()];

    std::ostringstream out;
    out << header("VIOLATIONS REPORT  (" + reportId_ + ")", start, end);
    out << "Violations by category\n";
    int total = 0;
    for (const auto& type : ParkingRules::violationTypes()) {
        out << "  " << std::left << std::setw(22) << type << ": " << byType[type] << "\n";
        total += byType[type];
    }
    out << "  " << std::left << std::setw(22) << "TOTAL" << ": " << total << "\n"
        << "  Unregistered vehicles : " << unregistered << " (logged without a fine)\n\n"
        << "Fines\n"
        << "  Fines issued          : " << fines << "  (" << TextUtil::formatMoney(issued) << ")\n"
        << "  Collected             : " << TextUtil::formatMoney(collected) << "\n"
        << "  Outstanding           : " << TextUtil::formatMoney(outstanding) << "  (" << overdue << " overdue)\n\n"
        << "Security alerts raised\n";
    if (alertsByType.empty()) out << "  none\n";
    for (const auto& [type, count] : alertsByType) out << "  " << std::left << std::setw(26) << type << ": " << count << "\n";

    content_ = out.str();
    return *this;
}

// ------------------------------------------------------- peak demand (FR-46) --
Report Report::generatePeakDemandReport(Clock::TimePoint start, Clock::TimePoint end) {
    beginPeriod(kPeakDemand, start, end);
    std::array<int, 24> byHour{};
    std::map<std::string, int> byDay;
    for (const auto& event : AccessLog::getEventsByPeriod(start, end)) {
        if (event.getEventType() != AccessLog::kEntry) continue;
        ++byHour[static_cast<std::size_t>(Clock::localHour(event.getTimestamp()))];
        ++byDay[Clock::format(event.getTimestamp()).substr(0, 10)];
    }
    const int maxCount = *std::max_element(byHour.begin(), byHour.end());

    std::ostringstream out;
    out << header("PEAK DEMAND REPORT  (" + reportId_ + ")", start, end);
    out << peakHourSummary(start, end) << "\n\nEntries by hour of day\n";
    for (int hour = 0; hour < 24; ++hour) {
        const int count = byHour[static_cast<std::size_t>(hour)];
        if (count == 0) continue;
        const int bar = maxCount == 0 ? 0 : std::max(1, count * 30 / maxCount);
        out << "  " << hourRange(hour) << "  " << std::setw(4) << count << "  " << std::string(bar, '#') << "\n";
    }
    out << "\nEntries by day\n";
    if (byDay.empty()) out << "  none\n";
    for (const auto& [day, count] : byDay) out << "  " << day << "  " << count << "\n";

    content_ = out.str();
    return *this;
}

std::string Report::peakHourSummary(Clock::TimePoint start, Clock::TimePoint end) {
    std::array<int, 24> byHour{};
    int total = 0;
    for (const auto& event : AccessLog::getEventsByPeriod(start, end)) {
        if (event.getEventType() != AccessLog::kEntry) continue;
        ++byHour[static_cast<std::size_t>(Clock::localHour(event.getTimestamp()))];
        ++total;
    }
    if (total == 0) return "No vehicle entries were recorded in this period, so there is no peak yet.";
    const auto peak = std::max_element(byHour.begin(), byHour.end());
    const int hour = static_cast<int>(peak - byHour.begin());
    std::ostringstream out;
    out << "Peak demand: " << hourRange(hour) << " with " << *peak << " of " << total << " entries ("
        << (*peak * 100 / total) << "%).";
    return out.str();
}
