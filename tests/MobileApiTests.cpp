// Mobile app API (ApiRouter): pairing, sessions and the main phone flows.
// The phone and the desktop share ONE copy of the data kept by the PC.
#include "TestFixture.h"

#include "ApiRouter.h"
#include "Fine.h"
#include "User.h"
#include "VehicleRegistrationRequest.h"
#include "support/Clock.h"

#include <nlohmann/json.hpp>

using nlohmann::json;
using namespace std::chrono;

namespace {
class Phone {
public:
    explicit Phone(ApiRouter& router) : router_(router) {}

    json call(const std::string& method, const std::string& path, const json& body = json::object(),
              std::map<std::string, std::string> query = {}, int* status = nullptr) {
        ApiRequest request{method, path, std::move(query), method == "POST" ? body.dump() : std::string(), token};
        const ApiResponse response = router_.handle(request);
        if (status) *status = response.status;
        return json::parse(response.body);
    }
    json post(const std::string& path, const json& body = json::object()) { return call("POST", path, body); }
    json get(const std::string& path, std::map<std::string, std::string> query = {}) {
        return call("GET", path, json::object(), std::move(query));
    }
    bool pair(const std::string& code) {
        const json r = post("/api/pair", {{"code", code}});
        if (r.value("ok", false)) token = r["token"];
        return r.value("ok", false);
    }

    std::string token;

private:
    ApiRouter& router_;
};

const std::string kPdfBase64 = "JVBERi0xLjQKJcfsj6IKMSAwIG9iago8PD4+CmVuZG9iagp0cmFpbGVyCjw8Pj4KJSVFT0YK";   // tiny PDF
} // namespace

TEST_F(ErkenlyTest, MobilePairingRequiresTheCodeShownOnThePc) {
    Phone phone(app->api());
    int status = 0;
    EXPECT_FALSE(phone.call("GET", "/api/me", {}, {}, &status).value("ok", true));
    EXPECT_EQ(status, 401);                               // not paired
    EXPECT_FALSE(phone.pair("000000" == app->api().pairingCode() ? "111111" : "000000"));
    ASSERT_TRUE(phone.pair(app->api().pairingCode()));
    EXPECT_EQ(phone.token.size(), 32u);
    EXPECT_EQ(app->api().pairedDevices(), 1u);

    app->api().regeneratePairingCode();                   // PC changes the code -> phones must pair again
    EXPECT_EQ(phone.call("GET", "/api/meta", {}, {}, &status).value("ok", true), false);
    EXPECT_EQ(status, 401);
}

TEST_F(ErkenlyTest, MobileSessionsAreSeparateFromTheDesktopLogin) {
    loginAdmin();                                         // admin logged in on the PC
    Phone phone(app->api());
    ASSERT_TRUE(phone.pair(app->api().pairingCode()));
    ASSERT_TRUE(phone.post("/api/login", {{"email", "ahmed.hassan@cu.edu.eg"}, {"password", "Student@123"}})["ok"]);
    EXPECT_EQ(app->auth().currentRole(), AuthController::Role::Administrator);   // PC session unchanged
    const json me = phone.get("/api/me");
    EXPECT_EQ(me["name"], "Ahmed Hassan");
    EXPECT_EQ(me["permit"]["id"], "UP-0001");
    EXPECT_FALSE(me["permit"]["qr"].get<std::string>().empty());

    Phone admin(app->api());                              // administrators must use the desktop app
    ASSERT_TRUE(admin.pair(app->api().pairingCode()));
    EXPECT_FALSE(admin.post("/api/login", {{"email", "admin@cu.edu.eg"}, {"password", "Admin@123"}})["ok"]);
}

TEST_F(ErkenlyTest, MobileVehicleRequestAppearsForTheAdminOnThePc) {
    Phone phone(app->api());
    ASSERT_TRUE(phone.pair(app->api().pairingCode()));
    ASSERT_TRUE(phone.post("/api/login", {{"email", "mariam.adel@cu.edu.eg"}, {"password", "Student@123"}})["ok"]);
    const json started = phone.post("/api/vehicles/start", {{"plate", "MOB 1"}, {"make", "Kia"}, {"model", "Rio"},
                                                           {"color", "Red"}, {"fileName", "license.pdf"},
                                                           {"fileBase64", kPdfBase64}});
    ASSERT_TRUE(started["ok"]) << started["message"];
    EXPECT_NE(started["breakdown"].get<std::string>().find("300.00 EGP"), std::string::npos);
    ASSERT_TRUE(phone.post("/api/vehicles/pay", {{"method", "Fawry"}, {"outcome", 0}})["ok"]);

    // The administrator on the PC sees and approves it...
    std::string requestId;
    for (const auto& request : sys().requests())
        if (request->getPlateNumber() == "MOB 1") requestId = request->getRequestId();
    ASSERT_FALSE(requestId.empty());
    loginAdmin();
    ASSERT_TRUE(app->admin().approveRequest(requestId).ok);
    // ...and the phone shows the new permit.
    EXPECT_EQ(phone.get("/api/me")["permit"]["status"], "Active");
    EXPECT_EQ(phone.get("/api/vehicles")["vehicles"][0]["status"], "Approved");
}

