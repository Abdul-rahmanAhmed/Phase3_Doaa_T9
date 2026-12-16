#pragma once
// ---------------------------------------------------------------------------
// Class diagram: GateBarrier
//   ParkingZone <>-- GateBarrier (aggregation), GateBarrier ..> PermitVerifier,
//   GateBarrier --> AccessLog
// scanCredential() implements SD-01 "Verify Permit and Control Gate".
// Extra: scanExit() records the exit event required by FR-20.
// ---------------------------------------------------------------------------
#include <memory>
#include <string>

class ParkingZone;
class PermitVerifier;

class GateBarrier {
public:
    static inline const std::string kOpen = "Open";
    static inline const std::string kClosed = "Closed";

    GateBarrier(std::string gateId, std::string location);
    ~GateBarrier();

    bool scanCredential(const std::string& credential, const std::string& method);
    void openGate();
    void closeGate();

    bool scanExit(const std::string& credential, const std::string& method);

    const std::string& getGateId() const { return gateId_; }
    const std::string& getLocation() const { return location_; }
    const std::string& getGateStatus() const { return gateStatus_; }
    const std::string& getLastMessage() const { return lastMessage_; }

    std::shared_ptr<ParkingZone> getZone() const { return zone_.lock(); }
    void setZone(const std::shared_ptr<ParkingZone>& zone) { zone_ = zone; }
    PermitVerifier& getVerifier() { return *verifier_; }

private:
    std::string gateId_;
    std::string location_;
    std::string gateStatus_;
    std::string lastMessage_;   // human-readable result of the last scan

    std::weak_ptr<ParkingZone> zone_;
    std::shared_ptr<PermitVerifier> verifier_;

    friend class JsonDataStore;
};
