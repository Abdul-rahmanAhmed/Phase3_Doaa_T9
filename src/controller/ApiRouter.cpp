#include "ApiRouter.h"

#include "AuthController.h"
#include "EnforcementController.h"
#include "Fine.h"
#include "NavigationService.h"
#include "Notification.h"
#include "ParkingController.h"
#include "ParkingSpace.h"
#include "ParkingSystem.h"
#include "ParkingZone.h"
#include "Payment.h"
#include "Permit.h"
#include "Reservation.h"
#include "SecurityAlert.h"
#include "SecurityPersonnel.h"
#include "UniversityPermit.h"
#include "User.h"
#include "Vehicle.h"
#include "VehicleController.h"
#include "VehicleRegistrationRequest.h"
#include "Violation.h"
#include "VisitorController.h"
#include "VisitorPermit.h"
#include "persistence/IDataStore.h"
#include "support/Clock.h"
#include "support/ParkingRules.h"
#include "support/TextUtil.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <random>
#include <sstream>

using nlohmann::json;
namespace fs = std::filesystem;

// One paired phone: its own login session and feature controllers.
struct ApiRouter::Session {
    explicit Session(ControllerContext& context)
        : auth(context),
          vehicles(context, auth),
          parking(context, auth),
          enforcement(context, auth),
          visitors(context, auth) {}

    AuthController auth;
    VehicleController vehicles;
    ParkingController parking;
    EnforcementController enforcement;
    VisitorController visitors;
    unsigned long long order = 0;   // pairing order (oldest is dropped first)
};

