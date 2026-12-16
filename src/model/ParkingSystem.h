#pragma once
// ---------------------------------------------------------------------------
// ParkingSystem  (EXTRA class - the Model root of MVC)
//
// Aggregate root / repository that owns every domain object, answers
// look-ups (find user by RFID, vehicle by plate ...) and applies the
// time-driven rules (no-show release, overdue fines, permit expiry).
//
// Domain operations in the class diagram such as User::viewParkingMap() or
// Administrator::approveVehicleRequest(requestId) take no repository
// parameter, so the domain reaches the system through
// ParkingSystem::current(), which the application (or a test fixture) binds
// once at start-up.
// ---------------------------------------------------------------------------
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "AccessLog.h"
#include "NavigationService.h"
#include "PaymentGateway.h"
#include "PermitVerifier.h"
#include "support/Clock.h"
#include "support/LoginAttemptTracker.h"
#include "support/UniversityDirectory.h"

class User;
class SecurityPersonnel;
class UniversityManager;
class Vehicle;
class VehicleRegistrationRequest;
class Permit;
class UniversityPermit;
class VisitorPermit;
class ParkingZone;
class ParkingSpace;
class ParkingSensor;
class GateBarrier;
class Reservation;
class Violation;
class Fine;
class Payment;
class Notification;
class SecurityAlert;
class Visitor;
class Report;

// One message that left the system through an external channel (SMS/Email).
// The in-app "outbox" shows them because the real gateways are simulated.
struct OutboxEntry {
    std::string recipient;   // name shown in the simulator
    std::string contact;     // phone number or e-mail address
    std::shared_ptr<Notification> notification;
};

class ParkingSystem {
public:
    ParkingSystem();
    ~ParkingSystem();
    ParkingSystem(const ParkingSystem&) = delete;
    ParkingSystem& operator=(const ParkingSystem&) = delete;

    // --- context binding ---------------------------------------------------
    static ParkingSystem& current();
    static void bind(ParkingSystem* system);
    static bool isBound();

    void clear();

    // --- identifiers ---------------------------------------------------------
    std::string nextId(const std::string& prefix);
    const std::map<std::string, int>& idCounters() const { return idCounters_; }
    void setIdCounter(const std::string& prefix, int value) { idCounters_[prefix] = value; }

    // --- users -----------------------------------------------------------------
    void addUser(const std::shared_ptr<User>& user);
    const std::vector<std::shared_ptr<User>>& users() const { return users_; }
    std::shared_ptr<User> findUserById(const std::string& userId) const;
    std::shared_ptr<User> findUserByEmail(const std::string& email) const;
    std::shared_ptr<User> findUserByUniversityId(const std::string& universityId) const;
    std::shared_ptr<User> findUserByRfid(const std::string& cardId) const;
    std::vector<std::shared_ptr<SecurityPersonnel>> securityPersonnel() const;

    // --- university management (separate sign-in) ----------------------------
    void addManager(const std::shared_ptr<UniversityManager>& manager, const std::string& passwordHash);
    const std::vector<std::shared_ptr<UniversityManager>>& managers() const { return managers_; }
    std::shared_ptr<UniversityManager> findManager(const std::string& managerId) const;
    bool checkManagerPassword(const std::string& managerId, const std::string& password) const;
    std::string managerPasswordHash(const std::string& managerId) const;

    // --- vehicles and registration requests ----------------------------------
    void addVehicle(const std::shared_ptr<Vehicle>& vehicle);
    const std::vector<std::shared_ptr<Vehicle>>& vehicles() const { return vehicles_; }
    std::shared_ptr<Vehicle> findVehicleById(const std::string& vehicleId) const;
    // Registration currently holding this plate (pending, approved or blacklisted).
    std::shared_ptr<Vehicle> findVehicleByPlate(const std::string& plate) const;
    void addRequest(const std::shared_ptr<VehicleRegistrationRequest>& request);
    const std::vector<std::shared_ptr<VehicleRegistrationRequest>>& requests() const { return requests_; }
    std::shared_ptr<VehicleRegistrationRequest> findRequest(const std::string& requestId) const;

