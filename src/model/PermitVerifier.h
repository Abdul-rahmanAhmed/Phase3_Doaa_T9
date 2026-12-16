#pragma once
// ---------------------------------------------------------------------------
// Class diagram: PermitVerifier
// verifyByRFID / verifyByQR return the SAME permit record for one user
// (FR-17). Returns nullptr when no permit matches.
// Extras: resetFailedAttempts() after a successful scan, and
// getLastDenialReason() so the gate / guard screen can explain a denial.
// ---------------------------------------------------------------------------
#include <memory>
#include <string>

class Permit;
class ParkingZone;

class PermitVerifier {
public:
    explicit PermitVerifier(int failedAttemptLimit);
    ~PermitVerifier();

    std::shared_ptr<Permit> verifyByRFID(const std::string& cardId);
    std::shared_ptr<Permit> verifyByQR(const std::string& qrCode);
    bool checkRestrictions(Permit& permit, const ParkingZone& zone);
    void handleFailedAttempt(const std::string& credential);

    // FR-43: raises a security alert when an expired or revoked permit is
    // presented; returns true if an alert was raised.
    bool reportInvalidPermitUse(const Permit& permit, const std::string& where);

    void resetFailedAttempts() { failedAttempts_ = 0; }
    int getFailedAttempts() const { return failedAttempts_; }
    int getFailedAttemptLimit() const { return failedAttemptLimit_; }
    const std::string& getLastDenialReason() const { return lastDenialReason_; }

private:
    int failedAttempts_ = 0;
    int failedAttemptLimit_;
    std::string lastDenialReason_;
};
