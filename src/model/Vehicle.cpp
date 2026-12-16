#include "Vehicle.h"

#include "User.h"
#include "support/TextUtil.h"

#include <utility>

Vehicle::Vehicle(std::string vehicleId, std::string plate, std::string make, std::string model,
                 std::string color)
    : vehicleId_(std::move(vehicleId)),
      licensePlate_(TextUtil::normalizePlate(plate)),
      make_(TextUtil::trim(make)),
      model_(TextUtil::trim(model)),
      color_(TextUtil::trim(color)),
      registrationStatus_(kPendingApproval) {}

Vehicle::~Vehicle() = default;

bool Vehicle::updateDetails(const std::string& model, const std::string& color) {
    const std::string newModel = TextUtil::trim(model);
    const std::string newColor = TextUtil::trim(color);
    if (newModel.empty() || newColor.empty()) return false;
    model_ = newModel;
    color_ = newColor;
    return true;
}

bool Vehicle::isApproved() const { return registrationStatus_ == kApproved; }

std::shared_ptr<User> Vehicle::getOwner() const { return owner_.lock(); }

void Vehicle::addViolation(const std::shared_ptr<Violation>& violation) {
    violations_.push_back(violation);
}
