#include "JsonDataStore.h"

#include "AccessLog.h"
#include "Administrator.h"
#include "Faculty.h"
#include "Fine.h"
#include "GateBarrier.h"
#include "Notification.h"
#include "ParkingSensor.h"
#include "ParkingSpace.h"
#include "ParkingSystem.h"
#include "ParkingZone.h"
#include "Payment.h"
#include "Report.h"
#include "Reservation.h"
#include "SecurityAlert.h"
#include "SecurityPersonnel.h"
#include "Staff.h"
#include "Student.h"
#include "UniversityManager.h"
#include "UniversityPermit.h"
#include "Vehicle.h"
#include "VehicleRegistrationRequest.h"
#include "Violation.h"
#include "Visitor.h"
#include "VisitorPermit.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <map>
#include <stdexcept>
#include <utility>

using nlohmann::json;
namespace fs = std::filesystem;

namespace {
long long ts(Clock::TimePoint tp) { return Clock::toEpochSeconds(tp); }

Clock::TimePoint tp(const json& object, const char* key) {
    return Clock::fromEpochSeconds(object.value(key, 0LL));
}

std::string str(const json& object, const char* key) { return object.value(key, std::string()); }

json readFile(const fs::path& path) {
    if (!fs::exists(path)) return json::array();
    std::ifstream in(path);
    if (!in) throw std::runtime_error("Cannot open data file " + path.string());
    try {
        return json::parse(in);
    } catch (const json::exception& error) {
        throw std::runtime_error("Data file " + path.filename().string() + " is corrupt: " + error.what());
    }
}

void writeFile(const fs::path& path, const json& content) {
    const fs::path temporary = path.string() + ".tmp";
    {
        std::ofstream out(temporary, std::ios::trunc);
        if (!out) throw std::runtime_error("Cannot write data file " + path.string());
        out << content.dump(2);
    }
    fs::rename(temporary, path);   // replace atomically
}
} // namespace

// Codec: nested in the friend class, so it can read and write private state.
struct JsonDataStore::Codec {
    // ------------------------------------------------------------- users --
    static json user(const User& u) {
        json j{{"userId", u.userId_},        {"universityId", u.universityId_}, {"fullName", u.fullName_},
               {"email", u.email_},          {"phone", u.phone_},               {"passwordHash", u.passwordHash_},
               {"rfidCardId", u.rfidCardId_}, {"accountStatus", u.accountStatus_}};
        if (const auto* s = dynamic_cast<const Student*>(&u)) {
            j["type"] = "Student";
            j["program"] = s->program_;
            j["academicYear"] = s->academicYear_;
        } else if (const auto* f = dynamic_cast<const Faculty*>(&u)) {
            j["type"] = "Faculty";
            j["department"] = f->department_;
            j["rank"] = f->rank_;
        } else if (const auto* st = dynamic_cast<const Staff*>(&u)) {
            j["type"] = "Staff";
            j["staffId"] = st->staffId_;
            j["unit"] = st->unit_;
        } else if (const auto* a = dynamic_cast<const Administrator*>(&u)) {
            j["type"] = "Administrator";
            j["employeeId"] = a->employeeId_;
            j["adminRole"] = a->adminRole_;
        } else if (const auto* sec = dynamic_cast<const SecurityPersonnel*>(&u)) {
            j["type"] = "SecurityPersonnel";
            j["badgeNumber"] = sec->badgeNumber_;
            j["shift"] = sec->shift_;
            json alerts = json::array();
            for (const auto& alert : sec->alerts_) alerts.push_back(alert->getAlertId());
            j["alertIds"] = alerts;
        }
        return j;
    }

