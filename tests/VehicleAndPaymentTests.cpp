// Acceptance tests AT-07 .. AT-15 (vehicle registration, fees, approval, permits).
#include "TestFixture.h"

#include "Payment.h"
#include "PaymentGateway.h"
#include "UniversityPermit.h"
#include "User.h"
#include "Vehicle.h"
#include "VehicleRegistrationRequest.h"

#include <filesystem>

using Outcome = PaymentGateway::SimulatedOutcome;

// AT-07 / FR-07: submit plate, make, model, colour and the license document.
TEST_F(ErkenlyTest, AT07_SubmitVehicleRegistrationRequest) {
    ASSERT_TRUE(login("mariam.adel@cu.edu.eg", "Student@123").ok);
    ASSERT_TRUE(app->vehicles().startRegistration("MRM 100", "Hyundai", "Accent", "Blue", makeFile("license.pdf")).ok);
    ASSERT_TRUE(app->vehicles().payDraftFee("Fawry", Outcome::Approve).ok);

    const auto requests = app->vehicles().myRequests();
    ASSERT_EQ(requests.size(), 1u);
    const auto& request = requests.front();
    EXPECT_EQ(request->getStatus(), VehicleRegistrationRequest::kPendingReview);
    EXPECT_EQ(request->getPlateNumber(), "MRM 100");
    EXPECT_TRUE(std::filesystem::exists(dir / request->getLicenseDocRef()));   // document stored
    const auto vehicle = request->getVehicle();
    EXPECT_EQ(vehicle->getMake(), "Hyundai");
    EXPECT_EQ(vehicle->getModel(), "Accent");
    EXPECT_EQ(vehicle->getColor(), "Blue");
    EXPECT_EQ(vehicle->getRegistrationStatus(), Vehicle::kPendingApproval);
}

// UC-02 2a: only PDF/JPG/PNG up to 5 MB are accepted.
TEST_F(ErkenlyTest, UC02_DocumentTypeAndSizeAreValidated) {
    ASSERT_TRUE(login("mariam.adel@cu.edu.eg", "Student@123").ok);
    EXPECT_FALSE(app->vehicles().startRegistration("MRM 100", "A", "B", "C", makeFile("license.txt")).ok);
    EXPECT_FALSE(app->vehicles().startRegistration("MRM 100", "A", "B", "C", makeFile("big.pdf", 5 * 1024 * 1024 + 1)).ok);
    EXPECT_TRUE(app->vehicles().startRegistration("MRM 100", "A", "B", "C", makeFile("ok.png")).ok);
}

// AT-08 / FR-08: a plate already registered is rejected (in any spelling).
TEST_F(ErkenlyTest, AT08_DuplicatePlateRejected) {
    ASSERT_TRUE(login("mariam.adel@cu.edu.eg", "Student@123").ok);
    const auto vehiclesBefore = sys().vehicles().size();
    const OpResult result = app->vehicles().startRegistration("abc  123", "Toyota", "Yaris", "Red", makeFile("l.pdf"));
    EXPECT_FALSE(result.ok);
    EXPECT_NE(result.message.find("already registered"), std::string::npos);
    EXPECT_EQ(sys().vehicles().size(), vehiclesBefore);
    EXPECT_EQ(sys().findVehicleByPlate("ABC 123")->getOwner()->getEmail(), "ahmed.hassan@cu.edu.eg");
}

// AT-09 / FR-09: vehicle limit per category (Student 1, Faculty 3).
TEST_F(ErkenlyTest, AT09_VehicleLimitPerCategory) {
    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);   // already has 1 of 1
    EXPECT_FALSE(app->vehicles().startRegistration("NEW 111", "Kia", "Picanto", "Grey", makeFile("a.pdf")).ok);
    ASSERT_TRUE(login("sara.nabil@cu.edu.eg", "Faculty@123").ok);     // has 1 of 3
    EXPECT_TRUE(app->vehicles().startRegistration("NEW 222", "Kia", "Sportage", "Grey", makeFile("b.pdf")).ok);
}

