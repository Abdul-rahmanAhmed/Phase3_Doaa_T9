#pragma once
// ---------------------------------------------------------------------------
// UniversityDirectory  (EXTRA class - simulated external system)
//
// FR-02 / UC-01 step 3 require the system to validate a university ID and
// email "against the university directory".  The real directory is outside
// the scope of the project, so this class simulates it with seeded records
// (stored in data/directory.json).  The record also carries the official
// information the user registers with (name, category, RFID card ID ...).
// ---------------------------------------------------------------------------
#include <optional>
#include <string>
#include <vector>

struct DirectoryRecord {
    std::string universityId;
    std::string email;
    std::string fullName;
    std::string category;      // Student | Faculty | Staff
    std::string phone;
    std::string rfidCardId;    // university RFID card (FR-14)
    // Student
    std::string program;
    int academicYear = 0;
    // Faculty (professors and teaching assistants)
    std::string department;
    std::string rank;
    // Staff
    std::string staffId;
    std::string unit;
};

class UniversityDirectory {
public:
    void addRecord(const DirectoryRecord& record);
    void clear();

    // Returns the record only when BOTH the university ID and the email match
    // the same directory entry (email comparison is case-insensitive).
    std::optional<DirectoryRecord> verify(const std::string& universityId,
                                          const std::string& email) const;

    const std::vector<DirectoryRecord>& records() const { return records_; }

private:
    std::vector<DirectoryRecord> records_;
};