    static std::shared_ptr<User> user(const json& j) {
        const std::string type = str(j, "type");
        const std::string id = str(j, "userId");
        std::shared_ptr<User> u;
        if (type == "Student")
            u = std::make_shared<Student>(id, str(j, "program"), j.value("academicYear", 0));
        else if (type == "Faculty")
            u = std::make_shared<Faculty>(id, str(j, "department"), str(j, "rank"));
        else if (type == "Staff")
            u = std::make_shared<Staff>(id, str(j, "staffId"), str(j, "unit"));
        else if (type == "Administrator")
            u = std::make_shared<Administrator>(id, str(j, "employeeId"), str(j, "adminRole"));
        else if (type == "SecurityPersonnel")
            u = std::make_shared<SecurityPersonnel>(id, str(j, "badgeNumber"), str(j, "shift"));
        else
            throw std::runtime_error("Unknown user type \"" + type + "\" in users.json");
        u->universityId_ = str(j, "universityId");
        u->fullName_ = str(j, "fullName");
        u->email_ = str(j, "email");
        u->phone_ = str(j, "phone");
        u->passwordHash_ = str(j, "passwordHash");
        u->rfidCardId_ = str(j, "rfidCardId");
        u->accountStatus_ = str(j, "accountStatus");
        return u;
    }

    static void linkSecurityAlerts(User& u, const json& j, const ParkingSystem& system) {
        auto* officer = dynamic_cast<SecurityPersonnel*>(&u);
        if (!officer || !j.contains("alertIds")) return;
        for (const auto& id : j["alertIds"])
            if (auto alert = system.findAlert(id.get<std::string>())) officer->alerts_.push_back(alert);
    }

    // ----------------------------------------------------------- vehicles --
    static json vehicle(const Vehicle& v) {
        const auto owner = v.owner_.lock();
        return {{"vehicleId", v.vehicleId_},
                {"licensePlate", v.licensePlate_},
                {"make", v.make_},
                {"model", v.model_},
                {"color", v.color_},
                {"registrationStatus", v.registrationStatus_},
                {"ownerId", owner ? owner->getUserId() : ""},
                {"permitId", v.permit_ ? v.permit_->getPermitId() : ""}};
    }

    static std::shared_ptr<Vehicle> vehicle(const json& j, const ParkingSystem& system) {
        auto v = std::make_shared<Vehicle>(str(j, "vehicleId"), str(j, "licensePlate"), str(j, "make"),
                                           str(j, "model"), str(j, "color"));
        v->registrationStatus_ = str(j, "registrationStatus");
        if (auto owner = system.findUserById(str(j, "ownerId"))) {
            v->owner_ = owner;
            owner->vehicles_.push_back(v);
        }
        v->permit_ = std::dynamic_pointer_cast<UniversityPermit>(system.findPermit(str(j, "permitId")));
        return v;
    }

    static json request(const VehicleRegistrationRequest& r) {
        const auto requester = r.requester_.lock();
        return {{"requestId", r.requestId_},
                {"plateNumber", r.plateNumber_},
                {"licenseDocRef", r.licenseDocRef_},
                {"feeAmount", r.feeAmount_},
                {"status", r.status_},
                {"rejectionReason", r.rejectionReason_},
                {"vehicleId", r.vehicle_ ? r.vehicle_->getVehicleId() : ""},
                {"requesterId", requester ? requester->getUserId() : ""},
                {"paymentId", r.payment_ ? r.payment_->getPaymentId() : ""}};
    }

    static std::shared_ptr<VehicleRegistrationRequest> request(const json& j, const ParkingSystem& system) {
        auto r = std::make_shared<VehicleRegistrationRequest>(str(j, "requestId"), str(j, "plateNumber"),
                                                              j.value("feeAmount", 0.0));
        r->licenseDocRef_ = str(j, "licenseDocRef");
        r->status_ = str(j, "status");
        r->rejectionReason_ = str(j, "rejectionReason");
        r->vehicle_ = system.findVehicleById(str(j, "vehicleId"));
        r->requester_ = system.findUserById(str(j, "requesterId"));
        r->payment_ = system.findPayment(str(j, "paymentId"));
        return r;
    }

