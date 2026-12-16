// Implementation of the parking-infrastructure classes of the class diagram:
// ParkingZone, ParkingSpace, Reservation, ParkingSensor, NavigationService.
#include "NavigationService.h"
#include "ParkingSensor.h"
#include "ParkingSpace.h"
#include "ParkingSystem.h"
#include "ParkingZone.h"
#include "Reservation.h"
#include "User.h"
#include "GateBarrier.h"
#include "support/ParkingRules.h"
#include "support/TextUtil.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iterator>
#include <sstream>
#include <utility>

// ============================================================== ParkingZone ==
ParkingZone::ParkingZone(std::string zoneId, std::string name, int capacity)
    : zoneId_(std::move(zoneId)), name_(std::move(name)), capacity_(std::max(0, capacity)) {
    for (int number = 1; number <= capacity_; ++number) {
        std::ostringstream label;
        label << std::setw(2) << std::setfill('0') << number;
        spaces_.push_back(std::make_shared<ParkingSpace>(makeSpaceId(number), label.str()));
    }
}

ParkingZone::~ParkingZone() = default;

std::string ParkingZone::makeSpaceId(int number) const {
    std::ostringstream id;
    id << zoneId_ << "-S" << std::setw(2) << std::setfill('0') << number;
    return id.str();
}

int ParkingZone::getReservedSpaces() const {
    return static_cast<int>(std::count_if(spaces_.begin(), spaces_.end(), [](const std::shared_ptr<ParkingSpace>& s) {
        return s->getStatus() == ParkingSpace::kReserved;
    }));
}

int ParkingZone::getAvailableSpaces() const {
    return std::max(0, capacity_ - occupiedCount_ - getReservedSpaces());
}

int ParkingZone::getOccupiedSpaces() const { return occupiedCount_; }

void ParkingZone::updateOccupancy(int delta) {
    occupiedCount_ = std::clamp(occupiedCount_ + delta, 0, capacity_);
}

bool ParkingZone::updateCapacity(int newCapacity) {
    if (newCapacity < 1) return false;
    if (newCapacity > capacity_) {
        for (int number = capacity_ + 1; number <= newCapacity; ++number) {
            std::ostringstream label;
            label << std::setw(2) << std::setfill('0') << number;
            spaces_.push_back(std::make_shared<ParkingSpace>(makeSpaceId(number), label.str()));
        }
    } else if (newCapacity < capacity_) {
        // Only free, unreserved spaces at the end of the zone can be removed.
        for (int index = capacity_ - 1; index >= newCapacity; --index) {
            const auto& space = spaces_[static_cast<std::size_t>(index)];
            if (space->getStatus() != ParkingSpace::kFree || space->hasOpenReservation()) return false;
        }
        spaces_.resize(static_cast<std::size_t>(newCapacity));
    }
    capacity_ = newCapacity;
    occupiedCount_ = std::min(occupiedCount_, capacity_);
    return true;
}

void ParkingZone::setAccessRules(const std::vector<std::string>& categories) {
    allowedCategories_.clear();
    for (const auto& category : categories) {
        const std::string value = TextUtil::trim(category);
        if (!value.empty() && !allowsCategory(value)) allowedCategories_.push_back(value);
    }
}

bool ParkingZone::allowsCategory(const std::string& category) const {
    return std::find(allowedCategories_.begin(), allowedCategories_.end(), category) != allowedCategories_.end();
}

bool ParkingZone::isAccessibleBy(const User& user) const { return allowsCategory(user.getCategory()); }

void ParkingZone::setLocation(double latitude, double longitude) {
    latitude_ = latitude;
    longitude_ = longitude;
}

std::string ParkingZone::getStatusLabel() const {
    if (capacity_ == 0 || getAvailableSpaces() == 0) return "Full";
    const double used = static_cast<double>(capacity_ - getAvailableSpaces()) / capacity_;
    return used >= ParkingRules::kNearlyFullRatio ? "Nearly Full" : "Available";
}

std::shared_ptr<ParkingSpace> ParkingZone::findSpace(const std::string& spaceId) const {
    for (const auto& space : spaces_)
        if (space->getSpaceId() == spaceId) return space;
    return nullptr;
}

void ParkingZone::addGate(const std::shared_ptr<GateBarrier>& gate) {
    gates_.push_back(gate);
    gate->setZone(shared_from_this());
}

// ============================================================= ParkingSpace ==
ParkingSpace::ParkingSpace(std::string spaceId, std::string spaceNumber)
    : spaceId_(std::move(spaceId)), spaceNumber_(std::move(spaceNumber)), status_(kFree) {}

ParkingSpace::~ParkingSpace() = default;

void ParkingSpace::updateStatus(const std::string& status) { status_ = status; }

bool ParkingSpace::isAvailable(Clock::TimePoint start, Clock::TimePoint end) const {
    if (status_ == kOccupied) return false;   // UC-05 step 3: the spot must be unoccupied
    for (const auto& reservation : reservations_)
        if (reservation->isOpen() && reservation->overlapsWith(start, end)) return false;   // FR-28
    return true;
}

void ParkingSpace::refreshStatus() {
    if (status_ == kOccupied) return;
    status_ = hasOpenReservation() ? kReserved : kFree;
}

void ParkingSpace::addReservation(const std::shared_ptr<Reservation>& reservation) {
    reservations_.push_back(reservation);
}

std::shared_ptr<Reservation> ParkingSpace::currentReservationOf(const std::string& userId) const {
    for (const auto& reservation : reservations_) {
        const auto user = reservation->getUser();
        if (reservation->isOpen() && user && user->getUserId() == userId) return reservation;
    }
    return nullptr;
}