// AT-10 / FR-10: fee depends on the user's category.
TEST_F(ErkenlyTest, AT10_FeeCalculatedByCategory) {
    ASSERT_TRUE(login("mariam.adel@cu.edu.eg", "Student@123").ok);
    ASSERT_TRUE(app->vehicles().startRegistration("FEE 1", "A", "B", "C", makeFile("1.pdf")).ok);
    EXPECT_DOUBLE_EQ(app->vehicles().draft()->getFeeAmount(), 300.0);
    ASSERT_TRUE(login("sara.nabil@cu.edu.eg", "Faculty@123").ok);
    ASSERT_TRUE(app->vehicles().startRegistration("FEE 2", "A", "B", "C", makeFile("2.pdf")).ok);
    EXPECT_DOUBLE_EQ(app->vehicles().draft()->getFeeAmount(), 200.0);
    ASSERT_TRUE(login("hany.mostafa@cu.edu.eg", "Staff@123").ok);
    ASSERT_TRUE(app->vehicles().startRegistration("FEE 3", "A", "B", "C", makeFile("3.pdf")).ok);
    EXPECT_DOUBLE_EQ(app->vehicles().draft()->getFeeAmount(), 250.0);
}

// AT-11 / FR-11: successful online payment marks the fee paid.
TEST_F(ErkenlyTest, AT11_PayRegistrationFeeOnline) {
    ASSERT_TRUE(login("mariam.adel@cu.edu.eg", "Student@123").ok);
    ASSERT_TRUE(app->vehicles().startRegistration("PAY 1", "A", "B", "C", makeFile("p.pdf")).ok);
    const auto request = app->vehicles().draft();
    ASSERT_TRUE(app->vehicles().payDraftFee("Credit Card", Outcome::Approve).ok);
    ASSERT_NE(request->getPayment(), nullptr);
    EXPECT_EQ(request->getPayment()->getStatus(), Payment::kPaid);
    EXPECT_FALSE(request->getPayment()->getTransactionRef().empty());
    EXPECT_NE(sys().findPayment(request->getPayment()->getPaymentId()), nullptr);   // transaction recorded
}

// AT-12 / FR-12: after a gateway timeout the status is verified before another attempt.
TEST_F(ErkenlyTest, AT12_TimeoutIsVerifiedBeforeRetrying) {
    PaymentGateway gateway("test gateway");

    gateway.setSimulatedOutcome(Outcome::TimeoutButCharged);   // original charge succeeded
    Payment charged("P-1", Payment::kRegistrationFee, 300.0, "Card");
    charged.setGateway(&gateway);
    EXPECT_TRUE(charged.process());
    EXPECT_EQ(charged.getAttempts(), 1);         // no second attempt ...
    EXPECT_EQ(gateway.chargedCount(), 1);        // ... so no duplicate charge

    gateway.setSimulatedOutcome(Outcome::TimeoutNotCharged);   // original failed -> retry allowed
    Payment retried("P-2", Payment::kRegistrationFee, 300.0, "Card");
    retried.setGateway(&gateway);
    EXPECT_TRUE(retried.process());
    EXPECT_EQ(retried.getAttempts(), 2);
    EXPECT_EQ(gateway.chargedCount(), 2);

    gateway.setSimulatedOutcome(Outcome::Unavailable);         // never treated as paid
    Payment failed("P-3", Payment::kRegistrationFee, 300.0, "Card");
    failed.setGateway(&gateway);
    EXPECT_FALSE(failed.process());
    EXPECT_EQ(failed.getStatus(), Payment::kFailed);
    EXPECT_EQ(failed.getAttempts(), 3);   // loop [retries < 3]
}

