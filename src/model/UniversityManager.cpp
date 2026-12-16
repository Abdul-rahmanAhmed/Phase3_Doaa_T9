#include "UniversityManager.h"

#include "ParkingSystem.h"
#include "Report.h"

#include <utility>

UniversityManager::UniversityManager(std::string managerId, std::string division)
    : managerId_(std::move(managerId)), division_(std::move(division)) {}

UniversityManager::~UniversityManager() = default;

std::vector<std::shared_ptr<Report>> UniversityManager::viewReports(Clock::TimePoint start, Clock::TimePoint end) {
    ParkingSystem& system = ParkingSystem::current();
    std::vector<std::shared_ptr<Report>> reports;

    auto usage = std::make_shared<Report>(system.nextId("RPT"), Report::kUsage, start, end);
    usage->generateUsageReport(start, end);
    auto violations = std::make_shared<Report>(system.nextId("RPT"), Report::kViolations, start, end);
    violations->generateViolationReport(start, end);
    auto peak = std::make_shared<Report>(system.nextId("RPT"), Report::kPeakDemand, start, end);
    peak->generatePeakDemandReport(start, end);

    for (const auto& report : {usage, violations, peak}) {
        system.addReport(report);
        reports.push_back(report);
    }
    return reports;
}

std::string UniversityManager::identifyPeakDemand(Clock::TimePoint start, Clock::TimePoint end) {
    return Report::peakHourSummary(start, end);
}
