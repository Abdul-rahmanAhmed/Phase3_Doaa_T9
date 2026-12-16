// Implementation of the three campus-user subclasses of User:
// Student, Faculty and Staff (class diagram generalizations).
#include "Faculty.h"
#include "ParkingSystem.h"
#include "ParkingZone.h"
#include "Staff.h"
#include "Student.h"
#include "support/ParkingRules.h"

#include <utility>

// ----------------------------------------------------------------- Student --
Student::Student(std::string userId, std::string program, int year)
    : User(std::move(userId), "", ""), program_(std::move(program)), academicYear_(year) {}

Student::~Student() = default;

std::string Student::getCategory() const { return ParkingRules::kStudent; }

bool Student::isAuthorizedForZone(const ParkingZone& zone) const {
    return isActive() && zone.isAccessibleBy(*this);
}

// ----------------------------------------------------------------- Faculty --
Faculty::Faculty(std::string userId, std::string department, std::string rank)
    : User(std::move(userId), "", ""), department_(std::move(department)), rank_(std::move(rank)) {}

Faculty::~Faculty() = default;

std::string Faculty::getCategory() const { return ParkingRules::kFaculty; }

bool Faculty::isAuthorizedForZone(const ParkingZone& zone) const {
    // FR-25: staff (teaching-staff) zones are only for VERIFIED teaching staff,
    // i.e. a Faculty account whose identity was verified against the directory.
    return isActive() && zone.isAccessibleBy(*this);
}

std::vector<std::shared_ptr<ParkingZone>> Faculty::viewFacultyZones() const {
    std::vector<std::shared_ptr<ParkingZone>> result;
    for (const auto& zone : ParkingSystem::current().zones()) {
        if (zone->allowsCategory(ParkingRules::kFaculty)) result.push_back(zone);
    }
    return result;
}

// ------------------------------------------------------------------- Staff --
Staff::Staff(std::string userId, std::string staffId, std::string unit)
    : User(std::move(userId), "", ""), staffId_(std::move(staffId)), unit_(std::move(unit)) {}

Staff::~Staff() = default;

std::string Staff::getCategory() const { return ParkingRules::kStaff; }

bool Staff::isAuthorizedForZone(const ParkingZone& zone) const {
    return isActive() && zone.isAccessibleBy(*this);
}
