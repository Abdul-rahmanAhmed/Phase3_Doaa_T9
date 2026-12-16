#pragma once
// Class diagram: Faculty  (generalization -> User)
// Professors and teaching assistants register as Faculty; Faculty is the
// "verified teaching staff" category used by FR-25.
#include <memory>
#include <vector>

#include "User.h"

class Faculty : public User {
public:
    Faculty(std::string userId, std::string department, std::string rank);
    ~Faculty() override;

    std::string getCategory() const override;
    bool isAuthorizedForZone(const ParkingZone& zone) const override;

    // UR-TS-01: designated staff (teaching-staff) parking zones.
    std::vector<std::shared_ptr<ParkingZone>> viewFacultyZones() const;

    const std::string& getDepartment() const { return department_; }
    const std::string& getRank() const { return rank_; }

private:
    std::string department_;
    std::string rank_;

    friend class JsonDataStore;
};