    // --- permits ----------------------------------------------------------------
    void addPermit(const std::shared_ptr<Permit>& permit);
    const std::vector<std::shared_ptr<Permit>>& permits() const { return permits_; }
    std::shared_ptr<Permit> findPermit(const std::string& permitId) const;
    std::shared_ptr<Permit> findPermitByQr(const std::string& qrCode) const;
    std::shared_ptr<UniversityPermit> findUniversityPermitByRfid(const std::string& cardId) const;
    std::shared_ptr<User> holderOf(const Permit& permit) const;   // nullptr for visitor permits

    // --- zones, spaces, sensors, gates ------------------------------------------
    void addZone(const std::shared_ptr<ParkingZone>& zone);
    const std::vector<std::shared_ptr<ParkingZone>>& zones() const { return zones_; }
    std::shared_ptr<ParkingZone> findZone(const std::string& zoneId) const;
    std::shared_ptr<ParkingSpace> findSpace(const std::string& spaceId) const;
    std::shared_ptr<ParkingZone> zoneOfSpace(const std::string& spaceId) const;

    void addSensor(const std::shared_ptr<ParkingSensor>& sensor);
    const std::vector<std::shared_ptr<ParkingSensor>>& sensors() const { return sensors_; }
    std::shared_ptr<ParkingSensor> sensorForSpace(const std::string& spaceId) const;
    void syncSensors();   // exactly one sensor per existing space
    bool isZoneFeedDelayed(const ParkingZone& zone) const;   // FR-22

    std::vector<std::shared_ptr<GateBarrier>> gates() const;
    std::shared_ptr<GateBarrier> findGate(const std::string& gateId) const;

    // --- occupancy (FR-20, FR-21) -------------------------------------------------
    void applySensorReading(const std::string& spaceId, const std::string& reading);
    // Assigns a space to an entering permit holder; nullptr + reason if refused.
    std::shared_ptr<ParkingSpace> recordEntry(ParkingZone& zone, const Permit& permit, std::string& reason);
    bool recordExit(const Permit& permit, std::string& reason);
    bool isInside(const std::string& permitId) const;
    const std::map<std::string, std::string>& activeParkings() const { return activeParkings_; }
    void setActiveParking(const std::string& permitId, const std::string& spaceId);

    // --- reservations ---------------------------------------------------------------
    void addReservation(const std::shared_ptr<Reservation>& reservation);
    const std::vector<std::shared_ptr<Reservation>>& reservations() const { return reservations_; }
    std::shared_ptr<Reservation> findReservation(const std::string& reservationId) const;

    // --- enforcement ------------------------------------------------------------------
    void addViolation(const std::shared_ptr<Violation>& violation);
    const std::vector<std::shared_ptr<Violation>>& violations() const { return violations_; }
    int countViolationsForPlate(const std::string& plate) const;
    std::vector<std::shared_ptr<Fine>> finesOf(const User& user) const;
    std::shared_ptr<Fine> findFine(const std::string& fineId) const;
    bool hasOverdueFines(const User& user) const;

    void addPayment(const std::shared_ptr<Payment>& payment);
    const std::vector<std::shared_ptr<Payment>>& payments() const { return payments_; }
    std::shared_ptr<Payment> findPayment(const std::string& paymentId) const;

    void addAlert(const std::shared_ptr<SecurityAlert>& alert);
    const std::vector<std::shared_ptr<SecurityAlert>>& alerts() const { return alerts_; }
    std::shared_ptr<SecurityAlert> findAlert(const std::string& alertId) const;
    // Creates and raises an alert in one step.
    std::shared_ptr<SecurityAlert> raiseAlert(const std::string& type, const std::string& description);