    // ------------------------------------------------------------ permits --
    static json permit(const Permit& p) {
        json j{{"permitId", p.permitId_},
               {"qrCode", p.qrCode_},
               {"issueDate", ts(p.issueDate_)},
               {"expiryDate", ts(p.expiryDate_)},
               {"status", p.status_}};
        if (const auto* u = dynamic_cast<const UniversityPermit*>(&p)) {
            j["type"] = "UNIVERSITY";
            j["rfidCardId"] = u->rfidCardId_;
        } else if (const auto* v = dynamic_cast<const VisitorPermit*>(&p)) {
            const auto zone = v->zone_.lock();
            const auto visitor = v->visitor_.lock();
            j["type"] = "VISITOR";
            j["validFrom"] = ts(v->validFrom_);
            j["validTo"] = ts(v->validTo_);
            j["visitorPlate"] = v->visitorPlate_;
            j["zoneId"] = zone ? zone->getZoneId() : "";
            j["visitorId"] = visitor ? visitor->getVisitorId() : "";
        }
        return j;
    }

    static std::shared_ptr<Permit> permit(const json& j, const ParkingSystem& system) {
        std::shared_ptr<Permit> p;
        if (str(j, "type") == "VISITOR") {
            auto v = std::make_shared<VisitorPermit>(str(j, "permitId"), tp(j, "validFrom"), tp(j, "validTo"));
            v->visitorPlate_ = str(j, "visitorPlate");
            v->zone_ = system.findZone(str(j, "zoneId"));
            p = v;
        } else {
            p = std::make_shared<UniversityPermit>(str(j, "permitId"), str(j, "rfidCardId"), tp(j, "expiryDate"));
        }
        p->qrCode_ = str(j, "qrCode");
        p->issueDate_ = tp(j, "issueDate");
        p->expiryDate_ = tp(j, "expiryDate");
        p->status_ = str(j, "status");
        return p;
    }

    // -------------------------------------------------------------- zones --
    static json zone(const ParkingZone& z) {
        json spaces = json::array();
        for (const auto& s : z.spaces_)
            spaces.push_back({{"spaceId", s->spaceId_}, {"spaceNumber", s->spaceNumber_}, {"status", s->status_}});
        json gates = json::array();
        for (const auto& g : z.gates_)
            gates.push_back({{"gateId", g->gateId_}, {"location", g->location_}, {"gateStatus", g->gateStatus_}});
        return {{"zoneId", z.zoneId_},
                {"name", z.name_},
                {"capacity", z.capacity_},
                {"occupiedCount", z.occupiedCount_},
                {"allowedCategories", z.allowedCategories_},
                {"reservationEnabled", z.reservationEnabled_},
                {"latitude", z.latitude_},
                {"longitude", z.longitude_},
                {"spaces", spaces},
                {"gates", gates}};
    }

    static std::shared_ptr<ParkingZone> zone(const json& j) {
        auto z = std::make_shared<ParkingZone>(str(j, "zoneId"), str(j, "name"), 0);
        z->capacity_ = j.value("capacity", 0);
        z->occupiedCount_ = j.value("occupiedCount", 0);
        z->allowedCategories_ = j.value("allowedCategories", std::vector<std::string>());
        z->reservationEnabled_ = j.value("reservationEnabled", false);
        z->latitude_ = j.value("latitude", 0.0);
        z->longitude_ = j.value("longitude", 0.0);
        for (const auto& s : j.value("spaces", json::array())) {
            auto space = std::make_shared<ParkingSpace>(str(s, "spaceId"), str(s, "spaceNumber"));
            space->status_ = str(s, "status");
            z->spaces_.push_back(space);
        }
        for (const auto& g : j.value("gates", json::array())) {
            auto gate = std::make_shared<GateBarrier>(str(g, "gateId"), str(g, "location"));
            gate->gateStatus_ = str(g, "gateStatus");
            z->addGate(gate);
        }
        return z;
    }

    static json sensor(const ParkingSensor& s) {
        const auto space = s.space_.lock();
        return {{"sensorId", s.sensorId_},
                {"sensorStatus", s.sensorStatus_},
                {"lastReadingTime", ts(s.lastReadingTime_)},
                {"vehiclePresent", s.vehiclePresent_},
                {"spaceId", space ? space->getSpaceId() : ""}};
    }

