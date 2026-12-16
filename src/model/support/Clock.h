#pragma once
// ---------------------------------------------------------------------------
// Clock  (EXTRA support class - not in the Phase 2 class diagram)
//
// Every time-dependent rule in the system (permit expiry, fine due dates,
// the 20-minute reservation grace period, the 15-minute account lock ...)
// reads the current time through this class instead of calling
// std::chrono::system_clock::now() directly.  That lets the in-app
// simulator (and the automated tests) move time forward to demonstrate
// those rules without waiting in real time.
// ---------------------------------------------------------------------------
#include <chrono>
#include <string>

class Clock {
public:
    using TimePoint = std::chrono::system_clock::time_point;

    // Real time + the simulation offset.
    static TimePoint now();

    // Simulation controls.
    static void advance(std::chrono::minutes minutes);
    static void setOffset(std::chrono::seconds offset);
    static std::chrono::seconds offset();
    static void reset();

    // Conversions used by persistence and display.
    static long long toEpochSeconds(TimePoint tp);
    static TimePoint fromEpochSeconds(long long seconds);
    static std::string format(TimePoint tp);          // "YYYY-MM-DD HH:MM" (local time)
    static int localHour(TimePoint tp);                // 0..23 (local time)

private:
    static std::chrono::seconds offset_;
};
