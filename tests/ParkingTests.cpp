// Acceptance tests AT-21 .. AT-30 (availability, map, navigation, reservations).
#include "TestFixture.h"

#include "ParkingSensor.h"
#include "ParkingSpace.h"
#include "ParkingZone.h"
#include "Reservation.h"
#include "UniversityPermit.h"
#include "User.h"

#include <algorithm>

using namespace std::chrono;

namespace {
std::vector<std::string> zoneIds(const std::vector<std::shared_ptr<ParkingZone>>& zones) {
    std::vector<std::string> ids;
    for (const auto& zone : zones) ids.push_back(zone->getZoneId());
    std::sort(ids.begin(), ids.end());
    return ids;
}

std::shared_ptr<ParkingSensor> freeSensor(ParkingSystem& system, const std::string& zoneId) {
    for (const auto& space : system.findZone(zoneId)->getSpaces())
        if (space->getStatus() == ParkingSpace::kFree) return system.sensorForSpace(space->getSpaceId());
    return nullptr;
}
} // namespace

// AT-21 / FR-21: available / occupied counts follow the sensor readings.
TEST_F(ErkenlyTest, AT21_SensorReadingsUpdateAvailability) {
    const auto zone = sys().findZone("Z-A");
    const int occupied = zone->getOccupiedSpaces();
    const auto sensor = freeSensor(sys(), "Z-A");
    ASSERT_NE(sensor, nullptr);
    ASSERT_TRUE(app->simulation().setVehiclePresent(sensor->getSensorId(), true).ok);
    EXPECT_EQ(zone->getOccupiedSpaces(), occupied + 1);
    EXPECT_EQ(zone->getAvailableSpaces(), zone->getCapacity() - (occupied + 1) - zone->getReservedSpaces());
    ASSERT_TRUE(app->simulation().setVehiclePresent(sensor->getSensorId(), false).ok);
    EXPECT_EQ(zone->getOccupiedSpaces(), occupied);
}

// AT-22 / FR-22: an offline sensor feed keeps the last known values and is flagged as delayed.
TEST_F(ErkenlyTest, AT22_OfflineSensorShowsDelayedStatus) {
    const auto zone = sys().findZone("Z-A");
    const auto sensor = freeSensor(sys(), "Z-A");
    EXPECT_FALSE(sys().isZoneFeedDelayed(*zone));
    ASSERT_TRUE(app->simulation().setSensorOnline(sensor->getSensorId(), false).ok);
    EXPECT_TRUE(sys().isZoneFeedDelayed(*zone));

    const int lastKnown = zone->getOccupiedSpaces();
    app->simulation().setVehiclePresent(sensor->getSensorId(), true);   // not delivered while offline
    EXPECT_EQ(zone->getOccupiedSpaces(), lastKnown);

    ASSERT_TRUE(app->simulation().setSensorOnline(sensor->getSensorId(), true).ok);   // feed returns and resyncs
    EXPECT_FALSE(sys().isZoneFeedDelayed(*zone));
    EXPECT_EQ(zone->getOccupiedSpaces(), lastKnown + 1);
}

// AT-23 / FR-23: zones are listed according to the user's permit category.
TEST_F(ErkenlyTest, AT23_ZonesListedByCategory) {
    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);
    EXPECT_EQ(zoneIds(app->parking().authorizedZones()), (std::vector<std::string>{"Z-A", "Z-D"}));
    ASSERT_TRUE(login("sara.nabil@cu.edu.eg", "Faculty@123").ok);
    EXPECT_EQ(zoneIds(app->parking().authorizedZones()), (std::vector<std::string>{"Z-B", "Z-D"}));
    ASSERT_TRUE(login("hany.mostafa@cu.edu.eg", "Staff@123").ok);
    EXPECT_EQ(zoneIds(app->parking().authorizedZones()), (std::vector<std::string>{"Z-C", "Z-D"}));
    EXPECT_EQ(app->parking().mapZones().size(), sys().zones().size());   // the map still shows every zone
}