// UC-02 4a / UC-03 4a: a declined payment saves nothing; the user may retry.
TEST_F(ErkenlyTest, UC02_FailedPaymentDoesNotCreateRequest) {
    ASSERT_TRUE(login("mariam.adel@cu.edu.eg", "Student@123").ok);
    const auto vehicles = sys().vehicles().size();
    const auto requests = sys().requests().size();
    ASSERT_TRUE(app->vehicles().startRegistration("DEC 1", "A", "B", "C", makeFile("d.pdf")).ok);
    EXPECT_FALSE(app->vehicles().payDraftFee("Card", Outcome::Decline).ok);
    EXPECT_EQ(app->vehicles().draft()->getStatus(), VehicleRegistrationRequest::kPaymentFailed);
    EXPECT_EQ(sys().vehicles().size(), vehicles);
    EXPECT_EQ(sys().requests().size(), requests);
    EXPECT_TRUE(app->vehicles().payDraftFee("Card", Outcome::Approve).ok);   // retryPayment()
    EXPECT_EQ(sys().requests().size(), requests + 1);
}

// AT-13 / FR-13: the administrator approves or rejects requests.
TEST_F(ErkenlyTest, AT13_AdministratorApprovesAndRejects) {
    ASSERT_TRUE(login("sara.nabil@cu.edu.eg", "Faculty@123").ok);
    ASSERT_TRUE(app->vehicles().startRegistration("REJ 9", "Fiat", "Tipo", "White", makeFile("r.pdf")).ok);
    ASSERT_TRUE(app->vehicles().payDraftFee("Card", Outcome::Approve).ok);
    const auto toReject = app->vehicles().myRequests().back();

    EXPECT_FALSE(app->admin().approveRequest("REQ-0003").ok);   // a faculty member is not an administrator
    loginAdmin();
    ASSERT_TRUE(app->admin().approveRequest("REQ-0003").ok);
    ASSERT_TRUE(app->admin().rejectRequest(toReject->getRequestId(), "Document unreadable").ok);

    EXPECT_EQ(sys().findRequest("REQ-0003")->getStatus(), VehicleRegistrationRequest::kApproved);
    EXPECT_EQ(sys().findRequest("REQ-0003")->getVehicle()->getRegistrationStatus(), Vehicle::kApproved);
    EXPECT_EQ(toReject->getStatus(), VehicleRegistrationRequest::kRejected);
    EXPECT_EQ(toReject->getVehicle()->getRegistrationStatus(), Vehicle::kRejected);
    EXPECT_EQ(sys().findVehicleByPlate("REJ 9"), nullptr);   // a rejected plate can be registered again
    EXPECT_FALSE(app->admin().approveRequest(toReject->getRequestId()).ok);
}

// AT-14 / FR-14: the approved permit is linked to the user's university RFID card.
TEST_F(ErkenlyTest, AT14_PermitLinkedToRfidCard) {
    loginAdmin();
    ASSERT_TRUE(app->admin().approveRequest("REQ-0003").ok);
    const auto hany = sys().findUserByEmail("hany.mostafa@cu.edu.eg");
    const auto permit = hany->getPermit();
    ASSERT_NE(permit, nullptr);
    EXPECT_EQ(permit->getRfidCardId(), "RFID-3001");
    EXPECT_EQ(sys().findUniversityPermitByRfid("RFID-3001"), permit);
}

// AT-15 / FR-15: each approved permit has a unique QR code; one permit per user.
TEST_F(ErkenlyTest, AT15_UniqueQrCodePerPermit) {
    const auto ahmed = sys().findUserByEmail("ahmed.hassan@cu.edu.eg")->getPermit();
    const auto sara = sys().findUserByEmail("sara.nabil@cu.edu.eg")->getPermit();
    ASSERT_FALSE(ahmed->getQrCode().empty());
    ASSERT_FALSE(sara->getQrCode().empty());
    EXPECT_NE(ahmed->getQrCode(), sara->getQrCode());
    EXPECT_EQ(sys().findPermitByQr(ahmed->getQrCode()), ahmed);
    EXPECT_EQ(sys().findPermitByQr(sara->getQrCode()), sara);

    // A second approved vehicle of the same user shares the same permit.
    const auto shared = givePermit("sara.nabil@cu.edu.eg", "Faculty@123", "SEC 2");
    EXPECT_EQ(shared, sara);
}
