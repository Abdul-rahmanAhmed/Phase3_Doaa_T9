// Acceptance tests AT-16 .. AT-20 and AT-43 (gate verification, SD-01).
#include "TestFixture.h"

#include "AccessLog.h"
#include "Administrator.h"
#include "GateBarrier.h"
#include "PermitVerifier.h"
#include "ParkingZone.h"
#include "SecurityAlert.h"
#include "SecurityPersonnel.h"
#include "UniversityPermit.h"
#include "User.h"

using namespace std::chrono;

namespace {
std::string qrOf(ParkingSystem& system, const std::string& email) {
    return system.findUserByEmail(email)->getPermit()->getQrCode();
}
} // namespace

// AT-16 / FR-16: security can verify by RFID card or by QR code.
TEST_F(ErkenlyTest, AT16_VerifyByRfidOrQr) {
    loginOfficer();
    std::shared_ptr<Permit> byCard;
    std::shared_ptr<Permit> byQr;
    EXPECT_TRUE(app->enforcement().scanPermit("RFID-1001", "RFID", byCard).ok);
    EXPECT_TRUE(app->enforcement().scanPermit(qrOf(sys(), "ahmed.hassan@cu.edu.eg"), "QR", byQr).ok);
    ASSERT_NE(byCard, nullptr);
    ASSERT_NE(byQr, nullptr);
    EXPECT_TRUE(byCard->isValid());
    // A non-officer cannot use the verification function.
    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);
    std::shared_ptr<Permit> none;
    EXPECT_FALSE(app->enforcement().scanPermit("RFID-1001", "RFID", none).ok);
}

// AT-17 / FR-17: both methods retrieve the same permit record.
TEST_F(ErkenlyTest, AT17_RfidAndQrReturnSamePermit) {
    loginOfficer();
    std::shared_ptr<Permit> byCard;
    std::shared_ptr<Permit> byQr;
    app->enforcement().scanPermit("RFID-2001", "RFID", byCard);
    app->enforcement().scanPermit(qrOf(sys(), "sara.nabil@cu.edu.eg"), "QR", byQr);
    ASSERT_NE(byCard, nullptr);
    EXPECT_EQ(byCard, byQr);
    EXPECT_EQ(byCard->getPermitId(), "UP-0002");
}

// AT-18 / FR-18: only valid permits open the gate (not expired, not revoked).
TEST_F(ErkenlyTest, AT18_GateChecksPermitValidity) {
    EXPECT_TRUE(app->simulation().scanEntry("G-A1", "RFID-1001", "RFID").ok);   // valid

    loginAdmin();
    ASSERT_TRUE(app->admin().managePermit("UP-0002", Administrator::kRevoke).ok);
    const auto revoked = app->simulation().scanEntry("G-B1", "RFID-2001", "RFID");
    EXPECT_FALSE(revoked.ok);
    EXPECT_NE(revoked.message.find("revoked"), std::string::npos);
    EXPECT_EQ(sys().findGate("G-B1")->getGateStatus(), GateBarrier::kClosed);   // gate not opened

    ASSERT_TRUE(app->admin().managePermit("UP-0002", Administrator::kReactivate).ok);
    Clock::advance(hours(24 * 366));                                             // past the expiry date
    const auto expired = app->simulation().scanEntry("G-B1", "RFID-2001", "RFID");
    EXPECT_FALSE(expired.ok);
    EXPECT_NE(expired.message.find("expired"), std::string::npos);
}

// AT-19 / FR-19: zone access follows the categories configured by the administrator.
TEST_F(ErkenlyTest, AT19_CategoryAccessRules) {
    EXPECT_FALSE(app->simulation().scanEntry("G-B1", "RFID-1001", "RFID").ok);   // student -> faculty zone
    EXPECT_TRUE(app->simulation().scanEntry("G-A1", "RFID-1001", "RFID").ok);    // student -> student zone

    loginAdmin();   // the administrator opens Zone C to students
    ASSERT_TRUE(app->admin().saveZone("Z-C", "Zone C - Staff Lot", 8, {"Staff", "Student"}, false).ok);
    ASSERT_TRUE(app->simulation().scanExit("G-A1", "RFID-1001", "RFID").ok);
    EXPECT_TRUE(app->simulation().scanEntry("G-C1", "RFID-1001", "RFID").ok);
}

