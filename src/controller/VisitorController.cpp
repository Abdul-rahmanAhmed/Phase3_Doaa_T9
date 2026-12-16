#include "VisitorController.h"

#include "Administrator.h"
#include "AuthController.h"
#include "ParkingSystem.h"
#include "ParkingZone.h"
#include "SecurityPersonnel.h"
#include "Visitor.h"
#include "VisitorPermit.h"
#include "support/DomainError.h"
#include "support/TextUtil.h"

VisitorController::VisitorController(ControllerContext& context, AuthController& auth)
    : context_(context), auth_(auth) {}

std::shared_ptr<Visitor> VisitorController::upsertVisitor(const VisitorDetails& details) {
    auto visitor = context_.system().findVisitor(details.visitorId);
    if (!visitor)
        visitor = std::make_shared<Visitor>(TextUtil::trim(details.visitorId), TextUtil::trim(details.fullName),
                                            TextUtil::trim(details.phone));
    visitor->setFullName(TextUtil::trim(details.fullName));
    visitor->setPhone(TextUtil::trim(details.phone));
    visitor->setPlateNumber(details.plate);
    visitor->setHostDepartment(TextUtil::trim(details.hostDepartment));
    visitor->setPurpose(TextUtil::trim(details.purpose));
    return visitor;
}

OpResult VisitorController::submitOnlineRequest(const VisitorDetails& details, Clock::TimePoint from,
                                                Clock::TimePoint to) {
    try {
        const auto request = upsertVisitor(details)->submitRequest(from, to);
        context_.commit();
        return OpResult::success("Request " + request->getPermitId() +
                                 " was sent to the parking administration. You will receive an SMS with your QR pass "
                                 "once it is issued.");
    } catch (const DomainError& error) {
        return OpResult::failure(error.what());
    }
}

OpResult VisitorController::registerAtGate(const VisitorDetails& details, Clock::TimePoint from, Clock::TimePoint to) {
    const auto officer = auth_.currentOfficer();
    if (!officer) return OpResult::failure("Only security personnel can register visitors at the gate.");
    try {
        const auto request = officer->registerVisitorAtGate(details.visitorId, details.fullName, details.phone,
                                                            details.plate, details.hostDepartment, details.purpose,
                                                            from, to);
        context_.commit();
        return OpResult::success("Visitor request " + request->getPermitId() +
                                 " recorded and sent to the parking administration for a QR pass.");
    } catch (const DomainError& error) {
        return OpResult::failure(error.what());
    }
}

std::vector<std::shared_ptr<VisitorPermit>> VisitorController::pendingRequests() const {
    std::vector<std::shared_ptr<VisitorPermit>> result;
    for (const auto& pass : context_.system().visitorPermits())
        if (pass->getStatus() == Permit::kPending) result.push_back(pass);
    return result;
}

std::vector<std::shared_ptr<VisitorPermit>> VisitorController::allPasses() const {
    return context_.system().visitorPermits();
}

OpResult VisitorController::issuePass(const std::string& permitId, const std::string& zoneId,
                                      std::shared_ptr<VisitorPermit>& pass) {
    const auto admin = auth_.currentAdmin();
    if (!admin) return OpResult::failure("Only parking administrators can issue visitor passes.");
    const auto request = std::dynamic_pointer_cast<VisitorPermit>(context_.system().findPermit(permitId));
    if (!request || request->getStatus() != Permit::kPending) return OpResult::failure("Select a pending visitor request.");
    const auto visitor = request->getVisitor();
    if (!visitor) return OpResult::failure("The request has no visitor details.");
    try {
        pass = admin->generateTemporaryVisitorPass(visitor->getVisitorId(), request->getValidFrom(),
                                                   request->getValidTo(), zoneId);
        context_.commit();
        return OpResult::success("Visitor pass " + pass->getPermitId() + " issued and sent to " + visitor->getPhone() + ".");
    } catch (const DomainError& error) {
        return OpResult::failure(error.what());
    }
}

OpResult VisitorController::registerAndIssue(const VisitorDetails& details, Clock::TimePoint from, Clock::TimePoint to,
                                             const std::string& zoneId, std::shared_ptr<VisitorPermit>& pass) {
    const auto admin = auth_.currentAdmin();
    if (!admin) return OpResult::failure("Only parking administrators can issue visitor passes.");
    const auto visitor = upsertVisitor(details);
    if (!visitor->hasCompleteDetails())   // UC-08 2a
        return OpResult::failure("Complete all mandatory visitor fields: ID number, full name, phone, vehicle plate and "
                                 "host department.");
    try {
        ParkingSystem& system = context_.system();
        const bool isNew = !system.findVisitor(visitor->getVisitorId());
        if (isNew) system.addVisitor(visitor);
        try {
            pass = admin->generateTemporaryVisitorPass(visitor->getVisitorId(), from, to, zoneId);
        } catch (...) {
            // do not keep a newly entered visitor that has no pass
            if (isNew && visitor->getPermits().empty()) system.removeVisitor(visitor->getVisitorId());
            throw;
        }
        context_.commit();
        return OpResult::success("Visitor pass " + pass->getPermitId() + " issued and sent to " + visitor->getPhone() + ".");
    } catch (const DomainError& error) {
        return OpResult::failure(error.what());
    }
}

OpResult VisitorController::rejectRequest(const std::string& permitId) {
    const auto admin = auth_.currentAdmin();
    if (!admin) return OpResult::failure("Only parking administrators can reject visitor requests.");
    const auto request = std::dynamic_pointer_cast<VisitorPermit>(context_.system().findPermit(permitId));
    if (!request || request->getStatus() != Permit::kPending) return OpResult::failure("Select a pending visitor request.");
    admin->managePermit(permitId, Administrator::kRevoke);
    if (const auto visitor = request->getVisitor())
        context_.system().notifyExternal(visitor->getFullName(), visitor->getPhone(),
                                         "Your Erkenly visitor parking request " + permitId + " was declined.", "SMS");
    context_.commit();
    return OpResult::success("Visitor request " + permitId + " declined.");
}

std::vector<std::shared_ptr<VisitorPermit>> VisitorController::lookupPasses(const std::string& visitorId,
                                                                            const std::string& phone) const {
    const auto visitor = context_.system().findVisitor(visitorId);
    if (!visitor || visitor->getPhone() != TextUtil::trim(phone)) return {};
    return visitor->getPermits();
}
