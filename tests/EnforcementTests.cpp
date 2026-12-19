// Acceptance tests AT-36 .. AT-42 and AT-44 (violations, fines, payments, alerts).
#include "TestFixture.h"

#include "Fine.h"
#include "Notification.h"
#include "Payment.h"
#include "SecurityAlert.h"
#include "UniversityPermit.h"
#include "User.h"
#include "Vehicle.h"
#include "Violation.h"

#include <filesystem>

using namespace std::chrono;
using Outcome = PaymentGateway::SimulatedOutcome;

// AT-36 / FR-36: authorized security personnel record violations by plate.
TEST_F(ErkenlyTest, AT36_OnlySecurityRecordsViolations) {
    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);
    EXPECT_FALSE(app->enforcement().recordViolation("XYZ 789", "Unauthorized Zone", "", "Zone A", makeFile("p.png")).ok);
    loginOfficer();
    const auto before = sys().violations().size();
    EXPECT_TRUE(app->enforcement().recordViolation("xyz 789", "Unauthorized Zone", "", "Zone A", makeFile("p.png")).ok);
    EXPECT_EQ(sys().violations().size(), before + 1);
    EXPECT_EQ(sys().violations().back()->getPlateNumber(), "XYZ 789");
}

// AT-37 / FR-37: registered vehicles and owners are retrieved; unknown plates are not.
TEST_F(ErkenlyTest, AT37_LookupRegisteredVehicle) {
    const auto vehicle = app->enforcement().lookupVehicle("ABC 123");
    ASSERT_NE(vehicle, nullptr);
    EXPECT_EQ(vehicle->getMake(), "Toyota");
    EXPECT_EQ(vehicle->getOwner()->getFullName(), "Ahmed Hassan");
    EXPECT_EQ(app->enforcement().lookupVehicle("ZZZ 999"), nullptr);
}

// AT-38 / FR-38 and AT-39 / FR-39: category, location, evidence; fine calculated and Unpaid.
TEST_F(ErkenlyTest, AT38_AT39_ViolationDetailsAndFine) {
    loginOfficer();
    EXPECT_FALSE(app->enforcement().recordViolation("XYZ 789", "Unauthorized Zone", "d", "Zone A", "").ok);   // no photo
    ASSERT_TRUE(app->enforcement().recordViolation("XYZ 789", "Expired Permit", "Permit sticker expired",
                                                   "Zone B - Teaching Staff", makeFile("photo.jpg")).ok);
    const auto violation = sys().violations().back();
    EXPECT_EQ(violation->getViolationType(), "Expired Permit");
    EXPECT_EQ(violation->getLocation(), "Zone B - Teaching Staff");
    EXPECT_EQ(violation->getDescription(), "Permit sticker expired");
    EXPECT_TRUE(std::filesystem::exists(dir / violation->getEvidenceRef()));
    EXPECT_EQ(violation->getVehicle()->getLicensePlate(), "XYZ 789");

    const auto fine = violation->getFine();
    ASSERT_NE(fine, nullptr);
    EXPECT_DOUBLE_EQ(fine->getAmount(), 150.0);
    EXPECT_EQ(fine->getStatus(), Fine::kUnpaid);
    // Due 14 days after issue (allow for the microseconds between the two time stamps).
    EXPECT_NEAR(static_cast<double>(duration_cast<seconds>(fine->getDueDate() - fine->getIssueDate()).count()),
                14.0 * 24 * 3600, 2.0);
}

// AT-40 / FR-40: the owner is notified by SMS and on the portal.
TEST_F(ErkenlyTest, AT40_OwnerNotifiedBySmsAndPortal) {
    loginOfficer();
    ASSERT_TRUE(app->enforcement().recordViolation("XYZ 789", "No Permit", "", "Zone C", makeFile("p.png")).ok);
    const auto violationId = sys().violations().back()->getViolationId();
    const auto sara = sys().findUserByEmail("sara.nabil@cu.edu.eg");
    bool sms = false;
    bool portal = false;
    for (const auto& n : sara->getNotifications()) {
        if (n->getMessage().find(violationId) == std::string::npos) continue;
        sms = sms || n->getChannel() == Notification::kSms;
        portal = portal || n->getChannel() == Notification::kPortal;
    }
    EXPECT_TRUE(sms);
    EXPECT_TRUE(portal);
    EXPECT_EQ(sys().outbox().back().contact, sara->getPhone());
}

// AT-41 / FR-41: users see (and pay) only their own fines.
TEST_F(ErkenlyTest, AT41_UsersSeeOnlyTheirOwnFines) {
    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);
    const auto fines = app->enforcement().myFines();
    ASSERT_EQ(fines.size(), 1u);
    EXPECT_EQ(fines.front()->getFineId(), "FIN-0001");
    EXPECT_FALSE(fines.front()->getViolation()->getEvidenceRef().empty());

    ASSERT_TRUE(login("sara.nabil@cu.edu.eg", "Faculty@123").ok);
    EXPECT_TRUE(app->enforcement().myFines().empty());
    std::shared_ptr<Payment> payment;
    EXPECT_FALSE(app->enforcement().payFines({"FIN-0001"}, "Card", Outcome::Approve, payment).ok);
}

