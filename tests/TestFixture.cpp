#include "TestFixture.h"

#include "Notification.h"
#include "SecurityAlert.h"
#include "UniversityPermit.h"
#include "User.h"
#include "VehicleRegistrationRequest.h"
#include "persistence/JsonDataStore.h"
#include "support/Clock.h"

#include <atomic>
#include <cctype>
#include <fstream>
#include <random>

void ErkenlyTest::SetUp() {
    Clock::reset();
    static std::atomic<int> counter{0};
    std::random_device random;
    dir = std::filesystem::temp_directory_path() /
          ("erkenly_test_" + std::to_string(random()) + "_" + std::to_string(++counter));
    std::filesystem::remove_all(dir);
    app = std::make_unique<ApplicationController>(std::make_unique<JsonDataStore>(dir.string()));
    ASSERT_EQ(app->start({"evidence/sample.png", "documents/sample.pdf"}), ApplicationController::StartResult::Seeded);
}

void ErkenlyTest::TearDown() {
    app.reset();
    std::error_code ignored;
    std::filesystem::remove_all(dir, ignored);
    Clock::reset();
}

OpResult ErkenlyTest::login(const std::string& email, const std::string& password) {
    app->auth().logout();
    return app->auth().login(email, password);
}

void ErkenlyTest::loginAdmin() { ASSERT_TRUE(login("admin@cu.edu.eg", "Admin@123").ok); }

void ErkenlyTest::loginOfficer() { ASSERT_TRUE(login("security@cu.edu.eg", "Security@123").ok); }

std::string ErkenlyTest::makeFile(const std::string& name, std::size_t bytes) {
    const auto folder = dir / "uploads";
    std::filesystem::create_directories(folder);
    const auto path = folder / name;
    std::ofstream out(path, std::ios::binary);
    out << std::string(bytes, 'x');
    return path.string();
}

std::shared_ptr<UniversityPermit> ErkenlyTest::givePermit(const std::string& email, const std::string& password,
                                                         const std::string& plate) {
    EXPECT_TRUE(login(email, password).ok);
    const auto user = app->auth().currentUser();
    EXPECT_TRUE(app->vehicles().startRegistration(plate, "Kia", "Rio", "Red", makeFile(plate + ".pdf")).ok);
    EXPECT_TRUE(app->vehicles().payDraftFee("Credit Card", PaymentGateway::SimulatedOutcome::Approve).ok);
    std::string requestId;
    for (const auto& request : sys().requests())
        if (request->getRequester() == user && request->getStatus() == VehicleRegistrationRequest::kPendingReview)
            requestId = request->getRequestId();
    loginAdmin();
    EXPECT_TRUE(app->admin().approveRequest(requestId).ok);
    logout();
    return user->getPermit();
}

std::string ErkenlyTest::lastOutboxMessage() const {
    const auto& outbox = app->system().outbox();
    return outbox.empty() ? std::string() : outbox.back().notification->getMessage();
}

std::string ErkenlyTest::extractCode(const std::string& message) {
    for (std::size_t i = 0; i + 6 <= message.size(); ++i) {
        bool digits = true;
        for (std::size_t j = 0; j < 6; ++j) digits = digits && std::isdigit(static_cast<unsigned char>(message[i + j]));
        if (digits) return message.substr(i, 6);
    }
    return {};
}

std::size_t ErkenlyTest::alertCount(const std::string& type) const {
    std::size_t count = 0;
    for (const auto& alert : app->system().alerts())
        if (alert->getAlertType() == type) ++count;
    return count;
}