namespace {

std::mt19937_64& engine() {
    static std::mt19937_64 generator{std::random_device{}()};
    return generator;
}

std::string randomHex(int bytes) {
    std::uniform_int_distribution<int> dist(0, 255);
    std::ostringstream out;
    for (int i = 0; i < bytes; ++i) out << std::hex << std::setw(2) << std::setfill('0') << dist(engine());
    return out.str();
}

ApiResponse reply(const json& body, int status = 200) {
    ApiResponse response;
    response.status = status;
    response.body = body.dump();
    return response;
}

ApiResponse ok(json body = json::object(), const std::string& message = {}) {
    body["ok"] = true;
    if (!message.empty()) body["message"] = message;
    return reply(body);
}

ApiResponse fail(const std::string& message, int status = 200) {
    return reply({{"ok", false}, {"message", message}}, status);
}

ApiResponse result(const OpResult& op, json extra = json::object()) {
    extra["ok"] = op.ok;
    extra["message"] = op.message;
    return reply(extra);
}

std::string str(const json& j, const char* key) {
    const auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

long long num(const json& j, const char* key) {
    const auto it = j.find(key);
    return it != j.end() && it->is_number() ? it->get<long long>() : 0;
}

std::string text(Clock::TimePoint tp) { return Clock::toEpochSeconds(tp) == 0 ? std::string("-") : Clock::format(tp); }

bool decodeBase64(const std::string& input, std::string& output) {
    static const std::string alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    output.clear();
    int value = 0;
    int bits = -8;
    for (unsigned char c : input) {
        if (c == '=' || c == '\n' || c == '\r' || c == ' ') continue;
        const auto position = alphabet.find(static_cast<char>(c));
        if (position == std::string::npos) return false;
        value = (value << 6) + static_cast<int>(position);
        bits += 6;
        if (bits >= 0) {
            output.push_back(static_cast<char>((value >> bits) & 0xFF));
            bits -= 8;
        }
    }
    return true;
}

std::string contentTypeFor(const std::string& path) {
    const std::string lower = TextUtil::toLower(path);
    if (lower.size() >= 4 && lower.compare(lower.size() - 4, 4, ".png") == 0) return "image/png";
    if (lower.size() >= 4 && lower.compare(lower.size() - 4, 4, ".bmp") == 0) return "image/bmp";
    return "image/jpeg";
}

PaymentGateway::SimulatedOutcome outcomeFrom(long long value) {
    if (value < 0 || value > static_cast<long long>(PaymentGateway::SimulatedOutcome::Unavailable))
        return PaymentGateway::SimulatedOutcome::Approve;
    return static_cast<PaymentGateway::SimulatedOutcome>(value);
}

VisitorDetails visitorFrom(const json& j) {
    return {str(j, "visitorId"), str(j, "name"), str(j, "phone"), str(j, "plate"), str(j, "host"), str(j, "purpose")};
}

json permitJson(const Permit& permit) {
    return {{"id", permit.getPermitId()},
            {"type", permit.getCredentialType()},
            {"status", permit.getStatus()},
            {"valid", permit.isValid()},
            {"qr", permit.getQrCode()},
            {"issuedText", text(permit.getIssueDate())},
            {"expiresText", text(permit.getExpiryDate())}};
}

} // namespace

// =============================================================== lifecycle ==
ApiRouter::ApiRouter(ControllerContext& context) : context_(context) { regeneratePairingCode(); }

ApiRouter::~ApiRouter() = default;

void ApiRouter::regeneratePairingCode() {
    std::uniform_int_distribution<int> digits(100000, 999999);
    pairingCode_ = std::to_string(digits(engine()));
    sessions_.clear();
}

void ApiRouter::disconnectAll() { sessions_.clear(); }

std::string ApiRouter::saveUpload(const std::string& fileName, const std::string& base64) {
    std::string bytes;
    if (base64.empty() || !decodeBase64(base64, bytes) || bytes.empty()) return {};
    // Keep only a safe extension from the phone's file name.
    std::string extension = TextUtil::toLower(fs::u8path(fileName).extension().string());
    if (extension.size() > 6 || extension.find_first_not_of(".abcdefghijklmnopqrstuvwxyz0123456789") != std::string::npos)
        extension.clear();
    const fs::path folder = fs::path(context_.store().dataDirectory()) / "uploads-tmp";
    fs::create_directories(folder);
    const fs::path target = folder / ("upload-" + randomHex(8) + extension);
    std::ofstream out(target, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return out ? target.string() : std::string();
}

// ================================================================== handle ==
ApiResponse ApiRouter::handle(const ApiRequest& request) {
    if (request.method == "GET" && request.path == "/api/ping")
        return ok({{"app", "Erkenly"}, {"version", "1.1.0"}});

    json body = json::object();
    if (request.method == "POST" && !request.body.empty()) {
        try {
            body = json::parse(request.body);
        } catch (const json::exception&) {
            return fail("The request is not valid JSON.", 400);
        }
        if (!body.is_object()) return fail("The request must be a JSON object.", 400);
    }

    if (request.method == "POST" && request.path == "/api/pair") {
        if (str(body, "code") != pairingCode_) return fail("Wrong pairing code. Check the code shown on the PC.", 403);
        if (sessions_.size() >= kMaxSessions) {   // drop the oldest paired phone
            const auto oldest = std::min_element(sessions_.begin(), sessions_.end(), [](const auto& a, const auto& b) {
                return a.second->order < b.second->order;
            });
            sessions_.erase(oldest);
        }
        auto session = std::make_unique<Session>(context_);
        session->order = ++sessionCounter_;
        const std::string token = randomHex(16);
        sessions_[token] = std::move(session);
        return ok({{"token", token}}, "Paired with the Erkenly desktop app.");
    }

    const auto it = sessions_.find(request.token);
    if (request.token.empty() || it == sessions_.end())
        return fail("This phone is not paired (or the PC changed its pairing code). Pair again.", 401);

    try {
        ParkingSystem::bind(&context_.system());
        return route(request.method, request.path, request, *it->second);
    } catch (const std::exception& error) {
        return fail(std::string("The PC could not complete the request: ") + error.what(), 500);
    }
}

// =================================================================== route ==
ApiResponse ApiRouter::route(const std::string& method, const std::string& path, const ApiRequest& request,
                             Session& s) {
    json body = json::object();
    if (method == "POST" && !request.body.empty()) body = json::parse(request.body);
    const auto query = [&request](const char* key) {
        const auto found = request.query.find(key);
        return found == request.query.end() ? std::string() : found->second;
    };
    using Role = AuthController::Role;
    const Role role = s.auth.currentRole();
    const bool campus = role == Role::CampusUser;
    const bool officer = role == Role::Security;
    const auto user = s.auth.currentUser();
    ParkingSystem& system = context_.system();

    // --------------------------------------------------- general (no login) --
    if (method == "GET" && path == "/api/meta") {
        json types = json::array();
        for (const auto& type : ParkingRules::violationTypes())
            types.push_back({{"type", type}, {"fineText", TextUtil::formatMoney(ParkingRules::fineAmount(type))}});
        json locations = json::array();
        for (const auto& zone : system.zones()) locations.push_back(zone->getName());
        json landmarks = json::array();
        for (const auto& landmark : NavigationService::landmarks()) landmarks.push_back(landmark.name);
        return ok({{"violationTypes", types},
                   {"locations", locations},
                   {"landmarks", landmarks},
                   {"paymentMethods", {"Credit / Debit Card", "Fawry", "Mobile Wallet"}},
                   {"outcomes",
                    {"Approve the charge", "Decline (insufficient funds)", "Timeout - but the charge went through",
                     "Timeout - not charged, automatic retry succeeds", "Gateway unavailable (all attempts fail)"}},
                   {"now", Clock::toEpochSeconds(Clock::now())},
                   {"graceMinutes", ParkingRules::kReservationGraceMinutes},
                   {"maxLeadHours", ParkingRules::kReservationMaxLeadHours},
                   {"maxHours", ParkingRules::kReservationMaxHours}});
    }

    // --------------------------------------------------------- accounts --
    if (method == "POST" && path == "/api/login") {
        const OpResult op = s.auth.login(str(body, "email"), str(body, "password"));
        if (!op.ok) return result(op);
        const Role now = s.auth.currentRole();
        if (now != Role::CampusUser && now != Role::Security) {
            s.auth.logout();
            return fail("Administrators use the Erkenly desktop app on the PC.");
        }
        return result(op, {{"role", now == Role::Security ? "security" : "campus"}});
    }
    if (method == "POST" && path == "/api/logout") {
        s.vehicles.cancelDraft();
        s.auth.logout();
        return ok({}, "Logged out.");
    }
    if (method == "POST" && path == "/api/register")
        return result(s.auth.registerAccount(str(body, "universityId"), str(body, "email"), str(body, "phone"),
                                             str(body, "password"), str(body, "confirm"), str(body, "role")));
    if (method == "POST" && path == "/api/verify")
        return result(s.auth.verifyAccount(str(body, "email"), str(body, "code")));
    if (method == "POST" && path == "/api/resend") return result(s.auth.resendVerificationCode(str(body, "email")));
    if (method == "POST" && path == "/api/reset/request") return result(s.auth.requestPasswordReset(str(body, "email")));
    if (method == "POST" && path == "/api/reset/confirm")
        return result(s.auth.resetPassword(str(body, "email"), str(body, "code"), str(body, "password"), str(body, "confirm")));

    // ---------------------------------------------------------- visitors --
    if (method == "POST" && path == "/api/visitor/request")
        return result(s.visitors.submitOnlineRequest(visitorFrom(body), Clock::fromEpochSeconds(num(body, "from")),
                                                     Clock::fromEpochSeconds(num(body, "to"))));
    if (method == "POST" && path == "/api/visitor/passes") {
        json passes = json::array();
        for (const auto& pass : s.visitors.lookupPasses(str(body, "visitorId"), str(body, "phone"))) {
            const auto zone = pass->getZone();
            passes.push_back({{"id", pass->getPermitId()},
                              {"status", pass->getStatus()},
                              {"zone", zone ? zone->getName() : std::string("-")},
                              {"plate", pass->getVisitorPlate()},
                              {"fromText", text(pass->getValidFrom())},
                              {"toText", text(pass->getValidTo())},
                              {"qr", pass->getQrCode()}});
        }
        if (passes.empty()) return fail("No visitor requests match this ID number and phone.");
        return ok({{"passes", passes}});
    }

    // ----------------------------------------------- everything else needs a login --
    if (!user) return fail("Please log in first.", 403);   // 401 is reserved for "not paired"

    if (method == "GET" && path == "/api/me") {
        json me{{"role", officer ? "security" : "campus"},
                {"name", user->getFullName()},
                {"category", user->getCategory()},
                {"email", user->getEmail()},
                {"universityId", user->getUniversityId()},
                {"rfid", user->getRfidCardId()},
                {"now", Clock::toEpochSeconds(Clock::now())}};
        int unread = 0;
        for (const auto& n : user->getNotifications())
            if (!n->isRead()) ++unread;
        me["unread"] = unread;
        me["permit"] = nullptr;
        if (const auto permit = user->getPermit()) {
            json p = permitJson(*permit);
            p["rfid"] = permit->getRfidCardId();
            json plates = json::array();
            for (const auto& vehicle : user->getVehicles())
                if (vehicle->getPermit() == permit) plates.push_back(vehicle->getLicensePlate() + " - " + vehicle->getMake() + " " + vehicle->getModel());
            p["vehicles"] = plates;
            me["permit"] = p;
        }
        int unpaid = 0;
        double outstanding = 0;
        for (const auto& fine : system.finesOf(*user))
            if (!fine->isPaid()) {
                ++unpaid;
                outstanding += fine->getAmount();
            }
        me["unpaidFines"] = unpaid;
        me["outstandingText"] = TextUtil::formatMoney(outstanding);
        return ok(me);
    }

    if (method == "GET" && path == "/api/notifications") {
        json list = json::array();
        const auto& all = user->getNotifications();
        for (auto n = all.rbegin(); n != all.rend(); ++n)
            list.push_back({{"sentText", text((*n)->getSentAt())},
                            {"channel", (*n)->getChannel()},
                            {"read", (*n)->isRead()},
                            {"message", (*n)->getMessage()}});
        return ok({{"notifications", list}});
    }
    if (method == "POST" && path == "/api/notifications/read") {
        for (const auto& n : user->getNotifications()) n->markAsRead();
        context_.commit();
        return ok();
    }

    // -------------------------------------------------- campus users --
    if (path.rfind("/api/security/", 0) != 0 && !campus)
        return fail("This feature is for students, faculty and staff.", 403);

    if (method == "GET" && path == "/api/vehicles") {
        json vehicles = json::array();
        for (const auto& v : s.vehicles.myVehicles())
            vehicles.push_back({{"id", v->getVehicleId()},
                                {"plate", v->getLicensePlate()},
                                {"make", v->getMake()},
                                {"model", v->getModel()},
                                {"color", v->getColor()},
                                {"status", v->getRegistrationStatus()},
                                {"permit", v->getPermit() ? v->getPermit()->getPermitId() : std::string("-")}});
        json requests = json::array();
        for (const auto& r : s.vehicles.myRequests())
            requests.push_back({{"id", r->getRequestId()},
                                {"plate", r->getPlateNumber()},
                                {"feeText", TextUtil::formatMoney(r->getFeeAmount())},
                                {"status", r->getStatus()},
                                {"receipt", r->getPayment() ? r->getPayment()->getPaymentId() : std::string("-")},
                                {"note", r->getRejectionReason()}});
        return ok({{"vehicles", vehicles},
                   {"requests", requests},
                   {"maxVehicles", ParkingRules::maxVehicles(user->getCategory())},
                   {"count", user->countActiveVehicles()},
                   {"feeText", TextUtil::formatMoney(ParkingRules::registrationFee(user->getCategory()))}});
    }
    if (method == "POST" && path == "/api/vehicles/start") {
        const std::string upload = saveUpload(str(body, "fileName"), str(body, "fileBase64"));
        if (upload.empty()) return fail("Attach a copy of the vehicle registration license (PDF, JPG or PNG).");
        const OpResult op = s.vehicles.startRegistration(str(body, "plate"), str(body, "make"), str(body, "model"),
                                                         str(body, "color"), upload);
        std::error_code ignored;
        fs::remove(upload, ignored);
        return result(op, {{"breakdown", op.ok ? s.vehicles.feeBreakdown() : std::string()}});
    }
    if (method == "POST" && path == "/api/vehicles/pay")
        return result(s.vehicles.payDraftFee(str(body, "method"), outcomeFrom(num(body, "outcome"))));
    if (method == "POST" && path == "/api/vehicles/cancel") {
        s.vehicles.cancelDraft();
        return ok();
    }
    if (method == "POST" && path == "/api/vehicles/update")
        return result(s.vehicles.updateVehicleDetails(str(body, "vehicleId"), str(body, "model"), str(body, "color")));

    if (method == "GET" && path == "/api/zones") {
        json zones = json::array();
        for (const auto& z : s.parking.mapZones())
            zones.push_back({{"id", z->getZoneId()},
                             {"name", z->getName()},
                             {"capacity", z->getCapacity()},
                             {"occupied", z->getOccupiedSpaces()},
                             {"reserved", z->getReservedSpaces()},
                             {"available", z->getAvailableSpaces()},
                             {"status", z->getStatusLabel()},
                             {"authorized", s.parking.isAuthorized(*z)},
                             {"delayed", s.parking.isFeedDelayed(*z)},
                             {"reservationEnabled", z->isReservationEnabled()},
                             {"lat", z->getLatitude()},
                             {"lon", z->getLongitude()}});
        json landmarks = json::array();
        for (const auto& l : NavigationService::landmarks())
            landmarks.push_back({{"name", l.name}, {"lat", l.latitude}, {"lon", l.longitude}});
        return ok({{"zones", zones}, {"landmarks", landmarks}});
    }
    if (method == "POST" && path == "/api/navigate") {
        std::string route;
        const OpResult op = s.parking.navigate(str(body, "zoneId"), str(body, "from"), route);
        return result(op, {{"route", route}});
    }
    if (method == "GET" && path == "/api/spaces") {
        json spaces = json::array();
        const auto start = Clock::fromEpochSeconds(std::atoll(query("start").c_str()));
        const auto end = Clock::fromEpochSeconds(std::atoll(query("end").c_str()));
        for (const auto& space : s.parking.reservableSpaces(query("zone"), start, end))
            spaces.push_back({{"id", space->getSpaceId()}, {"number", space->getSpaceNumber()}});
        return ok({{"spaces", spaces}});
    }
    if (method == "GET" && path == "/api/reservations") {
        json list = json::array();
        for (const auto& r : s.parking.myReservations()) {
            const auto space = r->getSpace();
            const auto zone = space ? system.zoneOfSpace(space->getSpaceId()) : nullptr;
            list.push_back({{"id", r->getReservationId()},
                            {"zone", zone ? zone->getName() : std::string("-")},
                            {"space", space ? space->getSpaceNumber() : std::string("-")},
                            {"startText", text(r->getStartTime())},
                            {"endText", text(r->getEndTime())},
                            {"status", r->getStatus()}});
        }
        std::reverse(list.begin(), list.end());   // newest first
        return ok({{"reservations", list}});
    }
    if (method == "POST" && path == "/api/reservations")
        return result(s.parking.reserve(str(body, "zoneId"), str(body, "spaceId"), Clock::fromEpochSeconds(num(body, "start")),
                                        Clock::fromEpochSeconds(num(body, "end"))));
    if (method == "POST" && path == "/api/reservations/cancel") return result(s.parking.cancelReservation(str(body, "id")));

    if (method == "GET" && path == "/api/fines") {
        json list = json::array();
        double outstanding = 0;
        const auto now = Clock::now();
        for (const auto& fine : s.enforcement.myFines()) {
            const auto v = fine->getViolation();
            if (!fine->isPaid()) outstanding += fine->getAmount();
            list.push_back({{"id", fine->getFineId()},
                            {"violationId", v ? v->getViolationId() : std::string("-")},
                            {"plate", v ? v->getPlateNumber() : std::string("-")},
                            {"type", v ? v->getViolationType() : std::string("-")},
                            {"location", v ? v->getLocation() : std::string("-")},
                            {"description", v ? v->getDescription() : std::string()},
                            {"recordedText", v ? text(v->getRecordedAt()) : std::string("-")},
                            {"amountText", TextUtil::formatMoney(fine->getAmount())},
                            {"dueText", text(fine->getDueDate())},
                            {"status", fine->getStatus()},
                            {"paid", fine->isPaid()},
                            {"overdue", fine->isOverdue(now)},
                            {"hasEvidence", v && !v->getEvidenceRef().empty()}});
        }
        return ok({{"fines", list}, {"outstandingText", TextUtil::formatMoney(outstanding)}});
    }
    if (method == "GET" && path == "/api/evidence") {
        for (const auto& fine : s.enforcement.myFines()) {   // only the user's own fines (FR-41)
            const auto v = fine->getViolation();
            if (fine->getFineId() != query("fine") || !v) continue;
            const std::string file = s.enforcement.evidencePath(*v);
            std::ifstream in(fs::u8path(file), std::ios::binary);
            if (!in) return fail("The evidence photo is not available.", 404);
            ApiResponse response;
            response.contentType = contentTypeFor(file);
            response.body.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            return response;
        }
        return fail("Fine not found on your account.", 404);
    }
    if (method == "POST" && path == "/api/fines/pay") {
        std::vector<std::string> ids;
        if (body.contains("ids") && body["ids"].is_array())
            for (const auto& id : body["ids"])
                if (id.is_string()) ids.push_back(id.get<std::string>());
        std::shared_ptr<Payment> payment;
        return result(s.enforcement.payFines(ids, str(body, "method"), outcomeFrom(num(body, "outcome")), payment));
    }

    // ------------------------------------------------- security officers --
    if (path.rfind("/api/security/", 0) == 0) {
        if (!officer) return fail("This feature is for security personnel.", 403);
        if (method == "POST" && path == "/api/security/scan") {
            std::shared_ptr<Permit> permit;
            const OpResult op = s.enforcement.scanPermit(str(body, "credential"), str(body, "method"), permit);
            return result(op, {{"details", permit ? s.enforcement.describePermit(*permit) : std::string()}});
        }
        if (method == "GET" && path == "/api/security/lookup") {
            const auto vehicle = s.enforcement.lookupVehicle(query("plate"));
            if (!vehicle)
                return ok({{"registered", false}},
                          "Not registered on campus. The violation will be logged against the plate and security will "
                          "be alerted for on-site immobilization.");
            const auto owner = vehicle->getOwner();
            return ok({{"registered", true}},
                      vehicle->getMake() + " " + vehicle->getModel() + ", " + vehicle->getColor() + " - " +
                          vehicle->getRegistrationStatus() + "\nOwner: " + (owner ? owner->getFullName() : "-") + " (" +
                          (owner ? owner->getCategory() : "-") + ", " + (owner ? owner->getPhone() : "-") +
                          ")\nPrevious violations: " + std::to_string(system.countViolationsForPlate(vehicle->getLicensePlate())));
        }
        if (method == "POST" && path == "/api/security/violation") {
            const std::string upload = saveUpload(str(body, "fileName"), str(body, "fileBase64"));
            if (upload.empty()) return fail("Attach photographic evidence.");
            const OpResult op = s.enforcement.recordViolation(str(body, "plate"), str(body, "type"), str(body, "description"),
                                                              str(body, "location"), upload);
            std::error_code ignored;
            fs::remove(upload, ignored);
            return result(op);
        }
        if (method == "POST" && path == "/api/security/visitor")
            return result(s.visitors.registerAtGate(visitorFrom(body), Clock::fromEpochSeconds(num(body, "from")),
                                                    Clock::fromEpochSeconds(num(body, "to"))));
        if (method == "GET" && path == "/api/security/alerts") {
            json list = json::array();
            const auto& alerts = s.auth.currentOfficer()->getAlerts();
            for (auto a = alerts.rbegin(); a != alerts.rend(); ++a)
                list.push_back({{"id", (*a)->getAlertId()},
                                {"type", (*a)->getAlertType()},
                                {"raisedText", text((*a)->getCreatedAt())},
                                {"status", (*a)->getStatus()},
                                {"description", (*a)->getDescription()}});
            return ok({{"alerts", list}});
        }
        if (method == "POST" && path == "/api/security/alerts/ack") return result(s.enforcement.acknowledgeAlert(str(body, "id")));
    }

    return fail("Unknown request: " + method + " " + path, 404);
}
