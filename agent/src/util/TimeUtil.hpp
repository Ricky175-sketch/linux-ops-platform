#pragma once
#include <chrono>
#include <cstdint>
#include <ctime>
#include <string>

namespace lops::util {

// system_clock 时间点 -> Unix 毫秒
inline std::int64_t toEpochMs(std::chrono::system_clock::time_point tp) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(tp.time_since_epoch()).count();
}

inline std::int64_t nowEpochMs() {
    return toEpochMs(std::chrono::system_clock::now());
}

// steady_clock 时长 -> 秒（double）
inline double toSeconds(std::chrono::steady_clock::duration d) {
    return std::chrono::duration<double>(d).count();
}

// 格式化本地时间，如 "2026-12-18 12:00:00"
std::string formatLocalTime(std::time_t t);

}  // namespace lops::util
