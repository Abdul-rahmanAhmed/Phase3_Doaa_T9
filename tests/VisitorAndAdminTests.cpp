// Acceptance tests AT-31 .. AT-35 (visitors) and AT-45 / AT-46 (administration, reports).
#include "TestFixture.h"

#include "Administrator.h"
#include "Notification.h"
#include "ParkingSensor.h"
#include "ParkingZone.h"
#include "Report.h"
#include "UniversityPermit.h"
#include "User.h"
#include "Vehicle.h"
#include "Visitor.h"
#include "VisitorPermit.h"

using namespace std::chrono;

namespace {
VisitorDetails visitor(const std::string& id, const std::string& plate) {
    return {id, "Guest " + id, "0100000" + id.substr(id.size() - 4), plate, "Faculty of Engineering", "Meeting"};
}
} // namespace

// AT-31 / FR-31: online and at-gate requests both reach the visitor workflow.
TEST_F(ErkenlyTest, AT31_OnlineAndGateVisitorRequests) {
    const auto pending = app->visitors().pendingRequests().size();
    const auto from = Clock::now() + hours(1);
    ASSERT_TRUE(app->visitors().submitOnlineRequest(visitor("30001010000001", "VIS 1"), from, from + hours(2)).ok);
    EXPECT_FALSE(app->visitors().registerAtGate(visitor("30001010000002", "VIS 2"), from, from + hours(2)).ok);  // not an officer
    loginOfficer();
    ASSERT_TRUE(app->visitors().registerAtGate(visitor("30001010000002", "VIS 2"), from, from + hours(2)).ok);
    EXPECT_EQ(app->visitors().pendingRequests().size(), pending + 2);
}

// AT-32 / FR-32: the administrator enters the visitor's details (all mandatory fields).
TEST_F(ErkenlyTest, AT32_AdministratorEntersVisitorDetails) {
    loginAdmin();
    const auto from = Clock::now() + hours(1);
    std::shared_ptr<VisitorPermit> pass;
    VisitorDetails incomplete = visitor("30001010000003", "VIS 3");
    incomplete.hostDepartment.clear();
    EXPECT_FALSE(app->visitors().registerAndIssue(incomplete, from, from + hours(2), "Z-V", pass).ok);   // UC-08 2a

    ASSERT_TRUE(app->visitors().registerAndIssue(visitor("30001010000003", "VIS 3"), from, from + hours(2), "Z-V", pass).ok);
    const auto saved = sys().findVisitor("30001010000003");
    ASSERT_NE(saved, nullptr);
    EXPECT_EQ(saved->getFullName(), "Guest 30001010000003");
    EXPECT_EQ(saved->getPlateNumber(), "VIS 3");
    EXPECT_EQ(saved->getHostDepartment(), "Faculty of Engineering");
    EXPECT_EQ(pass->getValidFrom(), from);
    EXPECT_EQ(pass->getValidTo(), from + hours(2));
}

// AT-33 / FR-33: visitor access and capacity are checked before issuing.
TEST_F(ErkenlyTest, AT33_VisitorZoneAvailabilityChecked) {
    loginAdmin();
    const auto from = Clock::now() + hours(1);
    std::shared_ptr<VisitorPermit> pass;
    EXPECT_FALSE(app->visitors().registerAndIssue(visitor("30001010000010", "V 10"), from, from + hours(2), "Z-A", pass).ok);
    for (int i = 0; i < 6; ++i)   // Zone V has 6 spaces
        ASSERT_TRUE(app->visitors().registerAndIssue(visitor("3000101000002" + std::to_string(i), "V 2" + std::to_string(i)),
                                                     from, from + hours(2), "Z-V", pass).ok);
    const OpResult full =
        app->visitors().registerAndIssue(visitor("30001010000030", "V 30"), from, from + hours(2), "Z-V", pass);
    EXPECT_FALSE(full.ok);
    EXPECT_NE(full.message.find("capacity"), std::string::npos);
    EXPECT_EQ(sys().findVisitor("30001010000030"), nullptr);   // nothing issued
}

// AT-34 / FR-34: unique temporary QR containing the access period, valid only in that period.
TEST_F(ErkenlyTest, AT34_TemporaryQrWithAccessPeriod) {
    loginAdmin();
    const auto from = Clock::now() + hours(1);
    const auto to = from + hours(3);
    std::shared_ptr<VisitorPermit> pass;
    ASSERT_TRUE(app->visitors().issuePass("VP-0001", "Z-V", pass).ok);   // the seeded online request
    std::shared_ptr<VisitorPermit> second;
    ASSERT_TRUE(app->visitors().registerAndIssue(visitor("30001010000040", "V 40"), from, to, "Z-V", second).ok);

    EXPECT_NE(pass->getQrCode(), second->getQrCode());
    const std::string& qr = second->getQrCode();
    EXPECT_NE(qr.find("VISITOR|" + second->getPermitId()), std::string::npos);
    EXPECT_NE(qr.find(std::to_string(Clock::toEpochSeconds(from))), std::string::npos);
    EXPECT_NE(qr.find(std::to_string(Clock::toEpochSeconds(to))), std::string::npos);
    EXPECT_EQ(sys().findPermitByQr(qr), second);

    EXPECT_FALSE(app->simulation().scanEntry("G-V1", qr, "QR").ok);   // too early
    Clock::advance(hours(2));
    EXPECT_FALSE(app->simulation().scanEntry("G-A1", qr, "QR").ok);   // wrong zone
    EXPECT_TRUE(app->simulation().scanEntry("G-V1", qr, "QR").ok);    // inside its period
    EXPECT_TRUE(app->simulation().scanExit("G-V1", qr, "QR").ok);
    Clock::advance(hours(3));
    EXPECT_FALSE(app->simulation().scanEntry("G-V1", qr, "QR").ok);   // expired
}

