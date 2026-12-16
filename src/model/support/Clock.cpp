#include "Clock.h"

#include <ctime>
#include <iomanip>
#include <sstream>

std::chrono::seconds Clock::offset_{0};

namespace {
std::tm toLocalTm(std::time_t t) {
    std::tm result{};
#if defined(_WIN32)
    localtime_s(&result, &t);
#else
    localtime_r(&t, &result);
#endif
    return result;
}
} // namespace

Clock::TimePoint Clock::now() {
    return std::chrono::system_clock::now() + offset_;
}

void Clock::advance(std::chrono::minutes minutes) {
    offset_ += std::chrono::duration_cast<std::chrono::seconds>(minutes);
}

void Clock::setOffset(std::chrono::seconds offset) { offset_ = offset; }

std::chrono::seconds Clock::offset() { return offset_; }

void Clock::reset() { offset_ = std::chrono::seconds{0}; }

long long Clock::toEpochSeconds(TimePoint tp) {
    return std::chrono::duration_cast<std::chrono::seconds>(tp.time_since_epoch()).count();
}

Clock::TimePoint Clock::fromEpochSeconds(long long seconds) {
    return TimePoint(std::chrono::seconds(seconds));
}

std::string Clock::format(TimePoint tp) {
    const std::time_t t = std::chrono::system_clock::to_time_t(tp);
    const std::tm local = toLocalTm(t);
    std::ostringstream out;
    out << std::put_time(&local, "%Y-%m-%d %H:%M");
    return out.str();
}

int Clock::localHour(TimePoint tp) {
    const std::time_t t = std::chrono::system_clock::to_time_t(tp);
    return toLocalTm(t).tm_hour;
}
