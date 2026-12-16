#pragma once
// ---------------------------------------------------------------------------
// Class diagram: Report   (Report ..> AccessLog)
// Added attribute content: the generated report text (the diagram has no
// attribute to hold the report body).
// ---------------------------------------------------------------------------
#include <string>

#include "support/Clock.h"

class Report {
public:
    static inline const std::string kUsage = "Usage";
    static inline const std::string kViolations = "Violations";
    static inline const std::string kPeakDemand = "Peak Demand";

    Report(std::string reportId, std::string type, Clock::TimePoint start, Clock::TimePoint end);
    ~Report();

    Report generateUsageReport(Clock::TimePoint start, Clock::TimePoint end);
    Report generateViolationReport(Clock::TimePoint start, Clock::TimePoint end);
    Report generatePeakDemandReport(Clock::TimePoint start, Clock::TimePoint end);

    const std::string& getReportId() const { return reportId_; }
    const std::string& getReportType() const { return reportType_; }
    Clock::TimePoint getGeneratedAt() const { return generatedAt_; }
    Clock::TimePoint getPeriodStart() const { return periodStart_; }
    Clock::TimePoint getPeriodEnd() const { return periodEnd_; }
    const std::string& getContent() const { return content_; }

    // Peak hour of ENTRY events in the period, e.g. "08:00-09:00 (12 entries)".
    static std::string peakHourSummary(Clock::TimePoint start, Clock::TimePoint end);

private:
    void beginPeriod(const std::string& type, Clock::TimePoint start, Clock::TimePoint end);

    std::string reportId_;
    std::string reportType_;
    Clock::TimePoint generatedAt_;
    Clock::TimePoint periodStart_;
    Clock::TimePoint periodEnd_;
    std::string content_;

    friend class JsonDataStore;
};
