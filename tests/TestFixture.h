#pragma once
// ---------------------------------------------------------------------------
// Shared GoogleTest fixture: every test starts from a fresh copy of the demo
// data (SeedData) in a temporary folder, driven through the same controllers
// the GUI uses.
//
// Demo data used by the tests:
//   Ahmed Hassan   student  ahmed.hassan@cu.edu.eg / Student@123  RFID-1001  permit UP-0001, vehicle ABC 123, fine FIN-0001
//   Mariam Adel    student  mariam.adel@cu.edu.eg  / Student@123  RFID-1002  no vehicle
//   Dr. Sara Nabil faculty  sara.nabil@cu.edu.eg   / Faculty@123  RFID-2001  permit UP-0002, vehicle XYZ 789
//   Hany Mostafa   staff    hany.mostafa@cu.edu.eg / Staff@123    RFID-3001  request REQ-0003 pending review
//   admin@cu.edu.eg / Admin@123, security@cu.edu.eg / Security@123, MGR-001 / Manager@123
//   Zones: Z-A students (12, reservations), Z-B faculty (8, reservations), Z-C staff,
//          Z-D overflow (10, 8 occupied), Z-V visitors (6)   Gates: G-A1 G-B1 G-C1 G-D1 G-V1
// ---------------------------------------------------------------------------
#include <gtest/gtest.h>

#include <filesystem>
#include <memory>
#include <string>

#include "ApplicationController.h"

class UniversityPermit;

class ErkenlyTest : public ::testing::Test {
protected:
    void SetUp() override;
    void TearDown() override;

    ParkingSystem& sys() { return app->system(); }

    OpResult login(const std::string& email, const std::string& password);
    void logout() { app->auth().logout(); }
    void loginAdmin();
    void loginOfficer();

    // Creates a file of `bytes` bytes and returns its absolute path.
    std::string makeFile(const std::string& name, std::size_t bytes = 2048);
    // Registers, pays for and approves a new vehicle for the given user; returns the user's permit.
    std::shared_ptr<UniversityPermit> givePermit(const std::string& email, const std::string& password,
                                                 const std::string& plate);
    std::string lastOutboxMessage() const;
    static std::string extractCode(const std::string& message);   // first 6-digit number
    std::size_t alertCount(const std::string& type) const;

    std::filesystem::path dir;
    std::unique_ptr<ApplicationController> app;
};