// AT-20 / FR-20: entry and exit are logged and update occupancy.
TEST_F(ErkenlyTest, AT20_EntryAndExitUpdateOccupancy) {
    const auto zone = sys().findZone("Z-A");
    const int occupied = zone->getOccupiedSpaces();
    const int available = zone->getAvailableSpaces();
    const auto logs = sys().accessLogs().size();

    ASSERT_TRUE(app->simulation().scanEntry("G-A1", "RFID-1001", "RFID").ok);
    EXPECT_EQ(zone->getOccupiedSpaces(), occupied + 1);
    EXPECT_EQ(zone->getAvailableSpaces(), available - 1);
    EXPECT_EQ(sys().accessLogs().back().getEventType(), AccessLog::kEntry);

    EXPECT_FALSE(app->simulation().scanEntry("G-A1", "RFID-1001", "RFID").ok);   // anti-passback

    ASSERT_TRUE(app->simulation().scanExit("G-A1", "RFID-1001", "RFID").ok);
    EXPECT_EQ(zone->getOccupiedSpaces(), occupied);
    EXPECT_EQ(zone->getAvailableSpaces(), available);
    EXPECT_EQ(sys().accessLogs().back().getEventType(), AccessLog::kExit);
    EXPECT_EQ(sys().accessLogs().size(), logs + 3);   // entry, denied re-entry, exit
}

// AT-43 / FR-43: repeated failures and expired/revoked permits raise security alerts.
TEST_F(ErkenlyTest, AT43_SecurityAlertsForFailedVerification) {
    const auto unauthorized = alertCount(SecurityAlert::kUnauthorizedAccess);
    EXPECT_FALSE(app->simulation().scanEntry("G-C1", "RFID-9999", "RFID").ok);
    EXPECT_FALSE(app->simulation().scanEntry("G-C1", "RFID-9999", "RFID").ok);
    EXPECT_EQ(alertCount(SecurityAlert::kUnauthorizedAccess), unauthorized);
    EXPECT_FALSE(app->simulation().scanEntry("G-C1", "RFID-9999", "RFID").ok);   // third consecutive failure
    EXPECT_EQ(alertCount(SecurityAlert::kUnauthorizedAccess), unauthorized + 1);

    loginAdmin();
    ASSERT_TRUE(app->admin().managePermit("UP-0001", Administrator::kRevoke).ok);
    const auto invalidUse = alertCount(SecurityAlert::kInvalidPermitUse);
    EXPECT_FALSE(app->simulation().scanEntry("G-A1", "RFID-1001", "RFID").ok);
    EXPECT_EQ(alertCount(SecurityAlert::kInvalidPermitUse), invalidUse + 1);

    // Alerts reach the security officers.
    const auto officer = app->system().securityPersonnel().front();
    EXPECT_EQ(officer->getAlerts().back()->getAlertType(), SecurityAlert::kInvalidPermitUse);
}

// An empty credential is refused without logging a denial or counting a failed attempt.
TEST_F(ErkenlyTest, EmptyCredentialIsNotScanned) {
    const auto logs = sys().accessLogs().size();
    const int failed = sys().findGate("G-C1")->getVerifier().getFailedAttempts();
    EXPECT_FALSE(app->simulation().scanEntry("G-C1", "   ", "RFID").ok);
    EXPECT_FALSE(app->simulation().scanExit("G-C1", "", "QR").ok);
    EXPECT_EQ(sys().accessLogs().size(), logs);
    EXPECT_EQ(sys().findGate("G-C1")->getVerifier().getFailedAttempts(), failed);
}

// A forged or altered QR code is rejected by its signature.
TEST_F(ErkenlyTest, ForgedQrCodeRejected) {
    std::string qr = qrOf(sys(), "ahmed.hassan@cu.edu.eg");
    EXPECT_TRUE(Permit::hasValidQrSignature(qr));
    qr[qr.size() - 1] = qr[qr.size() - 1] == 'a' ? 'b' : 'a';
    EXPECT_FALSE(Permit::hasValidQrSignature(qr));
    EXPECT_FALSE(app->simulation().scanEntry("G-A1", qr, "QR").ok);
}
