#include "LoginAttemptTracker.h"

#include "ParkingRules.h"
#include "TextUtil.h"

std::string LoginAttemptTracker::key(const std::string& email) {
    return TextUtil::toLower(TextUtil::trim(email));
}

bool LoginAttemptTracker::isLocked(const std::string& email) const {
    const auto it = entries_.find(key(email));
    return it != entries_.end() && Clock::now() < it->second.lockedUntil;
}

int LoginAttemptTracker::remainingLockMinutes(const std::string& email) const {
    if (!isLocked(email)) return 0;
    const auto remaining = entries_.at(key(email)).lockedUntil - Clock::now();
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(remaining).count();
    return static_cast<int>((seconds + 59) / 60);
}

int LoginAttemptTracker::failures(const std::string& email) const {
    const auto it = entries_.find(key(email));
    return it == entries_.end() ? 0 : it->second.consecutiveFailures;
}

bool LoginAttemptTracker::recordFailure(const std::string& email) {
    Entry& entry = entries_[key(email)];
    ++entry.consecutiveFailures;
    if (entry.consecutiveFailures >= ParkingRules::kMaxFailedLogins) {
        entry.lockedUntil = Clock::now() + std::chrono::minutes(ParkingRules::kLockMinutes);
        entry.consecutiveFailures = 0;   // a fresh count starts after the lock period
        return true;
    }
    return false;
}

void LoginAttemptTracker::recordSuccess(const std::string& email) { entries_.erase(key(email)); }

void LoginAttemptTracker::restore(const std::string& email, const Entry& entry) {
    entries_[key(email)] = entry;
}
