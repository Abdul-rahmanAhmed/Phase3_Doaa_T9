#pragma once
// ---------------------------------------------------------------------------
// Class diagram: VisitorPermit (generalization -> Permit)
// A visitor request is stored as a VisitorPermit in status "Pending"; the
// admin issues it (status "Active" + QR) with generateTemporaryVisitorPass.
// Added associations: the permitted ParkingZone (UC-08 step 3) and the Visitor.
// ---------------------------------------------------------------------------
#include <memory>

#include "Permit.h"

class ParkingZone;
class Visitor;

class VisitorPermit : public Permit {
public:
    VisitorPermit(std::string permitId, Clock::TimePoint from, Clock::TimePoint to);
    ~VisitorPermit() override;

    std::string getCredentialType() const override;
    bool validateAccess(Clock::TimePoint at) const override;
    bool isWithinValidity(Clock::TimePoint time) const;

    Clock::TimePoint getValidFrom() const { return validFrom_; }
    Clock::TimePoint getValidTo() const { return validTo_; }
    const std::string& getVisitorPlate() const { return visitorPlate_; }
    void setVisitorPlate(const std::string& plate);

    std::shared_ptr<ParkingZone> getZone() const { return zone_.lock(); }
    void setZone(const std::shared_ptr<ParkingZone>& zone) { zone_ = zone; }
    std::shared_ptr<Visitor> getVisitor() const { return visitor_.lock(); }
    void setVisitor(const std::shared_ptr<Visitor>& visitor) { visitor_ = visitor; }

protected:
    Clock::TimePoint validityStart() const override { return validFrom_; }

private:
    Clock::TimePoint validFrom_;
    Clock::TimePoint validTo_;
    std::string visitorPlate_;

    std::weak_ptr<ParkingZone> zone_;
    std::weak_ptr<Visitor> visitor_;

    friend class JsonDataStore;
};
