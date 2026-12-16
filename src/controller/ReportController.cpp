#include "ReportController.h"

#include "AuthController.h"
#include "ParkingSystem.h"
#include "Report.h"
#include "UniversityManager.h"

ReportController::ReportController(ControllerContext& context, AuthController& auth) : context_(context), auth_(auth) {}

OpResult ReportController::generate(const std::string& type, Clock::TimePoint start, Clock::TimePoint end,
                                    std::shared_ptr<Report>& report) {
    if (!auth_.currentAdmin()) return OpResult::failure("Only parking administrators can generate reports here.");
    if (end <= start) return OpResult::failure("The end of the period must be after its start.");
    ParkingSystem& system = context_.system();
    report = std::make_shared<Report>(system.nextId("RPT"), type, start, end);
    if (type == Report::kUsage)
        report->generateUsageReport(start, end);
    else if (type == Report::kViolations)
        report->generateViolationReport(start, end);
    else if (type == Report::kPeakDemand)
        report->generatePeakDemandReport(start, end);
    else
        return OpResult::failure("Unknown report type.");
    system.addReport(report);
    context_.commit();
    return OpResult::success("Report " + report->getReportId() + " generated and shared with university management.");
}

OpResult ReportController::managerReports(Clock::TimePoint start, Clock::TimePoint end,
                                          std::vector<std::shared_ptr<Report>>& reports) {
    const auto manager = auth_.currentManager();
    if (!manager) return OpResult::failure("Only university management can view these reports.");
    if (end <= start) return OpResult::failure("The end of the period must be after its start.");
    reports = manager->viewReports(start, end);
    context_.commit();
    return OpResult::success();
}

OpResult ReportController::peakDemand(Clock::TimePoint start, Clock::TimePoint end, std::string& summary) {
    const auto manager = auth_.currentManager();
    if (!manager) return OpResult::failure("Only university management can view these reports.");
    summary = manager->identifyPeakDemand(start, end);
    return OpResult::success();
}

std::vector<std::shared_ptr<Report>> ReportController::history() const { return context_.system().reports(); }
