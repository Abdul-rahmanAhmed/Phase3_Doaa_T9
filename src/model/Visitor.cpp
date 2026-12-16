#include "Visitor.h"

#include "ParkingSystem.h"
#include "VisitorPermit.h"
#include "support/DomainError.h"
#include "support/TextUtil.h"

Visitor::Visitor(std::string visitorId, std::string fullName, std::string phone)
    : visitorId_(TextUtil::trim(visitorId)), fullName_(TextUtil::trim(fullName)), phone_(TextUtil::trim(phone)) {}

Visitor::~Visitor() = default;

void Visitor::setPlateNumber(const std::string& plate) { plateNumber_ = TextUtil::normalizePlate(plate); }

bool Visitor::hasCompleteDetails() const {
    return !visitorId_.empty() && !fullName_.empty() && !phone_.empty() && !plateNumber_.empty() &&
           !hostDepartment_.empty();
}

void Visitor::addPermit(const std::shared_ptr<VisitorPermit>& permit) { permits_.push_back(permit); }

std::shared_ptr<VisitorPermit> Visitor::submitRequest(Clock::TimePoint from, Clock::TimePoint to) {
    if (!hasCompleteDetails())
        throw DomainError("Complete all mandatory visitor fields: ID number, full name, phone, vehicle plate "
                          "and host department.");
    if (to <= from) throw DomainError("The visit end time must be after the start time.");
    if (to <= Clock::now()) throw DomainError("The requested visit period has already ended.");

    ParkingSystem& system = ParkingSystem::current();
    auto permit = std::make_shared<VisitorPermit>(system.nextId("VP"), from, to);
    permit->setVisitorPlate(plateNumber_);
    permit->setVisitor(shared_from_this());
    permits_.push_back(permit);
    system.addPermit(permit);
    if (!system.findVisitor(visitorId_)) system.addVisitor(shared_from_this());
    return permit;
}
