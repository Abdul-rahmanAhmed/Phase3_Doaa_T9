#pragma once
// ---------------------------------------------------------------------------
// Class diagram: ParkingSpace   (ParkingSpace 1 -- * Reservation)
// Extra: refreshStatus() recomputes Free/Reserved after a reservation ends
// (state diagram "Reserve Parking Space": entry / releaseSpot()).
// ---------------------------------------------------------------------------
#include <memory>
#include <string>
#include <vector>

#include "support/Clock.h"

class Reservation;

class ParkingSpace {
public:
    static inline const std::string kFree = "Free";
    static inline const std::string kOccupied = "Occupied";
    static inline const std::string kReserved = "Reserved";

    ParkingSpace(std::string spaceId, std::string spaceNumber);
    ~ParkingSpace();

    void updateStatus(const std::string& status);
    bool isAvailable(Clock::TimePoint start, Clock::TimePoint end) const;

    void refreshStatus();

    const std::string& getSpaceId() const { return spaceId_; }
    const std::string& getSpaceNumber() const { return spaceNumber_; }
    const std::string& getStatus() const { return status_; }

    const std::vector<std::shared_ptr<Reservation>>& getReservations() const { return reservations_; }
    void addReservation(const std::shared_ptr<Reservation>& reservation);
    // The pending/active reservation of this space for `userId`, if any.
    std::shared_ptr<Reservation> currentReservationOf(const std::string& userId) const;
    bool hasOpenReservation() const;

private:
    std::string spaceId_;
    std::string spaceNumber_;
    std::string status_;

    std::vector<std::shared_ptr<Reservation>> reservations_;

    friend class JsonDataStore;
};
