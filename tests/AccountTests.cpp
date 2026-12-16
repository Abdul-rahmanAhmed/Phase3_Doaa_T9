// Acceptance tests AT-01 .. AT-06 (accounts and authentication, UC-01).
#include "TestFixture.h"

#include "Notification.h"
#include "Student.h"
#include "User.h"

using namespace std::chrono;

// AT-01 / FR-01: a person in the university directory can create an account.
TEST_F(ErkenlyTest, AT01_CreateAccountWithUniversityInformation) {
    const auto before = sys().users().size();
    const OpResult result =
        app->auth().registerAccount("20230003", "omar.khaled@cu.edu.eg", "", "Omar@2024", "Omar@2024", "Student");
    ASSERT_TRUE(result.ok) << result.message;
    EXPECT_EQ(sys().users().size(), before + 1);
    const auto user = sys().findUserByEmail("omar.khaled@cu.edu.eg");
    ASSERT_NE(user, nullptr);
    EXPECT_NE(std::dynamic_pointer_cast<Student>(user), nullptr);
    EXPECT_EQ(user->getAccountStatus(), User::kPendingVerification);   // appropriate initial status
    EXPECT_EQ(user->getFullName(), "Omar Khaled");                    // taken from the directory
    EXPECT_EQ(user->getRfidCardId(), "RFID-1003");
}

// AT-02 / FR-02: directory check + e-mailed verification code activates the account.
TEST_F(ErkenlyTest, AT02_DirectoryVerificationAndActivationCode) {
    // Unknown or mismatched ID / e-mail are rejected.
    EXPECT_FALSE(app->auth().registerAccount("99999999", "nobody@cu.edu.eg", "", "Pass1234", "Pass1234", "Student").ok);
    EXPECT_FALSE(app->auth().registerAccount("20230003", "nour.samir@cu.edu.eg", "", "Pass1234", "Pass1234", "Student").ok);
    // A role different from the directory record is rejected.
    EXPECT_FALSE(app->auth().registerAccount("F1002", "youssef.ali@cu.edu.eg", "", "Pass1234", "Pass1234", "Student").ok);

    ASSERT_TRUE(app->auth().registerAccount("F1002", "youssef.ali@cu.edu.eg", "", "Pass1234", "Pass1234", "Faculty").ok);
    const std::string code = extractCode(lastOutboxMessage());
    ASSERT_EQ(code.size(), 6u);
    EXPECT_EQ(sys().outbox().back().notification->getChannel(), Notification::kEmail);
    EXPECT_EQ(sys().outbox().back().contact, "youssef.ali@cu.edu.eg");

    EXPECT_FALSE(login("youssef.ali@cu.edu.eg", "Pass1234").ok);   // not active yet
    const std::string wrong = code == "000000" ? "111111" : "000000";
    EXPECT_FALSE(app->auth().verifyAccount("youssef.ali@cu.edu.eg", wrong).ok);
    EXPECT_EQ(sys().findUserByEmail("youssef.ali@cu.edu.eg")->getAccountStatus(), User::kPendingVerification);
    EXPECT_TRUE(app->auth().verifyAccount("youssef.ali@cu.edu.eg", code).ok);
    EXPECT_TRUE(sys().findUserByEmail("youssef.ali@cu.edu.eg")->isActive());
}

// AT-03 / FR-03: log in with registered e-mail and password.
TEST_F(ErkenlyTest, AT03_LoginWithEmailAndPassword) {
    const OpResult result = login("ahmed.hassan@cu.edu.eg", "Student@123");
    ASSERT_TRUE(result.ok) << result.message;
    ASSERT_NE(app->auth().currentUser(), nullptr);
    EXPECT_EQ(app->auth().currentUser()->getEmail(), "ahmed.hassan@cu.edu.eg");
    EXPECT_EQ(app->auth().currentRole(), AuthController::Role::CampusUser);
    EXPECT_TRUE(app->auth().currentUser()->isLoggedIn());
}

// AT-04 / FR-04: five failures lock the account for 15 minutes and notify the user.
TEST_F(ErkenlyTest, AT04_AccountLockedAfterFiveFailures) {
    const auto user = sys().findUserByEmail("ahmed.hassan@cu.edu.eg");
    const auto notificationsBefore = user->getNotifications().size();
    for (int attempt = 1; attempt <= 5; ++attempt) EXPECT_FALSE(login("ahmed.hassan@cu.edu.eg", "wrong-pass1").ok);

    EXPECT_TRUE(sys().loginTracker().isLocked("ahmed.hassan@cu.edu.eg"));
    EXPECT_GT(user->getNotifications().size(), notificationsBefore);      // user notified
    EXPECT_FALSE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);       // correct password rejected while locked

    Clock::advance(minutes(14));
    EXPECT_FALSE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);
    Clock::advance(minutes(2));
    EXPECT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);        // lock expired after 15 minutes
}

// AT-05 / FR-05: logging out ends the session.
TEST_F(ErkenlyTest, AT05_Logout) {
    ASSERT_TRUE(login("ahmed.hassan@cu.edu.eg", "Student@123").ok);
    const auto user = app->auth().currentUser();
    app->auth().logout();
    EXPECT_EQ(app->auth().currentUser(), nullptr);
    EXPECT_FALSE(user->isLoggedIn());
    EXPECT_EQ(app->auth().currentRole(), AuthController::Role::None);
    EXPECT_TRUE(app->parking().myReservations().empty());   // protected data no longer reachable
    EXPECT_FALSE(app->vehicles().startRegistration("NEW 1", "A", "B", "C", makeFile("x.pdf")).ok);
}

// AT-06 / FR-06: password reset with an e-mailed code.
TEST_F(ErkenlyTest, AT06_PasswordReset) {
    ASSERT_TRUE(app->auth().requestPasswordReset("mariam.adel@cu.edu.eg").ok);
    const std::string code = extractCode(lastOutboxMessage());
    ASSERT_EQ(code.size(), 6u);
    EXPECT_FALSE(app->auth().resetPassword("mariam.adel@cu.edu.eg", code, "short", "short").ok);   // weak password
    ASSERT_TRUE(app->auth().resetPassword("mariam.adel@cu.edu.eg", code, "NewPass2025", "NewPass2025").ok);
    EXPECT_FALSE(login("mariam.adel@cu.edu.eg", "Student@123").ok);   // old password no longer works
    EXPECT_TRUE(login("mariam.adel@cu.edu.eg", "NewPass2025").ok);
}

// Separate management sign-in (UniversityManager is not a User subclass).
TEST_F(ErkenlyTest, ManagementSignIn) {
    EXPECT_FALSE(app->auth().managerLogin("MGR-001", "wrong").ok);
    ASSERT_TRUE(app->auth().managerLogin("MGR-001", "Manager@123").ok);
    EXPECT_EQ(app->auth().currentRole(), AuthController::Role::Manager);
}