// AT-42 / FR-42: paying fines updates status, restores privileges and issues a receipt.
TEST_F(ErkenlyTest, AT42_PayFinesAndRestorePrivileges) {
    // A second fine for Ahmed so several can be paid together.
    loginOfficer();
    ASSERT_TRUE(app->enforcement().recordViolation("ABC 123", "No Permit", "", "Zone A", makeFile("p.png")).ok);

    // Both fines become overdue -> permit suspended.
    Clock::advance(hours(24 * 15));
    app->tick();
    const auto ahmed = sys().findUserByEmail("ahmed.hassan@cu.edu.eg");
    EXPECT_EQ(ahmed->getPermit()->getStatus(), Permit::kSuspended);

    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);
    std::vector<std::string> ids;
    for (const auto& fine : app->enforcement().myFines()) ids.push_back(fine->getFineId());
    ASSERT_EQ(ids.size(), 2u);

    std::shared_ptr<Payment> payment;
    EXPECT_FALSE(app->enforcement().payFines(ids, "Card", Outcome::Decline, payment).ok);   // declined
    for (const auto& fine : app->enforcement().myFines()) {
        EXPECT_FALSE(fine->isPaid());
        EXPECT_EQ(fine->getStatus(), Fine::kOverdue);   // PaymentFailed --retryPayment()--> Overdue (due date passed)
    }
    EXPECT_EQ(ahmed->getPermit()->getStatus(), Permit::kSuspended);

    ASSERT_TRUE(app->enforcement().payFines(ids, "Card", Outcome::Approve, payment).ok);
    EXPECT_DOUBLE_EQ(payment->getAmount(), 200.0 + 250.0);
    EXPECT_NE(payment->receiptText().find(payment->getPaymentId()), std::string::npos);
    for (const auto& fine : app->enforcement().myFines()) {
        EXPECT_TRUE(fine->isPaid());
        EXPECT_EQ(fine->getPayment(), payment);
    }
    EXPECT_EQ(ahmed->getPermit()->getStatus(), Permit::kActive);   // privileges restored
}

// UC-07 5a / AT-42: a declined payment leaves a fine that is not yet due Unpaid, and it can be paid again.
TEST_F(ErkenlyTest, UC07_DeclinedPaymentLeavesFineUnpaid) {
    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);
    std::shared_ptr<Payment> payment;
    EXPECT_FALSE(app->enforcement().payFines({"FIN-0001"}, "Card", Outcome::Decline, payment).ok);
    const auto fine = app->enforcement().myFines().front();
    EXPECT_EQ(fine->getStatus(), Fine::kUnpaid);
    EXPECT_EQ(fine->getPayment(), nullptr);
    ASSERT_TRUE(app->enforcement().payFines({"FIN-0001"}, "Card", Outcome::Approve, payment).ok);
    EXPECT_EQ(fine->getStatus(), Fine::kPaid);
}

// AT-44 / FR-44: escalation alerts for hazards, blacklisted / repeat offenders and unregistered vehicles.
TEST_F(ErkenlyTest, AT44_ViolationEscalationAlerts) {
    loginOfficer();
    const auto escalations = [this] { return alertCount(SecurityAlert::kViolationEscalation); };
    const auto unregistered = alertCount(SecurityAlert::kUnregisteredPlate);

    // Normal first violation of a registered, non-blacklisted car: no escalation.
    auto before = escalations();
    ASSERT_TRUE(app->enforcement().recordViolation("XYZ 789", "Unauthorized Zone", "", "Zone A", makeFile("1.png")).ok);
    EXPECT_EQ(escalations(), before);

    // (1) safety hazard
    ASSERT_TRUE(app->enforcement().recordViolation("STF 555", "Blocking Lane", "", "Fire lane", makeFile("2.png")).ok);
    EXPECT_EQ(escalations(), before + 1);

    // (2) blacklisted vehicle
    loginAdmin();
    ASSERT_TRUE(app->admin().setVehicleBlacklisted(sys().findVehicleByPlate("XYZ 789")->getVehicleId(), true).ok);
    loginOfficer();
    before = escalations();
    ASSERT_TRUE(app->enforcement().recordViolation("XYZ 789", "No Permit", "", "Zone A", makeFile("3.png")).ok);
    EXPECT_EQ(escalations(), before + 1);

    // (3) repeat offender: third violation of ABC 123 (the seed data has one)
    ASSERT_TRUE(app->enforcement().recordViolation("ABC 123", "No Permit", "", "Zone A", makeFile("4.png")).ok);
    before = escalations();
    ASSERT_TRUE(app->enforcement().recordViolation("ABC 123", "No Permit", "", "Zone A", makeFile("5.png")).ok);
    EXPECT_EQ(escalations(), before + 1);

    // (4) unregistered vehicle -> logged without a fine, alert for immobilization
    ASSERT_TRUE(app->enforcement().recordViolation("NEW 404", "Unauthorized Zone", "", "Zone A", makeFile("6.png")).ok);
    EXPECT_EQ(alertCount(SecurityAlert::kUnregisteredPlate), unregistered + 1);
    EXPECT_EQ(sys().violations().back()->getFine(), nullptr);
}
