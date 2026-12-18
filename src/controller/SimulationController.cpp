#include "SimulationController.h"

#include "GateBarrier.h"
#include "ParkingSensor.h"
#include "ParkingSpace.h"
#include "ParkingSystem.h"
#include "ParkingZone.h"
#include "Permit.h"
#include "User.h"
#include "support/Clock.h"
#include "support/TextUtil.h"

SimulationController::SimulationController(ControllerContext& context) : context_(context) {}

std::vector<std::shared_ptr<GateBarrier>> SimulationController::gates() const { return context_.system().gates(); }

OpResult SimulationController::scanEntry(const std::string& gateId, const std::string& credential,
                                         const std::string& method) {
    const auto gate = context_.system().findGate(gateId);
    if (!gate) return OpResult::failure("Select a gate.");
    if (TextUtil::trim(credential).empty()) return OpResult::failure("Scan or enter a credential first.");
    const bool granted = gate->scanCredential(credential, method);
    context_.commit();
    return {granted, gate->getLastMessage()};
}

OpResult SimulationController::scanExit(const std::string& gateId, const std::string& credential,
                                        const std::string& method) {
    const auto gate = context_.system().findGate(gateId);
    if (!gate) return OpResult::failure("Select a gate.");
    if (TextUtil::trim(credential).empty()) return OpResult::failure("Scan or enter a credential first.");
    const bool recorded = gate->scanExit(credential, method);
    context_.commit();
    return {recorded, gate->getLastMessage()};
}

OpResult SimulationController::closeGate(const std::string& gateId) {
    const auto gate = context_.system().findGate(gateId);
    if (!gate) return OpResult::failure("Select a gate.");
    gate->closeGate();
    context_.commit();
    return OpResult::success("Gate " + gateId + " closed.");
}

std::vector<std::shared_ptr<ParkingSensor>> SimulationController::sensorsOfZone(const std::string& zoneId) const {
    std::vector<std::shared_ptr<ParkingSensor>> result;
    const auto zone = context_.system().findZone(zoneId);
    if (!zone) return result;
    for (const auto& space : zone->getSpaces())
        if (auto sensor = context_.system().sensorForSpace(space->getSpaceId())) result.push_back(sensor);
    return result;
}

std::shared_ptr<ParkingSensor> SimulationController::findSensor(const std::string& sensorId) const {
    for (const auto& sensor : context_.system().sensors())
        if (sensor->getSensorId() == sensorId) return sensor;
    return nullptr;
}

OpResult SimulationController::setSensorOnline(const std::string& sensorId, bool online) {
    const auto sensor = findSensor(sensorId);
    if (!sensor) return OpResult::failure("Sensor not found.");
    sensor->setOnline(online);
    context_.commit();
    return OpResult::success("Sensor " + sensorId + (online ? " is back online." : " went offline."));
}

OpResult SimulationController::setVehiclePresent(const std::string& sensorId, bool present) {
    const auto sensor = findSensor(sensorId);
    if (!sensor) return OpResult::failure("Sensor not found.");
    sensor->simulateVehiclePresence(present);
    sensor->sendReading();   // ignored while the sensor is offline (FR-22)
    context_.commit();
    return OpResult::success(sensor->isOnline() ? "Reading sent." : "Sensor offline - reading not delivered.");
}

std::vector<std::string> SimulationController::advanceClock(int minutes) {
    Clock::advance(std::chrono::minutes(minutes));
    auto changes = context_.system().refresh();
    context_.commit();
    return changes;
}

std::vector<std::string> SimulationController::resetClock() {
    Clock::reset();
    auto changes = context_.system().refresh();
    context_.commit();
    return changes;
}

const std::vector<OutboxEntry>& SimulationController::outbox() const { return context_.system().outbox(); }

std::vector<std::string> SimulationController::knownRfidCards() const {
    std::vector<std::string> cards;
    for (const auto& user : context_.system().users())
        if (!user->getRfidCardId().empty()) cards.push_back(user->getRfidCardId());
    return cards;
}

std::vector<std::string> SimulationController::knownQrCodes() const {
    std::vector<std::string> codes;
    for (const auto& permit : context_.system().permits())
        if (!permit->getQrCode().empty()) codes.push_back(permit->getQrCode());
    return codes;
}