    static std::shared_ptr<ParkingSensor> sensor(const json& j, const ParkingSystem& system) {
        auto s = std::make_shared<ParkingSensor>(str(j, "sensorId"));
        s->sensorStatus_ = str(j, "sensorStatus");
        s->lastReadingTime_ = tp(j, "lastReadingTime");
        s->vehiclePresent_ = j.value("vehiclePresent", false);
        s->space_ = system.findSpace(str(j, "spaceId"));
        return s;
    }

    static json reservation(const Reservation& r) {
        const auto space = r.space_.lock();
        const auto user = r.user_.lock();
        return {{"reservationId", r.reservationId_},
                {"startTime", ts(r.startTime_)},
                {"endTime", ts(r.endTime_)},
                {"status", r.status_},
                {"spaceId", space ? space->getSpaceId() : ""},
                {"userId", user ? user->getUserId() : ""}};
    }

    static std::shared_ptr<Reservation> reservation(const json& j, const ParkingSystem& system) {
        auto r = std::make_shared<Reservation>(str(j, "reservationId"), tp(j, "startTime"), tp(j, "endTime"));
        r->status_ = str(j, "status");
        if (auto space = system.findSpace(str(j, "spaceId"))) {
            r->space_ = space;
            space->reservations_.push_back(r);
        }
        if (auto user = system.findUserById(str(j, "userId"))) {
            r->user_ = user;
            user->reservations_.push_back(r);
        }
        return r;
    }

    // -------------------------------------------------------- enforcement --
    static json payment(const Payment& p) {
        return {{"paymentId", p.paymentId_}, {"paymentPurpose", p.paymentPurpose_}, {"amount", p.amount_},
                {"method", p.method_},       {"status", p.status_},                 {"transactionRef", p.transactionRef_},
                {"timestamp", ts(p.timestamp_)}, {"attempts", p.attempts_}};
    }

    static std::shared_ptr<Payment> payment(const json& j) {
        auto p = std::make_shared<Payment>(str(j, "paymentId"), str(j, "paymentPurpose"), j.value("amount", 0.0),
                                           str(j, "method"));
        p->status_ = str(j, "status");
        p->transactionRef_ = str(j, "transactionRef");
        p->timestamp_ = tp(j, "timestamp");
        p->attempts_ = j.value("attempts", 0);
        return p;
    }

    static json violation(const Violation& v) {
        const auto vehicle = v.vehicle_.lock();
        json j{{"violationId", v.violationId_}, {"violationType", v.violationType_}, {"description", v.description_},
               {"evidenceRef", v.evidenceRef_}, {"recordedAt", ts(v.recordedAt_)},     {"location", v.location_},
               {"plateNumber", v.plateNumber_}, {"vehicleId", vehicle ? vehicle->getVehicleId() : ""}};
        if (v.fine_) {
            const Fine& f = *v.fine_;
            j["fine"] = {{"fineId", f.fineId_},
                         {"amount", f.amount_},
                         {"issueDate", ts(f.issueDate_)},
                         {"dueDate", ts(f.dueDate_)},
                         {"status", f.status_},
                         {"paymentId", f.payment_ ? f.payment_->getPaymentId() : ""}};
        } else {
            j["fine"] = nullptr;
        }
        return j;
    }

    static std::shared_ptr<Violation> violation(const json& j, const ParkingSystem& system) {
        auto v = std::make_shared<Violation>(str(j, "violationId"), str(j, "violationType"), str(j, "location"));
        v->description_ = str(j, "description");
        v->evidenceRef_ = str(j, "evidenceRef");
        v->recordedAt_ = tp(j, "recordedAt");
        v->plateNumber_ = str(j, "plateNumber");
        if (auto vehicle = system.findVehicleById(str(j, "vehicleId"))) {
            v->vehicle_ = vehicle;
            vehicle->violations_.push_back(v);
        }
        if (j.contains("fine") && j["fine"].is_object()) {
            const json& f = j["fine"];
            auto fine = std::make_shared<Fine>(str(f, "fineId"), f.value("amount", 0.0), tp(f, "dueDate"));
            fine->issueDate_ = tp(f, "issueDate");
            fine->status_ = str(f, "status");
            fine->payment_ = system.findPayment(str(f, "paymentId"));
            fine->violation_ = v;
            v->fine_ = fine;
        }
        return v;
    }