// AT-24 / FR-24: navigation only to authorized zones.
TEST_F(ErkenlyTest, AT24_NavigationOnlyToAuthorizedZones) {
    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);
    std::string route;
    EXPECT_TRUE(app->parking().navigate("Z-A", "Main Gate", route).ok);
    EXPECT_NE(route.find("Zone A"), std::string::npos);
    EXPECT_TRUE(app->parking().navigate("Z-D", "Central Library", route).ok);
    EXPECT_FALSE(app->parking().navigate("Z-B", "Main Gate", route).ok);
    EXPECT_TRUE(route.empty());
}

// AT-25 / FR-25: the teaching-staff zone is restricted to verified faculty.
TEST_F(ErkenlyTest, AT25_StaffZoneOnlyForVerifiedTeachingStaff) {
    const auto zoneB = sys().findZone("Z-B");
    const auto sara = sys().findUserByEmail("sara.nabil@cu.edu.eg");
    EXPECT_TRUE(sara->isAuthorizedForZone(*zoneB));
    EXPECT_FALSE(sys().findUserByEmail("ahmed.hassan@cu.edu.eg")->isAuthorizedForZone(*zoneB));
    EXPECT_FALSE(sys().findUserByEmail("hany.mostafa@cu.edu.eg")->isAuthorizedForZone(*zoneB));

    // An unverified faculty account is not authorized.
    ASSERT_TRUE(app->auth().registerAccount("F1002", "youssef.ali@cu.edu.eg", "", "Pass1234", "Pass1234", "Faculty").ok);
    EXPECT_FALSE(sys().findUserByEmail("youssef.ali@cu.edu.eg")->isAuthorizedForZone(*zoneB));

    EXPECT_TRUE(app->simulation().scanEntry("G-B1", "RFID-2001", "RFID").ok);
    EXPECT_FALSE(app->simulation().scanEntry("G-B1", "RFID-1001", "RFID").ok);
}

// AT-26 / FR-26: reservations only where the university enabled them.
TEST_F(ErkenlyTest, AT26_ReservationsOnlyWhenEnabled) {
    const auto start = Clock::now() + hours(1);
    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);
    EXPECT_FALSE(app->parking().reserve("Z-D", "", start, start + hours(2)).ok);   // disabled

    loginAdmin();
    ASSERT_TRUE(app->admin().saveZone("Z-D", "Zone D - Overflow Lot", 10, {"Student", "Staff", "Faculty"}, true).ok);
    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);
    EXPECT_TRUE(app->parking().reserve("Z-D", "", start, start + hours(2)).ok);
}

// AT-27 / FR-27: permit, overdue fines and availability are checked first.
TEST_F(ErkenlyTest, AT27_ReservationPreconditions) {
    const auto start = Clock::now() + hours(1);
    // (1) active permit, no overdue fine, free space -> confirmed
    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);
    EXPECT_TRUE(app->parking().reserve("Z-A", "Z-A-S03", start, start + hours(1)).ok);
    // (2) no permit -> rejected
    ASSERT_TRUE(login("mariam.adel@cu.edu.eg", "Student@123").ok);
    EXPECT_FALSE(app->parking().reserve("Z-A", "Z-A-S04", start, start + hours(1)).ok);
    // (4) unavailable (occupied) space -> rejected
    ASSERT_TRUE(login("sara.nabil@cu.edu.eg", "Faculty@123").ok);
    sys().sensorForSpace("Z-B-S05")->simulateVehiclePresence(true);
    sys().sensorForSpace("Z-B-S05")->sendReading();
    EXPECT_FALSE(app->parking().reserve("Z-B", "Z-B-S05", start, start + hours(1)).ok);
    // (3) unpaid OVERDUE fine -> rejected (Ahmed's fine is due in 13 days)
    Clock::advance(hours(24 * 15));
    app->tick();
    const auto ahmed = sys().findUserByEmail("ahmed.hassan@cu.edu.eg");
    EXPECT_TRUE(sys().hasOverdueFines(*ahmed));
    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);
    const auto later = Clock::now() + hours(1);
    EXPECT_FALSE(app->parking().reserve("Z-A", "Z-A-S04", later, later + hours(1)).ok);
}