    // --- visitors ------------------------------------------------------------------------
    void addVisitor(const std::shared_ptr<Visitor>& visitor);
    void removeVisitor(const std::string& visitorId);
    const std::vector<std::shared_ptr<Visitor>>& visitors() const { return visitors_; }
    std::shared_ptr<Visitor> findVisitor(const std::string& visitorId) const;
    std::vector<std::shared_ptr<VisitorPermit>> visitorPermits() const;
    // Active visitor passes for `zone` whose period overlaps [from, to].
    int overlappingVisitorPasses(const ParkingZone& zone, Clock::TimePoint from, Clock::TimePoint to,
                                 const std::string& excludePermitId) const;

    // --- access log and reports ---------------------------------------------------------
    void appendAccessLog(const AccessLog& log);
    const std::vector<AccessLog>& accessLogs() const { return accessLogs_; }
    void addReport(const std::shared_ptr<Report>& report);
    const std::vector<std::shared_ptr<Report>>& reports() const { return reports_; }

    // --- notifications -----------------------------------------------------------------------
    std::shared_ptr<Notification> notifyUser(const std::shared_ptr<User>& user, const std::string& message,
                                             const std::string& channel);
    std::shared_ptr<Notification> notifyExternal(const std::string& recipient, const std::string& contact,
                                                 const std::string& message, const std::string& channel);
    const std::vector<OutboxEntry>& outbox() const { return outbox_; }
    void addOutboxEntry(const OutboxEntry& entry) { outbox_.push_back(entry); }

    // --- external systems / services ------------------------------------------------------------
    PaymentGateway& paymentGateway() { return paymentGateway_; }
    NavigationService& navigationService() { return navigationService_; }
    PermitVerifier& handheldVerifier() { return handheldVerifier_; }
    UniversityDirectory& directory() { return directory_; }
    const UniversityDirectory& directory() const { return directory_; }
    LoginAttemptTracker& loginTracker() { return loginTracker_; }
    const LoginAttemptTracker& loginTracker() const { return loginTracker_; }

    // --- time-driven rules ----------------------------------------------------------------------
    // Applies FR-30 (no-show release), overdue fines, permit suspension /
    // restoration (UC-07) and permit expiry. Returns a description of each change.
    std::vector<std::string> refresh();
    // Suspends or restores the user's permit according to overdue fines (FR-42).
    void syncPermitSuspension(const std::shared_ptr<User>& user);

private:
    static ParkingSystem* current_;

    std::map<std::string, int> idCounters_;
    std::vector<std::shared_ptr<User>> users_;
    std::vector<std::shared_ptr<UniversityManager>> managers_;
    std::map<std::string, std::string> managerPasswordHashes_;
    std::vector<std::shared_ptr<Vehicle>> vehicles_;
    std::vector<std::shared_ptr<VehicleRegistrationRequest>> requests_;
    std::vector<std::shared_ptr<Permit>> permits_;
    std::vector<std::shared_ptr<ParkingZone>> zones_;
    std::vector<std::shared_ptr<ParkingSensor>> sensors_;
    std::map<std::string, std::string> activeParkings_;   // permitId -> spaceId
    std::vector<std::shared_ptr<Reservation>> reservations_;
    std::vector<std::shared_ptr<Violation>> violations_;
    std::vector<std::shared_ptr<Payment>> payments_;
    std::vector<std::shared_ptr<SecurityAlert>> alerts_;
    std::vector<std::shared_ptr<Visitor>> visitors_;
    std::vector<AccessLog> accessLogs_;
    std::vector<std::shared_ptr<Report>> reports_;
    std::vector<OutboxEntry> outbox_;

    PaymentGateway paymentGateway_;
    NavigationService navigationService_;
    PermitVerifier handheldVerifier_;
    UniversityDirectory directory_;
    LoginAttemptTracker loginTracker_;
};
