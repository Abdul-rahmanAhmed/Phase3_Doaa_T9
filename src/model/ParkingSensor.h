#pragma once
// ---------------------------------------------------------------------------
// Class diagram: ParkingSensor   (ParkingSensor -- monitors --> ParkingSpace)
// Physical sensors are out of scope, so the in-app simulator drives them:
//   simulateVehiclePresence(bool)  what the sensor physically "sees"
//   setOnline(bool)                feed available / lost (FR-22)
// ---------------------------------------------------------------------------
#include <memory>
#include <string>

#include "support/Clock.h"

class ParkingSpace;

class ParkingSensor {
public:
    static inline const std::string kOnline = "Online";
    static inline const std::string kOffline = "Offline";

    explicit ParkingSensor(std::string sensorId);
    ~ParkingSensor();

    std::string detectStatus() const;   // "Occupied" | "Free"
    void sendReading();                 // pushes the reading to the monitored space
    bool isOnline() const;

    // simulation hooks
    void simulateVehiclePresence(bool present) { vehiclePresent_ = present; }
    bool isVehiclePresent() const { return vehiclePresent_; }
    void setOnline(bool online);

    const std::string& getSensorId() const { return sensorId_; }
    const std::string& getSensorStatus() const { return sensorStatus_; }
    Clock::TimePoint getLastReadingTime() const { return lastReadingTime_; }

    std::shared_ptr<ParkingSpace> getSpace() const { return space_.lock(); }
    void setSpace(const std::shared_ptr<ParkingSpace>& space) { space_ = space; }

private:
    std::string sensorId_;
    std::string sensorStatus_;
    Clock::TimePoint lastReadingTime_{};
    bool vehiclePresent_ = false;

    std::weak_ptr<ParkingSpace> space_;

    friend class JsonDataStore;
};
