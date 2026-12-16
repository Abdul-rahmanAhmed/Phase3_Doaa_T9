#pragma once
// ---------------------------------------------------------------------------
// Class diagram: AccessLog
// getEventsByPeriod() is a query over the whole access log, so it is a
// static member in C++.
// ---------------------------------------------------------------------------
#include <string>
#include <vector>

#include "support/Clock.h"

class AccessLog {
public:
    static inline const std::string kEntry = "ENTRY";
    static inline const std::string kExit = "EXIT";
    static inline const std::string kDenied = "DENIED";
    static inline const std::string kManualOverride = "MANUAL_OVERRIDE";

    AccessLog(std::string logId, std::string eventType, std::string method);
    ~AccessLog();

    void record();
    static std::vector<AccessLog> getEventsByPeriod(Clock::TimePoint start, Clock::TimePoint end);

    const std::string& getLogId() const { return logId_; }
    Clock::TimePoint getTimestamp() const { return timestamp_; }
    const std::string& getEventType() const { return eventType_; }
    const std::string& getMethod() const { return method_; }
    const std::string& getResult() const { return result_; }
    void setResult(const std::string& result) { result_ = result; }

private:
    std::string logId_;
    Clock::TimePoint timestamp_{};
    std::string eventType_;   // ENTRY | EXIT | DENIED | MANUAL_OVERRIDE
    std::string method_;      // RFID | QR | MANUAL
    std::string result_;

    friend class JsonDataStore;
};
