#pragma once
// ---------------------------------------------------------------------------
// SimulationController  (EXTRA - MVC controller for the agreed in-app
// simulation of the external hardware): RFID/QR gate scanners, parking
// sensors, simulated time and the SMS/e-mail outbox.
// ---------------------------------------------------------------------------
#include <memory>
#include <string>
#include <vector>

#include "ControllerContext.h"

class GateBarrier;
class ParkingSensor;
struct OutboxEntry;

class SimulationController {
public:
    explicit SimulationController(ControllerContext& context);

    std::vector<std::shared_ptr<GateBarrier>> gates() const;
    OpResult scanEntry(const std::string& gateId, const std::string& credential, const std::string& method);
    OpResult scanExit(const std::string& gateId, const std::string& credential, const std::string& method);
    OpResult closeGate(const std::string& gateId);

    std::vector<std::shared_ptr<ParkingSensor>> sensorsOfZone(const std::string& zoneId) const;
    OpResult setSensorOnline(const std::string& sensorId, bool online);
    OpResult setVehiclePresent(const std::string& sensorId, bool present);

    // Simulated clock (to demonstrate grace periods, overdue fines, lock-outs).
    std::vector<std::string> advanceClock(int minutes);
    std::vector<std::string> resetClock();

    const std::vector<OutboxEntry>& outbox() const;
    // Credentials known to the system (handy drop-down for the scanner).
    std::vector<std::string> knownRfidCards() const;
    std::vector<std::string> knownQrCodes() const;

private:
    std::shared_ptr<ParkingSensor> findSensor(const std::string& sensorId) const;

    ControllerContext& context_;
};
