#pragma once
// ---------------------------------------------------------------------------
// LoginAttemptTracker  (EXTRA support class)
//
// FR-04: "temporarily lock an account for 15 minutes after five consecutive
// unsuccessful login attempts".  The User class in the class diagram has no
// attribute for this, so the counter and the lock expiry live here
// (Single Responsibility) and are persisted with the rest of the data.
// ---------------------------------------------------------------------------
#include <map>
#include <string>

#include "Clock.h"

class LoginAttemptTracker {
public:
    struct Entry {
        int consecutiveFailures = 0;
        Clock::TimePoint lockedUntil{};
    };

    bool isLocked(const std::string& email) const;
    int remainingLockMinutes(const std::string& email) const;   // rounded up, 0 if not locked
    int failures(const std::string& email) const;

    // Returns true when this failure caused the account to become locked.
    bool recordFailure(const std::string& email);
    void recordSuccess(const std::string& email);

    // Persistence support.
    const std::map<std::string, Entry>& entries() const { return entries_; }
    void restore(const std::string& email, const Entry& entry);
    void clear() { entries_.clear(); }

private:
    static std::string key(const std::string& email);
    std::map<std::string, Entry> entries_;
};