    static json alert(const SecurityAlert& a) {
        return {{"alertId", a.alertId_}, {"alertType", a.alertType_}, {"createdAt", ts(a.createdAt_)},
                {"description", a.description_}, {"status", a.status_}};
    }

    static std::shared_ptr<SecurityAlert> alert(const json& j) {
        auto a = std::make_shared<SecurityAlert>(str(j, "alertId"), str(j, "alertType"), str(j, "description"));
        a->createdAt_ = tp(j, "createdAt");
        a->status_ = str(j, "status");
        return a;
    }

    // ----------------------------------------------------------- visitors --
    static json visitor(const Visitor& v) {
        return {{"visitorId", v.visitorId_},   {"fullName", v.fullName_},           {"phone", v.phone_},
                {"plateNumber", v.plateNumber_}, {"hostDepartment", v.hostDepartment_}, {"purpose", v.purpose_}};
    }

    // Visitor <-> VisitorPermit links are restored in load() once both exist.
    static std::shared_ptr<Visitor> visitor(const json& j) {
        auto v = std::make_shared<Visitor>(str(j, "visitorId"), str(j, "fullName"), str(j, "phone"));
        v->plateNumber_ = str(j, "plateNumber");
        v->hostDepartment_ = str(j, "hostDepartment");
        v->purpose_ = str(j, "purpose");
        return v;
    }

    // --------------------------------------------- notifications and logs --
    static json notification(const Notification& n) {
        return {{"notificationId", n.notificationId_}, {"message", n.message_}, {"channel", n.channel_},
                {"sentAt", ts(n.sentAt_)},             {"isRead", n.isRead_}};
    }

    static std::shared_ptr<Notification> notification(const json& j) {
        auto n = std::make_shared<Notification>(str(j, "notificationId"), str(j, "message"), str(j, "channel"));
        n->sentAt_ = tp(j, "sentAt");
        n->isRead_ = j.value("isRead", false);
        return n;
    }

    static json accessLog(const AccessLog& l) {
        return {{"logId", l.logId_}, {"timestamp", ts(l.timestamp_)}, {"eventType", l.eventType_},
                {"method", l.method_}, {"result", l.result_}};
    }

    static AccessLog accessLog(const json& j) {
        AccessLog l(str(j, "logId"), str(j, "eventType"), str(j, "method"));
        l.timestamp_ = tp(j, "timestamp");
        l.result_ = str(j, "result");
        return l;
    }

    static json report(const Report& r) {
        return {{"reportId", r.reportId_},        {"reportType", r.reportType_}, {"generatedAt", ts(r.generatedAt_)},
                {"periodStart", ts(r.periodStart_)}, {"periodEnd", ts(r.periodEnd_)}, {"content", r.content_}};
    }

    static std::shared_ptr<Report> report(const json& j) {
        auto r = std::make_shared<Report>(str(j, "reportId"), str(j, "reportType"), tp(j, "periodStart"),
                                          tp(j, "periodEnd"));
        r->generatedAt_ = tp(j, "generatedAt");
        r->content_ = str(j, "content");
        return r;
    }

    static json directoryRecord(const DirectoryRecord& d) {
        return {{"universityId", d.universityId}, {"email", d.email},           {"fullName", d.fullName},
                {"category", d.category},         {"phone", d.phone},           {"rfidCardId", d.rfidCardId},
                {"program", d.program},           {"academicYear", d.academicYear}, {"department", d.department},
                {"rank", d.rank},                 {"staffId", d.staffId},       {"unit", d.unit}};
    }

    static DirectoryRecord directoryRecord(const json& j) {
        DirectoryRecord d;
        d.universityId = str(j, "universityId");
        d.email = str(j, "email");
        d.fullName = str(j, "fullName");
        d.category = str(j, "category");
        d.phone = str(j, "phone");
        d.rfidCardId = str(j, "rfidCardId");
        d.program = str(j, "program");
        d.academicYear = j.value("academicYear", 0);
        d.department = str(j, "department");
        d.rank = str(j, "rank");
        d.staffId = str(j, "staffId");
        d.unit = str(j, "unit");
        return d;
    }
};