TEST_F(ErkenlyTest, MobileReservationAndFinePayment) {
    Phone phone(app->api());
    ASSERT_TRUE(phone.pair(app->api().pairingCode()));
    ASSERT_TRUE(phone.post("/api/login", {{"email", "ahmed.hassan@cu.edu.eg"}, {"password", "Student@123"}})["ok"]);

    const long long start = Clock::toEpochSeconds(Clock::now() + hours(1));
    const json spaces = phone.get("/api/spaces", {{"zone", "Z-A"}, {"start", std::to_string(start)},
                                                  {"end", std::to_string(start + 3600)}});
    ASSERT_FALSE(spaces["spaces"].empty());
    const json reserved = phone.post("/api/reservations", {{"zoneId", "Z-A"}, {"spaceId", ""}, {"start", start},
                                                          {"end", start + 3600}});
    ASSERT_TRUE(reserved["ok"]) << reserved["message"];
    EXPECT_EQ(phone.get("/api/reservations")["reservations"][0]["status"], "Reserved");

    const json fines = phone.get("/api/fines");
    ASSERT_EQ(fines["fines"].size(), 1u);
    int status = 0;
    phone.call("GET", "/api/evidence", {}, {{"fine", "FIN-9999"}}, &status);
    EXPECT_EQ(status, 404);                               // only the user's own fines
    EXPECT_FALSE(phone.post("/api/fines/pay", {{"ids", {"FIN-0001"}}, {"method", "Card"}, {"outcome", 1}})["ok"]);
    EXPECT_TRUE(phone.post("/api/fines/pay", {{"ids", {"FIN-0001"}}, {"method", "Card"}, {"outcome", 0}})["ok"]);
    EXPECT_TRUE(sys().findFine("FIN-0001")->isPaid());   // the PC's data changed
}

TEST_F(ErkenlyTest, MobileSecurityOfficerAndVisitor) {
    Phone visitor(app->api());
    ASSERT_TRUE(visitor.pair(app->api().pairingCode()));
    const long long from = Clock::toEpochSeconds(Clock::now() + hours(1));
    ASSERT_TRUE(visitor.post("/api/visitor/request", {{"visitorId", "30101010000001"}, {"name", "Guest One"},
                                                     {"phone", "01000000001"}, {"plate", "VIS 9"}, {"host", "FCAI"},
                                                     {"purpose", "Meeting"}, {"from", from}, {"to", from + 7200}})["ok"]);
    EXPECT_EQ(app->visitors().pendingRequests().size(), 2u);   // visible to the admin on the PC

    Phone officer(app->api());
    ASSERT_TRUE(officer.pair(app->api().pairingCode()));
    const json login = officer.post("/api/login", {{"email", "security@cu.edu.eg"}, {"password", "Security@123"}});
    ASSERT_EQ(login["role"], "security");
    const json scan = officer.post("/api/security/scan", {{"credential", "RFID-1001"}, {"method", "RFID"}});
    EXPECT_TRUE(scan["ok"]);
    EXPECT_NE(scan["details"].get<std::string>().find("Ahmed Hassan"), std::string::npos);
    EXPECT_TRUE(officer.get("/api/security/lookup", {{"plate", "ABC 123"}})["registered"]);
    const json violation = officer.post("/api/security/violation",
                                        {{"plate", "XYZ 789"}, {"type", "No Permit"}, {"description", "test"},
                                         {"location", "Zone A"}, {"fileName", "photo.png"}, {"fileBase64", kPdfBase64}});
    EXPECT_TRUE(violation["ok"]) << violation["message"];
    EXPECT_FALSE(officer.get("/api/vehicles")["ok"]);         // campus-only feature
}
