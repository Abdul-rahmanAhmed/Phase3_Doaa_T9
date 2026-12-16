#pragma once
// ---------------------------------------------------------------------------
// Class diagram: <<abstract>> User
//
// Implementation notes (see docs/DESIGN.md, "Deviations"):
//  * register() is a reserved C++ keyword, so the operation is named
//    registerAccount().
//  * submitVehicleRegistration() also takes `make` and `licenseDocRef`
//    because FR-07 requires the make and the uploaded license document.
//  * payFines() is an extra overload of payFine() so several fines can be
//    settled in one transaction (FR-42 / UC-07 "one or more fines").
//  * Operations that return an entity return std::shared_ptr so the caller
//    gets the very object stored in the system (entity identity).
//  * loggedIn_ is a transient (not persisted) flag that backs login/logout.
// ---------------------------------------------------------------------------
#include <memory>
#include <string>
#include <vector>

#include "support/Clock.h"

class ParkingZone;
class Vehicle;
class VehicleRegistrationRequest;
class Reservation;
class Fine;
class Payment;
class Notification;
class UniversityPermit;

class User : public std::enable_shared_from_this<User> {
public:
    User(std::string userId, std::string universityId, std::string email);
    virtual ~User();

    // --- abstract operations (polymorphism) ---------------------------------
    virtual std::string getCategory() const = 0;
    virtual bool isAuthorizedForZone(const ParkingZone& zone) const = 0;

    // --- account operations (UC-01, FR-01..FR-06) ---------------------------
    bool registerAccount(const std::string& universityId, const std::string& email,
                         const std::string& password);
    bool verifyIdentity();
    bool login(const std::string& email, const std::string& password);
    void logout();
    bool resetPassword(const std::string& newPassword);

    // --- parking services ----------------------------------------------------
    std::shared_ptr<VehicleRegistrationRequest> submitVehicleRegistration(
        const std::string& plate, const std::string& make, const std::string& model,
        const std::string& color, const std::string& licenseDocRef);
    std::vector<std::shared_ptr<ParkingZone>> viewParkingMap() const;
    std::vector<std::shared_ptr<ParkingZone>> viewZoneAvailability() const;
    std::string requestNavigation(const std::string& zoneId) const;
    std::shared_ptr<Reservation> reserveSpace(const std::string& spaceId, Clock::TimePoint start,
                                              Clock::TimePoint end);
    std::vector<std::shared_ptr<Fine>> viewFines() const;
    std::shared_ptr<Payment> payFine(const std::string& fineId, const std::string& method);
    std::shared_ptr<Payment> payFines(const std::vector<std::string>& fineIds,
                                      const std::string& method);

    // --- encapsulated attribute access --------------------------------------
    const std::string& getUserId() const { return userId_; }
    const std::string& getUniversityId() const { return universityId_; }
    const std::string& getFullName() const { return fullName_; }
    const std::string& getEmail() const { return email_; }
    const std::string& getPhone() const { return phone_; }
    const std::string& getRfidCardId() const { return rfidCardId_; }
    const std::string& getAccountStatus() const { return accountStatus_; }
    bool isActive() const { return accountStatus_ == kActive; }
    bool isLoggedIn() const { return loggedIn_; }

    void setFullName(const std::string& name) { fullName_ = name; }
    void setPhone(const std::string& phone) { phone_ = phone; }
    void setRfidCardId(const std::string& cardId) { rfidCardId_ = cardId; }
    void setAccountStatus(const std::string& status) { accountStatus_ = status; }

    // --- associations ----------------------------------------------------------
    const std::vector<std::shared_ptr<Vehicle>>& getVehicles() const { return vehicles_; }
    void addVehicle(const std::shared_ptr<Vehicle>& vehicle);
    const std::vector<std::shared_ptr<Notification>>& getNotifications() const { return notifications_; }
    void addNotification(const std::shared_ptr<Notification>& notification);
    const std::vector<std::shared_ptr<Reservation>>& getReservations() const { return reservations_; }
    void addReservation(const std::shared_ptr<Reservation>& reservation);

    // The user's single university permit (shared by all approved vehicles).
    std::shared_ptr<UniversityPermit> getPermit() const;
    int countActiveVehicles() const;     // pending + approved (counts toward FR-09)

    // Account status values.
    static inline const std::string kPendingVerification = "PendingVerification";
    static inline const std::string kActive = "Active";
    static inline const std::string kSuspended = "Suspended";
    static inline const std::string kDeactivated = "Deactivated";

protected:
    std::string userId_;
    std::string universityId_;
    std::string fullName_;
    std::string email_;
    std::string phone_;
    std::string passwordHash_;
    std::string rfidCardId_;
    std::string accountStatus_;

private:
    static bool isStrongPassword(const std::string& password);

    std::vector<std::shared_ptr<Vehicle>> vehicles_;
    std::vector<std::shared_ptr<Notification>> notifications_;
    std::vector<std::shared_ptr<Reservation>> reservations_;
    bool loggedIn_ = false;

    friend class JsonDataStore;
};
