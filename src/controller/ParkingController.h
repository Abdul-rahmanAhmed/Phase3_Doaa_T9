#pragma once
// ---------------------------------------------------------------------------
// ParkingController  (EXTRA - MVC controller)
// UC-04 View Real-Time Availability, View Map & Navigation (FR-21..FR-25),
// UC-05 Reserve Parking Space (FR-26..FR-30, SD-05).
// ---------------------------------------------------------------------------
#include <memory>
#include <string>
#include <vector>

#include "ControllerContext.h"
#include "support/Clock.h"

class AuthController;
class ParkingZone;
class ParkingSpace;
class Reservation;
class UniversityPermit;

class ParkingController {
public:
    ParkingController(ControllerContext& context, AuthController& auth);

    std::vector<std::shared_ptr<ParkingZone>> mapZones() const;         // every zone
    std::vector<std::shared_ptr<ParkingZone>> authorizedZones() const;  // FR-23
    bool isAuthorized(const ParkingZone& zone) const;
    bool isFeedDelayed(const ParkingZone& zone) const;                  // FR-22

    OpResult navigate(const std::string& zoneId, const std::string& fromLandmark, std::string& route) const;

    std::vector<std::shared_ptr<ParkingSpace>> reservableSpaces(const std::string& zoneId, Clock::TimePoint start,
                                                                Clock::TimePoint end) const;
    // spaceId empty = auto-assign the first free space (UC-05 step 2).
    OpResult reserve(const std::string& zoneId, const std::string& spaceId, Clock::TimePoint start,
                     Clock::TimePoint end);
    OpResult cancelReservation(const std::string& reservationId);
    std::vector<std::shared_ptr<Reservation>> myReservations() const;

    std::shared_ptr<UniversityPermit> myPermit() const;

private:
    ControllerContext& context_;
    AuthController& auth_;
};