// AT-28 / FR-28: no two reservations of one space in overlapping periods.
TEST_F(ErkenlyTest, AT28_NoOverlappingReservations) {
    givePermit("mariam.adel@cu.edu.eg", "Student@123", "MRM 200");
    const auto t = Clock::now() + hours(2);
    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);
    ASSERT_TRUE(app->parking().reserve("Z-A", "Z-A-S01", t, t + hours(1)).ok);                 // 10:00-11:00
    ASSERT_TRUE(login("mariam.adel@cu.edu.eg", "Student@123").ok);
    EXPECT_FALSE(app->parking().reserve("Z-A", "Z-A-S01", t + minutes(30), t + minutes(90)).ok);   // 10:30-11:30
    EXPECT_TRUE(app->parking().reserve("Z-A", "Z-A-S01", t + hours(1), t + hours(2)).ok);          // 11:00-12:00
}

// AT-29 / FR-29: confirmation code and availability update.
TEST_F(ErkenlyTest, AT29_ReservationCodeAndAvailability) {
    const auto zone = sys().findZone("Z-A");
    const int available = zone->getAvailableSpaces();
    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);
    const auto start = Clock::now() + hours(1);
    ASSERT_TRUE(app->parking().reserve("Z-A", "Z-A-S02", start, start + hours(2)).ok);
    const auto reservation = app->parking().myReservations().back();
    EXPECT_EQ(reservation->getReservationId().rfind("RSV-", 0), 0u);
    EXPECT_EQ(reservation->getStatus(), Reservation::kReserved);
    EXPECT_EQ(sys().findSpace("Z-A-S02")->getStatus(), ParkingSpace::kReserved);
    EXPECT_EQ(zone->getAvailableSpaces(), available - 1);
}

// AT-30 / FR-30: a no-show is released after the grace period; an arrival activates it.
TEST_F(ErkenlyTest, AT30_NoShowReleasedAfterGracePeriod) {
    const auto zone = sys().findZone("Z-A");
    const int available = zone->getAvailableSpaces();
    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);
    const auto start = Clock::now() + minutes(30);
    ASSERT_TRUE(app->parking().reserve("Z-A", "Z-A-S02", start, start + hours(2)).ok);
    const auto reservation = app->parking().myReservations().back();

    Clock::advance(minutes(30 + 19));   // still inside the 20-minute grace period
    app->tick();
    EXPECT_EQ(reservation->getStatus(), Reservation::kReserved);
    Clock::advance(minutes(2));         // grace period over
    app->tick();
    EXPECT_EQ(reservation->getStatus(), Reservation::kExpired);
    EXPECT_EQ(sys().findSpace("Z-A-S02")->getStatus(), ParkingSpace::kFree);
    EXPECT_EQ(zone->getAvailableSpaces(), available);
}

// UC-05 state diagram: arriving in time activates the reservation, leaving completes it.
TEST_F(ErkenlyTest, UC05_ArrivalActivatesAndExitCompletesReservation) {
    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);
    const auto start = Clock::now() + minutes(30);
    ASSERT_TRUE(app->parking().reserve("Z-A", "Z-A-S05", start, start + hours(2)).ok);
    const auto reservation = app->parking().myReservations().back();
    Clock::advance(minutes(35));
    ASSERT_TRUE(app->simulation().scanEntry("G-A1", "RFID-1001", "RFID").ok);
    EXPECT_EQ(reservation->getStatus(), Reservation::kActive);
    EXPECT_EQ(sys().findSpace("Z-A-S05")->getStatus(), ParkingSpace::kOccupied);   // got the reserved space
    ASSERT_TRUE(app->simulation().scanExit("G-A1", "RFID-1001", "RFID").ok);
    EXPECT_EQ(reservation->getStatus(), Reservation::kCompleted);
    EXPECT_EQ(sys().findSpace("Z-A-S05")->getStatus(), ParkingSpace::kFree);
}