// AT-35 / FR-35: the visitor is notified when the pass is issued.
TEST_F(ErkenlyTest, AT35_VisitorNotifiedWithPass) {
    loginAdmin();
    std::shared_ptr<VisitorPermit> pass;
    ASSERT_TRUE(app->visitors().issuePass("VP-0001", "Z-V", pass).ok);
    const auto& entry = sys().outbox().back();
    EXPECT_EQ(entry.contact, "01112223334");
    EXPECT_EQ(entry.notification->getChannel(), "SMS");
    EXPECT_NE(entry.notification->getMessage().find(pass->getQrCode()), std::string::npos);
    // The visitor can display the pass without an account.
    const auto passes = app->visitors().lookupPasses("29801011234567", "01112223334");
    ASSERT_EQ(passes.size(), 1u);
    EXPECT_EQ(passes.front()->getStatus(), Permit::kActive);
    EXPECT_TRUE(app->visitors().lookupPasses("29801011234567", "wrong").empty());
}

// AT-45 / FR-45: administrators manage accounts, vehicles, permits and authorization.
TEST_F(ErkenlyTest, AT45_AdministratorManagesAccountsAndPermits) {
    loginAdmin();
    const auto mariam = sys().findUserByEmail("mariam.adel@cu.edu.eg");
    ASSERT_TRUE(app->admin().setUserStatus(mariam->getUserId(), User::kSuspended).ok);
    EXPECT_FALSE(login("mariam.adel@cu.edu.eg", "Student@123").ok);
    loginAdmin();
    ASSERT_TRUE(app->admin().setUserStatus(mariam->getUserId(), User::kActive).ok);
    EXPECT_TRUE(login("mariam.adel@cu.edu.eg", "Student@123").ok);

    loginAdmin();
    const auto admin = app->auth().currentUser();
    EXPECT_FALSE(app->admin().setUserStatus(admin->getUserId(), User::kDeactivated).ok);   // cannot lock yourself out

    const auto permit = sys().findPermit("UP-0001");
    ASSERT_TRUE(app->admin().managePermit("UP-0001", Administrator::kRevoke).ok);
    EXPECT_EQ(permit->getStatus(), Permit::kRevoked);
    ASSERT_TRUE(app->admin().managePermit("UP-0001", Administrator::kReactivate).ok);
    EXPECT_EQ(permit->getStatus(), Permit::kActive);
    const auto oldExpiry = permit->getExpiryDate();
    Clock::advance(hours(24));
    ASSERT_TRUE(app->admin().managePermit("UP-0001", Administrator::kRenew).ok);
    EXPECT_GT(permit->getExpiryDate(), oldExpiry);

    const auto vehicle = sys().findVehicleByPlate("ABC 123");
    ASSERT_TRUE(app->admin().setVehicleBlacklisted(vehicle->getVehicleId(), true).ok);
    EXPECT_EQ(vehicle->getRegistrationStatus(), Vehicle::kBlacklisted);
}

// AT-46 / FR-46: zones, capacity and access rules; usage / violation / peak reports.
TEST_F(ErkenlyTest, AT46_ZonesAndReports) {
    loginAdmin();
    ASSERT_TRUE(app->admin().saveZone("Z-A", "Zone A - Student Main Lot", 14, {"Student", "Staff"}, true).ok);
    const auto zone = sys().findZone("Z-A");
    EXPECT_EQ(zone->getCapacity(), 14);
    EXPECT_EQ(zone->getSpaces().size(), 14u);
    EXPECT_NE(sys().sensorForSpace("Z-A-S14"), nullptr);   // new spaces get sensors
    EXPECT_TRUE(sys().findUserByEmail("hany.mostafa@cu.edu.eg")->isAuthorizedForZone(*zone));
    EXPECT_FALSE(app->admin().saveZone("Z-D", "Zone D", 3, {"Student"}, false).ok);   // 8 cars parked there

    ASSERT_TRUE(app->admin().addZone("Z-E", "Zone E - New Lot", 5, {"Student"}, false, 30.0255, 31.2060).ok);
    EXPECT_NE(sys().findGate("G-E1"), nullptr);

    const auto start = Clock::now() - hours(24 * 7);
    const auto end = Clock::now();
    for (const auto& type : {Report::kUsage, Report::kViolations, Report::kPeakDemand}) {
        std::shared_ptr<Report> report;
        ASSERT_TRUE(app->reports().generate(type, start, end, report).ok);
        EXPECT_EQ(report->getReportType(), type);
        EXPECT_FALSE(report->getContent().empty());
    }
    std::shared_ptr<Report> usage;
    app->reports().generate(Report::kUsage, start, end, usage);
    EXPECT_NE(usage->getContent().find("Entries granted      : 6"), std::string::npos);   // 3 days x 2 entries

    // University management (UR-MG-01 / 02).
    app->auth().logout();
    ASSERT_TRUE(app->auth().managerLogin("MGR-001", "Manager@123").ok);
    std::vector<std::shared_ptr<Report>> reports;
    ASSERT_TRUE(app->reports().managerReports(start, end, reports).ok);
    EXPECT_EQ(reports.size(), 3u);
    std::string peak;
    ASSERT_TRUE(app->reports().peakDemand(start, end, peak).ok);
    EXPECT_EQ(peak.rfind("Peak demand:", 0), 0u);
}
