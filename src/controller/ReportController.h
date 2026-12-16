#pragma once
// ---------------------------------------------------------------------------
// ReportController  (EXTRA - MVC controller)
// FR-46 reports for administrators and UR-MG-01/02 for university management.
// ---------------------------------------------------------------------------
#include <memory>
#include <string>
#include <vector>

#include "ControllerContext.h"
#include "support/Clock.h"

class AuthController;
class Report;

class ReportController {
public:
    ReportController(ControllerContext& context, AuthController& auth);

    // Administrator: one report of the chosen type.
    OpResult generate(const std::string& type, Clock::TimePoint start, Clock::TimePoint end,
                      std::shared_ptr<Report>& report);
    // University manager: UniversityManager::viewReports (all three types).
    OpResult managerReports(Clock::TimePoint start, Clock::TimePoint end, std::vector<std::shared_ptr<Report>>& reports);
    OpResult peakDemand(Clock::TimePoint start, Clock::TimePoint end, std::string& summary);

    std::vector<std::shared_ptr<Report>> history() const;

private:
    ControllerContext& context_;
    AuthController& auth_;
};
