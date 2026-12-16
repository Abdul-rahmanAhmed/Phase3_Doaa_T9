// Data management (Phase 3 requirement 3): JSON persistence survives a restart.
#include "TestFixture.h"

#include "Fine.h"
#include "ParkingSpace.h"
#include "ParkingZone.h"
#include "Reservation.h"
#include "UniversityPermit.h"
#include "User.h"
#include "Vehicle.h"
#include "persistence/JsonDataStore.h"

#include <fstream>

using namespace std::chrono;

TEST_F(ErkenlyTest, DataSurvivesRestart) {
    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);
    const auto start = Clock::now() + hours(1);
    ASSERT_TRUE(app->parking().reserve("Z-A", "Z-A-S03", start, start + hours(1)).ok);
    ASSERT_TRUE(app->simulation().scanEntry("G-D1", "RFID-1001", "RFID").ok);
    const std::string qr = sys().findUserByEmail("ahmed.hassan@cu.edu.eg")->getPermit()->getQrCode();
    const int occupiedD = sys().findZone("Z-D")->getOccupiedSpaces();
    const auto users = sys().users().size();
    const auto logs = sys().accessLogs().size();
    app.reset();   // close the application

    app = std::make_unique<ApplicationController>(std::make_unique<JsonDataStore>(dir.string()));
    ASSERT_EQ(app->start({}), ApplicationController::StartResult::Loaded);
    EXPECT_EQ(sys().users().size(), users);
    EXPECT_EQ(sys().accessLogs().size(), logs);
    EXPECT_EQ(sys().findZone("Z-D")->getOccupiedSpaces(), occupiedD);
    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);   // password hash restored
    const auto ahmed = app->auth().currentUser();
    EXPECT_EQ(ahmed->getPermit()->getQrCode(), qr);
    EXPECT_EQ(ahmed->getVehicles().front()->getLicensePlate(), "ABC 123");
    ASSERT_EQ(ahmed->getReservations().size(), 1u);
    EXPECT_EQ(ahmed->getReservations().front()->getSpace()->getSpaceId(), "Z-A-S03");
    EXPECT_EQ(app->enforcement().myFines().front()->getStatus(), Fine::kUnpaid);
    EXPECT_FALSE(app->simulation().scanEntry("G-A1", "RFID-1001", "RFID").ok);   // still inside zone D
    EXPECT_TRUE(app->simulation().scanExit("G-D1", "RFID-1001", "RFID").ok);
}

TEST_F(ErkenlyTest, CorruptDataFileIsReported) {
    app.reset();
    std::ofstream(dir / "users.json") << "{ not valid json";
    app = std::make_unique<ApplicationController>(std::make_unique<JsonDataStore>(dir.string()));
    EXPECT_THROW(app->start({}), std::runtime_error);
}
