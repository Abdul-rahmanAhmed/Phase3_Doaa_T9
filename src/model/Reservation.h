#pragma once
// ---------------------------------------------------------------------------
// Class diagram: Reservation
// Extra transitions from the "Reserve Parking Space" state diagram:
//   activate()  Reserved -> Active     (parkingTimeStarts: user entered gate)
//   complete()  Active   -> Completed  (releaseSpace: user left)
//   expire()    Reserved -> Expired    (gracePeriodExpired)
// The reservation ID doubles as the confirmation code (FR-29).
// ---------------------------------------------------------------------------
#include <memory>
#include <string>

#include "support/Clock.h"

class ParkingSpace;
class User;

class Reservation {
public:
    static inline const std::string kPending = "Pending";
    static inline const std::string kReserved = "Reserved";
    static inline const std::string kActive = "Active";
    static inline const std::string kCompleted = "Completed";
    static inline const std::string kCancelled = "Cancelled";
    static inline const std::string kExpired = "Expired";

    Reservation(std::string reservationId, Clock::TimePoint start, Clock::TimePoint end);
    ~Reservation();

    bool create();
    void cancel();
    bool overlapsWith(Clock::TimePoint start, Clock::TimePoint end) const;

    void activate();
    void complete();
    void expire();

    // Reserved or Active reservations still hold their space.
    bool isOpen() const { return status_ == kReserved || status_ == kActive; }
    // FR-30: no-show after the grace period.
    bool isNoShow(Clock::TimePoint now) const;

    const std::string& getReservationId() const { return reservationId_; }
    Clock::TimePoint getStartTime() const { return startTime_; }
    Clock::TimePoint getEndTime() const { return endTime_; }
    const std::string& getStatus() const { return status_; }

    std::shared_ptr<ParkingSpace> getSpace() const { return space_.lock(); }
    void setSpace(const std::shared_ptr<ParkingSpace>& space) { space_ = space; }
    std::shared_ptr<User> getUser() const { return user_.lock(); }
    void setUser(const std::shared_ptr<User>& user) { user_ = user; }

private:
    std::string reservationId_;
    Clock::TimePoint startTime_;
    Clock::TimePoint endTime_;
    std::string status_;

    std::weak_ptr<ParkingSpace> space_;
    std::weak_ptr<User> user_;

    friend class JsonDataStore;
};
