#pragma once
// ---------------------------------------------------------------------------
// Class diagram: Visitor
// visitorId holds the visitor's identification number (national ID /
// passport), which FR-32 calls "identification details".
// ---------------------------------------------------------------------------
#include <memory>
#include <string>
#include <vector>

#include "support/Clock.h"

class VisitorPermit;

class Visitor : public std::enable_shared_from_this<Visitor> {
public:
    Visitor(std::string visitorId, std::string fullName, std::string phone);
    ~Visitor();

    // FR-31: online / at-gate request -> a Pending VisitorPermit.
    std::shared_ptr<VisitorPermit> submitRequest(Clock::TimePoint from, Clock::TimePoint to);

    const std::string& getVisitorId() const { return visitorId_; }
    const std::string& getFullName() const { return fullName_; }
    const std::string& getPhone() const { return phone_; }
    const std::string& getPlateNumber() const { return plateNumber_; }
    const std::string& getHostDepartment() const { return hostDepartment_; }
    const std::string& getPurpose() const { return purpose_; }

    void setFullName(const std::string& name) { fullName_ = name; }
    void setPhone(const std::string& phone) { phone_ = phone; }
    void setPlateNumber(const std::string& plate);
    void setHostDepartment(const std::string& department) { hostDepartment_ = department; }
    void setPurpose(const std::string& purpose) { purpose_ = purpose; }

    // UC-08 2a: all mandatory identification fields completed?
    bool hasCompleteDetails() const;

    const std::vector<std::shared_ptr<VisitorPermit>>& getPermits() const { return permits_; }
    void addPermit(const std::shared_ptr<VisitorPermit>& permit);

private:
    std::string visitorId_;
    std::string fullName_;
    std::string phone_;
    std::string plateNumber_;
    std::string hostDepartment_;
    std::string purpose_;

    std::vector<std::shared_ptr<VisitorPermit>> permits_;   // Visitor 1 -- * VisitorPermit

    friend class JsonDataStore;
};