bool ParkingSpace::hasOpenReservation() const {
    return std::any_of(reservations_.begin(), reservations_.end(),
                       [](const std::shared_ptr<Reservation>& r) { return r->isOpen(); });
}

// ============================================================== Reservation ==
Reservation::Reservation(std::string reservationId, Clock::TimePoint start, Clock::TimePoint end)
    : reservationId_(std::move(reservationId)), startTime_(start), endTime_(end), status_(kPending) {}

Reservation::~Reservation() = default;

bool Reservation::create() {
    if (status_ != kPending || endTime_ <= startTime_) return false;
    status_ = kReserved;
    return true;
}

void Reservation::cancel() {
    if (status_ == kPending || status_ == kReserved) status_ = kCancelled;
}

bool Reservation::overlapsWith(Clock::TimePoint start, Clock::TimePoint end) const {
    return startTime_ < end && start < endTime_;
}

void Reservation::activate() {
    if (status_ == kReserved) status_ = kActive;
}

void Reservation::complete() {
    if (status_ == kActive) status_ = kCompleted;
}

void Reservation::expire() {
    if (status_ == kReserved) status_ = kExpired;
}

bool Reservation::isNoShow(Clock::TimePoint now) const {
    return status_ == kReserved && now > startTime_ + std::chrono::minutes(ParkingRules::kReservationGraceMinutes);
}

// ============================================================ ParkingSensor ==
ParkingSensor::ParkingSensor(std::string sensorId) : sensorId_(std::move(sensorId)), sensorStatus_(kOnline) {}

ParkingSensor::~ParkingSensor() = default;

std::string ParkingSensor::detectStatus() const {
    return vehiclePresent_ ? ParkingSpace::kOccupied : ParkingSpace::kFree;
}

void ParkingSensor::sendReading() {
    if (!isOnline()) return;   // FR-22: no live data while the feed is down
    lastReadingTime_ = Clock::now();
    if (const auto space = space_.lock()) ParkingSystem::current().applySensorReading(space->getSpaceId(), detectStatus());
}

bool ParkingSensor::isOnline() const { return sensorStatus_ == kOnline; }

void ParkingSensor::setOnline(bool online) {
    sensorStatus_ = online ? kOnline : kOffline;
    if (online) sendReading();   // re-synchronise when the feed returns
}

// ======================================================== NavigationService ==
namespace {
const NavigationService::Landmark kLandmarks[] = {
    {"Main Gate", 30.02720, 31.20900},
    {"Faculty of Computers & AI", 30.02590, 31.20730},
    {"Faculty of Engineering", 30.02650, 31.21130},
    {"Central Library", 30.02850, 31.20600},
    {"Administration Building", 30.02830, 31.20830},
};

constexpr double kPi = 3.14159265358979323846;
constexpr double kEarthRadiusMeters = 6371000.0;

double toRadians(double degrees) { return degrees * kPi / 180.0; }

std::string compassDirection(double bearingDegrees) {
    static const char* names[] = {"north", "north-east", "east", "south-east",
                                  "south", "south-west", "west", "north-west"};
    const int index = static_cast<int>(std::lround(bearingDegrees / 45.0)) % 8;
    return names[index];
}
} // namespace

NavigationService::NavigationService(std::string serviceName) : serviceName_(std::move(serviceName)) {}

NavigationService::~NavigationService() = default;

std::vector<NavigationService::Landmark> NavigationService::landmarks() {
    return {std::begin(kLandmarks), std::end(kLandmarks)};
}

std::string NavigationService::getRoute(const std::string& userLocation, const ParkingZone& zone) const {
    const NavigationService::Landmark* origin = &kLandmarks[0];
    for (const auto& landmark : kLandmarks)
        if (userLocation == landmark.name) origin = &landmark;

    const double lat1 = toRadians(origin->latitude);
    const double lat2 = toRadians(zone.getLatitude());
    const double dLat = lat2 - lat1;
    const double dLon = toRadians(zone.getLongitude() - origin->longitude);

    const double a = std::sin(dLat / 2) * std::sin(dLat / 2) +
                     std::cos(lat1) * std::cos(lat2) * std::sin(dLon / 2) * std::sin(dLon / 2);
    const double distance = 2 * kEarthRadiusMeters * std::atan2(std::sqrt(a), std::sqrt(1 - a));

    const double y = std::sin(dLon) * std::cos(lat2);
    const double x = std::cos(lat1) * std::sin(lat2) - std::sin(lat1) * std::cos(lat2) * std::cos(dLon);
    const double bearing = std::fmod(std::atan2(y, x) * 180.0 / kPi + 360.0, 360.0);
    const int drivingSeconds = static_cast<int>(distance / 4.2);   // ~15 km/h on campus roads

    std::ostringstream route;
    route << "Route from " << origin->name << " to " << zone.getName() << ":\n"
          << "  1. Head " << compassDirection(bearing) << " along the campus ring road.\n"
          << "  2. Continue for about " << static_cast<int>(std::lround(distance / 10.0) * 10) << " m (~"
          << std::max(1, (drivingSeconds + 59) / 60) << " min at campus speed).\n"
          << "  3. Enter through the zone gate and follow the signs to a free space.\n"
          << "Destination: " << std::fixed << std::setprecision(5) << zone.getLatitude() << ", "
          << zone.getLongitude() << "  (" << serviceName_ << ")";
    return route.str();
}
