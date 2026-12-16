#pragma once
// ---------------------------------------------------------------------------
// Class diagram: <<abstract>> Permit
//
// isValid() is a template method: it asks the concrete subclass to
// validateAccess() at the current time (polymorphism).
//
// Extra state operations (from UC-07, FR-42, FR-45, UC-08):
//   suspend()   permit suspended because of overdue fines
//   activate()  reactivate / issue a pending visitor pass
//   renew(date) admin extends the expiry date
// ---------------------------------------------------------------------------
#include <string>

#include "support/Clock.h"

class Permit {
public:
    static inline const std::string kActive = "Active";
    static inline const std::string kPending = "Pending";
    static inline const std::string kSuspended = "Suspended";
    static inline const std::string kRevoked = "Revoked";
    static inline const std::string kExpired = "Expired";

    Permit(std::string permitId, Clock::TimePoint expiryDate);
    virtual ~Permit();

    virtual std::string getCredentialType() const = 0;
    virtual bool validateAccess(Clock::TimePoint at) const = 0;

    std::string generateQRCode();
    bool isValid() const;
    void revoke();
    void expire();

    void suspend();
    void activate();
    void renew(Clock::TimePoint newExpiry);

    const std::string& getPermitId() const { return permitId_; }
    const std::string& getQrCode() const { return qrCode_; }
    Clock::TimePoint getIssueDate() const { return issueDate_; }
    Clock::TimePoint getExpiryDate() const { return expiryDate_; }
    const std::string& getStatus() const { return status_; }

    // True when `token` has the Erkenly format and an intact signature.
    static bool hasValidQrSignature(const std::string& token);

protected:
    // Start of the access period encoded in the QR code (FR-34).
    virtual Clock::TimePoint validityStart() const { return issueDate_; }

    std::string permitId_;
    std::string qrCode_;
    Clock::TimePoint issueDate_;
    Clock::TimePoint expiryDate_;
    std::string status_;

    friend class JsonDataStore;
};
