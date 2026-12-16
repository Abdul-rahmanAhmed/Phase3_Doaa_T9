#pragma once
// Class diagram: Staff  (generalization -> User)
#include "User.h"

class Staff : public User {
public:
    Staff(std::string userId, std::string staffId, std::string unit);
    ~Staff() override;

    std::string getCategory() const override;
    bool isAuthorizedForZone(const ParkingZone& zone) const override;

    const std::string& getStaffId() const { return staffId_; }
    const std::string& getUnit() const { return unit_; }

private:
    std::string staffId_;
    std::string unit_;

    friend class JsonDataStore;
};
