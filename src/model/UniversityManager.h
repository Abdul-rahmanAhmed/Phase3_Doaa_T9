#pragma once
// ---------------------------------------------------------------------------
// Class diagram: UniversityManager  (NOT a User subclass, exactly as drawn)
// Signs in through the separate "Management" login; credentials are kept
// by ParkingSystem (the class itself has no password attribute).
// ---------------------------------------------------------------------------
#include <memory>
#include <string>
#include <vector>

#include "support/Clock.h"

class Report;

class UniversityManager {
public:
    UniversityManager(std::string managerId, std::string division);
    ~UniversityManager();

    std::vector<std::shared_ptr<Report>> viewReports(Clock::TimePoint start, Clock::TimePoint end);
    std::string identifyPeakDemand(Clock::TimePoint start, Clock::TimePoint end);

    const std::string& getManagerId() const { return managerId_; }
    const std::string& getDivision() const { return division_; }

private:
    std::string managerId_;
    std::string division_;

    friend class JsonDataStore;
};