// =========================================================== JsonDataStore ==
JsonDataStore::JsonDataStore(std::string dataDirectory) : dataDirectory_(std::move(dataDirectory)) {}

void JsonDataStore::save(const ParkingSystem& system) {
    const fs::path dir(dataDirectory_);
    fs::create_directories(dir);

    json directory = json::array();
    for (const auto& record : system.directory().records()) directory.push_back(Codec::directoryRecord(record));
    writeFile(dir / "directory.json", directory);

    json managers = json::array();
    for (const auto& manager : system.managers())
        managers.push_back({{"managerId", manager->getManagerId()},
                            {"division", manager->getDivision()},
                            {"passwordHash", system.managerPasswordHash(manager->getManagerId())}});
    writeFile(dir / "managers.json", managers);

    json users = json::array();
    json notifications = json::array();
    for (const auto& user : system.users()) {
        users.push_back(Codec::user(*user));
        for (const auto& n : user->getNotifications()) {
            json entry = Codec::notification(*n);
            entry["ownerId"] = user->getUserId();
            notifications.push_back(entry);
        }
    }
    writeFile(dir / "users.json", users);

    // Outbox entries reference user notifications (same ID) or stand alone.
    json outbox = json::array();
    for (const auto& entry : system.outbox()) {
        json item = Codec::notification(*entry.notification);
        item["recipient"] = entry.recipient;
        item["contact"] = entry.contact;
        outbox.push_back(item);
    }
    writeFile(dir / "notifications.json", {{"inbox", notifications}, {"outbox", outbox}});

    json vehicles = json::array();
    for (const auto& v : system.vehicles()) vehicles.push_back(Codec::vehicle(*v));
    writeFile(dir / "vehicles.json", vehicles);

    json requests = json::array();
    for (const auto& r : system.requests()) requests.push_back(Codec::request(*r));
    writeFile(dir / "registration_requests.json", requests);

    json permits = json::array();
    for (const auto& p : system.permits()) permits.push_back(Codec::permit(*p));
    writeFile(dir / "permits.json", permits);

    json zones = json::array();
    for (const auto& z : system.zones()) zones.push_back(Codec::zone(*z));
    writeFile(dir / "zones.json", zones);

    json sensors = json::array();
    for (const auto& s : system.sensors()) sensors.push_back(Codec::sensor(*s));
    writeFile(dir / "sensors.json", sensors);

    json reservations = json::array();
    for (const auto& r : system.reservations()) reservations.push_back(Codec::reservation(*r));
    writeFile(dir / "reservations.json", reservations);

    json payments = json::array();
    for (const auto& p : system.payments()) payments.push_back(Codec::payment(*p));
    writeFile(dir / "payments.json", payments);

    json violations = json::array();
    for (const auto& v : system.violations()) violations.push_back(Codec::violation(*v));
    writeFile(dir / "violations.json", violations);

    json alerts = json::array();
    for (const auto& a : system.alerts()) alerts.push_back(Codec::alert(*a));
    writeFile(dir / "alerts.json", alerts);

    json visitors = json::array();
    for (const auto& v : system.visitors()) visitors.push_back(Codec::visitor(*v));
    writeFile(dir / "visitors.json", visitors);

    json logs = json::array();
    for (const auto& l : system.accessLogs()) logs.push_back(Codec::accessLog(l));
    writeFile(dir / "access_logs.json", logs);

    json reports = json::array();
    for (const auto& r : system.reports()) reports.push_back(Codec::report(*r));
    writeFile(dir / "reports.json", reports);

    json tracker = json::array();
    for (const auto& [email, entry] : system.loginTracker().entries())
        tracker.push_back({{"email", email},
                           {"consecutiveFailures", entry.consecutiveFailures},
                           {"lockedUntil", ts(entry.lockedUntil)}});
    writeFile(dir / "system.json", {{"idCounters", system.idCounters()},
                                    {"clockOffsetSeconds", Clock::offset().count()},
                                    {"loginAttempts", tracker},
                                    {"activeParkings", system.activeParkings()}});
}

