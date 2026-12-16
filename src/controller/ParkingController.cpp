#include "ParkingController.h"

#include "AuthController.h"
#include "Notification.h"
#include "ParkingSpace.h"
#include "ParkingSystem.h"
#include "ParkingZone.h"
#include "Reservation.h"
#include "UniversityPermit.h"
#include "User.h"
#include "support/DomainError.h"

ParkingController::ParkingController(ControllerContext& context, AuthController& auth)
    : context_(context), auth_(auth) {}

std::vector<std::shared_ptr<ParkingZone>> ParkingController::mapZones() const {
    const auto user = auth_.currentUser();
    return user ? user->viewParkingMap() : context_.system().zones();
}

std::vector<std::shared_ptr<ParkingZone>> ParkingController::authorizedZones() const {
    const auto user = auth_.currentUser();
    return user ? user->viewZoneAvailability() : std::vector<std::shared_ptr<ParkingZone>>{};
}

bool ParkingController::isAuthorized(const ParkingZone& zone) const {
    const auto user = auth_.currentUser();
    return user && user->isAuthorizedForZone(zone);
}

bool ParkingController::isFeedDelayed(const ParkingZone& zone) const { return context_.system().isZoneFeedDelayed(zone); }

OpResult ParkingController::navigate(const std::string& zoneId, const std::string& fromLandmark,
                                     std::string& route) const {
    const auto user = auth_.currentUser();
    if (!user) return OpResult::failure("Please log in first.");
    try {
        route = user->requestNavigation(zoneId);   // authorization check (FR-24)
        if (!fromLandmark.empty() && fromLandmark != "Main Gate") {
            const auto zone = context_.system().findZone(zoneId);
            route = context_.system().navigationService().getRoute(fromLandmark, *zone);
        }
        return OpResult::success();
    } catch (const DomainError& error) {
        route.clear();
        return OpResult::failure(error.what());
    }
}

std::vector<std::shared_ptr<ParkingSpace>> ParkingController::reservableSpaces(const std::string& zoneId,
                                                                               Clock::TimePoint start,
                                                                               Clock::TimePoint end) const {
    std::vector<std::shared_ptr<ParkingSpace>> result;
    const auto zone = context_.system().findZone(zoneId);
    if (!zone) return result;
    for (const auto& space : zone->getSpaces())
        if (space->isAvailable(start, end)) result.push_back(space);
    return result;
}

OpResult ParkingController::reserve(const std::string& zoneId, const std::string& spaceId, Clock::TimePoint start,
                                    Clock::TimePoint end) {
    const auto user = auth_.currentUser();
    if (!user) return OpResult::failure("Please log in first.");
    std::string chosen = spaceId;
    if (chosen.empty()) {
        const auto spaces = reservableSpaces(zoneId, start, end);
        if (spaces.empty()) return OpResult::failure("No space in this zone is free for that period.");
        chosen = spaces.front()->getSpaceId();
    }
    try {
        const auto reservation = user->reserveSpace(chosen, start, end);
        context_.commit();
        const auto space = reservation->getSpace();
        return OpResult::success("Reservation confirmed.\nConfirmation code: " + reservation->getReservationId() +
                                 "\nSpace: " + (space ? space->getSpaceNumber() : std::string("?")) + "\nFrom " +
                                 Clock::format(start) + " to " + Clock::format(end));
    } catch (const DomainError& error) {
        return OpResult::failure(error.what());
    }
}

OpResult ParkingController::cancelReservation(const std::string& reservationId) {
    const auto user = auth_.currentUser();
    if (!user) return OpResult::failure("Please log in first.");
    for (const auto& reservation : user->getReservations()) {
        if (reservation->getReservationId() != reservationId) continue;
        if (reservation->getStatus() != Reservation::kReserved)
            return OpResult::failure("Only reservations in the Reserved state can be cancelled.");
        reservation->cancel();
        if (const auto space = reservation->getSpace()) space->refreshStatus();
        context_.system().notifyUser(user, "Reservation " + reservationId + " was cancelled.", Notification::kPortal);
        context_.commit();
        return OpResult::success("Reservation " + reservationId + " cancelled and the space released.");
    }
    return OpResult::failure("Reservation not found.");
}

std::vector<std::shared_ptr<Reservation>> ParkingController::myReservations() const {
    const auto user = auth_.currentUser();
    return user ? user->getReservations() : std::vector<std::shared_ptr<Reservation>>{};
}

std::shared_ptr<UniversityPermit> ParkingController::myPermit() const {
    const auto user = auth_.currentUser();
    return user ? user->getPermit() : nullptr;
}
