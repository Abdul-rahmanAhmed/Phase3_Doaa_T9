#pragma once
// ---------------------------------------------------------------------------
// VisitorController  (EXTRA - MVC controller)
// FR-31 online / at-gate visitor requests, FR-32 visitor details,
// UC-08 Generate Temporary Visitor QR Pass (FR-33..FR-35, SD-06).
// ---------------------------------------------------------------------------
#include <memory>
#include <string>
#include <vector>

#include "ControllerContext.h"
#include "support/Clock.h"

class AuthController;
class Visitor;
class VisitorPermit;

struct VisitorDetails {
    std::string visitorId;   // national ID / passport number
    std::string fullName;
    std::string phone;
    std::string plate;
    std::string hostDepartment;
    std::string purpose;
};

class VisitorController {
public:
    VisitorController(ControllerContext& context, AuthController& auth);

    // FR-31: online request (no account needed).
    OpResult submitOnlineRequest(const VisitorDetails& details, Clock::TimePoint from, Clock::TimePoint to);
    // FR-31: request recorded by security personnel at the gate.
    OpResult registerAtGate(const VisitorDetails& details, Clock::TimePoint from, Clock::TimePoint to);

    std::vector<std::shared_ptr<VisitorPermit>> pendingRequests() const;
    std::vector<std::shared_ptr<VisitorPermit>> allPasses() const;

    // UC-08 (admin): issue a pass for a pending request ...
    OpResult issuePass(const std::string& permitId, const std::string& zoneId, std::shared_ptr<VisitorPermit>& pass);
    // ... or enter the visitor's details directly and issue (FR-32).
    OpResult registerAndIssue(const VisitorDetails& details, Clock::TimePoint from, Clock::TimePoint to,
                              const std::string& zoneId, std::shared_ptr<VisitorPermit>& pass);
    OpResult rejectRequest(const std::string& permitId);

    // Lets a visitor display their issued passes (FR-35) without an account.
    std::vector<std::shared_ptr<VisitorPermit>> lookupPasses(const std::string& visitorId, const std::string& phone) const;

private:
    std::shared_ptr<Visitor> upsertVisitor(const VisitorDetails& details);

    ControllerContext& context_;
    AuthController& auth_;
};
