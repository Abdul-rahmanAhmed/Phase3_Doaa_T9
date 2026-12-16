#pragma once
// ---------------------------------------------------------------------------
// Class diagram: Violation   (Violation <>-- Fine composition, Vehicle 1 -- *)
// Added attribute plateNumber: SD-03 constructs the violation with the plate
// and UC-06 2a logs violations of unregistered vehicles "against the plate".
// ---------------------------------------------------------------------------
#include <memory>
#include <string>

#include "support/Clock.h"

class Fine;
class Vehicle;

class Violation : public std::enable_shared_from_this<Violation> {
public:
    Violation(std::string violationId, std::string type, std::string location);
    ~Violation();

    bool record();
    std::shared_ptr<Fine> generateFine(double amount);
    void notifyOwner();

    const std::string& getViolationId() const { return violationId_; }
    const std::string& getViolationType() const { return violationType_; }
    const std::string& getDescription() const { return description_; }
    const std::string& getEvidenceRef() const { return evidenceRef_; }
    Clock::TimePoint getRecordedAt() const { return recordedAt_; }
    const std::string& getLocation() const { return location_; }
    const std::string& getPlateNumber() const { return plateNumber_; }

    void setDescription(const std::string& description) { description_ = description; }
    void setEvidenceRef(const std::string& ref) { evidenceRef_ = ref; }
    void setPlateNumber(const std::string& plate);

    std::shared_ptr<Fine> getFine() const { return fine_; }
    std::shared_ptr<Vehicle> getVehicle() const { return vehicle_.lock(); }
    void setVehicle(const std::shared_ptr<Vehicle>& vehicle) { vehicle_ = vehicle; }

private:
    std::string violationId_;
    std::string violationType_;
    std::string description_;
    std::string evidenceRef_;
    Clock::TimePoint recordedAt_{};
    std::string location_;
    std::string plateNumber_;

    std::shared_ptr<Fine> fine_;
    std::weak_ptr<Vehicle> vehicle_;

    friend class JsonDataStore;
};
