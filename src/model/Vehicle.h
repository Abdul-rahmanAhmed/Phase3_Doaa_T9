#pragma once
// Class diagram: Vehicle
#include <memory>
#include <string>
#include <vector>

class User;
class UniversityPermit;
class Violation;

class Vehicle {
public:
    static inline const std::string kPendingApproval = "Pending Approval";
    static inline const std::string kApproved = "Approved";
    static inline const std::string kRejected = "Rejected";
    static inline const std::string kBlacklisted = "Blacklisted";

    Vehicle(std::string vehicleId, std::string plate, std::string make, std::string model,
            std::string color);
    ~Vehicle();

    bool updateDetails(const std::string& model, const std::string& color);
    bool isApproved() const;
    std::shared_ptr<User> getOwner() const;

    const std::string& getVehicleId() const { return vehicleId_; }
    const std::string& getLicensePlate() const { return licensePlate_; }
    const std::string& getMake() const { return make_; }
    const std::string& getModel() const { return model_; }
    const std::string& getColor() const { return color_; }
    const std::string& getRegistrationStatus() const { return registrationStatus_; }
    void setRegistrationStatus(const std::string& status) { registrationStatus_ = status; }

    // A registration that still "holds" its plate (pending, approved or blacklisted).
    bool holdsPlate() const { return registrationStatus_ != kRejected; }

    // associations
    void setOwner(const std::shared_ptr<User>& owner) { owner_ = owner; }
    std::shared_ptr<UniversityPermit> getPermit() const { return permit_; }
    void setPermit(const std::shared_ptr<UniversityPermit>& permit) { permit_ = permit; }
    const std::vector<std::shared_ptr<Violation>>& getViolations() const { return violations_; }
    void addViolation(const std::shared_ptr<Violation>& violation);

private:
    std::string vehicleId_;
    std::string licensePlate_;
    std::string make_;
    std::string model_;
    std::string color_;
    std::string registrationStatus_;

    std::weak_ptr<User> owner_;                          // User 1 -- owns -- * Vehicle
    std::shared_ptr<UniversityPermit> permit_;           // Vehicle -> UniversityPermit
    std::vector<std::shared_ptr<Violation>> violations_; // Vehicle 1 -- * Violation

    friend class JsonDataStore;
};
