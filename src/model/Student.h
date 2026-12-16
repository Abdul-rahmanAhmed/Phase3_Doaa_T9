#pragma once
// Class diagram: Student  (generalization -> User)
#include "User.h"

class Student : public User {
public:
    Student(std::string userId, std::string program, int year);
    ~Student() override;

    std::string getCategory() const override;
    bool isAuthorizedForZone(const ParkingZone& zone) const override;

    const std::string& getProgram() const { return program_; }
    int getAcademicYear() const { return academicYear_; }

private:
    std::string program_;
    int academicYear_;

    friend class JsonDataStore;
};