bool JsonDataStore::load(ParkingSystem& system) {
    const fs::path dir(dataDirectory_);
    if (!fs::exists(dir / "users.json")) return false;
    system.clear();

    for (const auto& record : readFile(dir / "directory.json")) system.directory().addRecord(Codec::directoryRecord(record));
    for (const auto& m : readFile(dir / "managers.json"))
        system.addManager(std::make_shared<UniversityManager>(str(m, "managerId"), str(m, "division")),
                          str(m, "passwordHash"));

    for (const auto& z : readFile(dir / "zones.json")) system.addZone(Codec::zone(z));
    for (const auto& s : readFile(dir / "sensors.json")) system.addSensor(Codec::sensor(s, system));
    for (const auto& p : readFile(dir / "payments.json")) system.addPayment(Codec::payment(p));

    const json permits = readFile(dir / "permits.json");
    for (const auto& p : permits) system.addPermit(Codec::permit(p, system));

    const json users = readFile(dir / "users.json");
    for (const auto& u : users) system.addUser(Codec::user(u));

    for (const auto& v : readFile(dir / "vehicles.json")) system.addVehicle(Codec::vehicle(v, system));
    for (const auto& r : readFile(dir / "registration_requests.json")) system.addRequest(Codec::request(r, system));
    for (const auto& v : readFile(dir / "violations.json")) system.addViolation(Codec::violation(v, system));
    for (const auto& r : readFile(dir / "reservations.json")) system.addReservation(Codec::reservation(r, system));

    for (const auto& v : readFile(dir / "visitors.json")) system.addVisitor(Codec::visitor(v));
    for (const auto& p : permits) {   // visitor <-> visitor permit links
        if (str(p, "type") != "VISITOR") continue;
        auto pass = std::dynamic_pointer_cast<VisitorPermit>(system.findPermit(str(p, "permitId")));
        auto visitor = system.findVisitor(str(p, "visitorId"));
        if (!pass || !visitor) continue;
        pass->visitor_ = visitor;
        visitor->permits_.push_back(pass);
    }

    for (const auto& a : readFile(dir / "alerts.json")) system.addAlert(Codec::alert(a));
    for (const auto& u : users)
        if (auto user = system.findUserById(str(u, "userId"))) Codec::linkSecurityAlerts(*user, u, system);

    const json notifications = readFile(dir / "notifications.json");
    std::map<std::string, std::shared_ptr<Notification>> byId;
    if (notifications.is_object()) {
        for (const auto& n : notifications.value("inbox", json::array())) {
            auto notification = Codec::notification(n);
            byId[notification->getNotificationId()] = notification;
            if (auto owner = system.findUserById(str(n, "ownerId"))) owner->notifications_.push_back(notification);
        }
        for (const auto& n : notifications.value("outbox", json::array())) {
            const auto it = byId.find(str(n, "notificationId"));
            auto notification = it != byId.end() ? it->second : Codec::notification(n);
            system.addOutboxEntry({str(n, "recipient"), str(n, "contact"), notification});
        }
    }

    for (const auto& l : readFile(dir / "access_logs.json")) system.appendAccessLog(Codec::accessLog(l));
    for (const auto& r : readFile(dir / "reports.json")) system.addReport(Codec::report(r));

    const json state = readFile(dir / "system.json");
    if (state.is_object()) {
        const json counters = state.value("idCounters", json::object());   // keep alive while iterating
        for (const auto& [prefix, value] : counters.items()) system.setIdCounter(prefix, value.get<int>());
        Clock::setOffset(std::chrono::seconds(state.value("clockOffsetSeconds", 0LL)));
        for (const auto& entry : state.value("loginAttempts", json::array())) {
            LoginAttemptTracker::Entry restored;
            restored.consecutiveFailures = entry.value("consecutiveFailures", 0);
            restored.lockedUntil = tp(entry, "lockedUntil");
            system.loginTracker().restore(str(entry, "email"), restored);
        }
        const json parkings = state.value("activeParkings", json::object());
        for (const auto& [permitId, spaceId] : parkings.items()) system.setActiveParking(permitId, spaceId.get<std::string>());
    }
    system.syncSensors();
    return true;
}
