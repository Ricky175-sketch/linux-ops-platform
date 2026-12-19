#include "util/TimeUtil.hpp"

#include <array>

namespace lops::util {

std::string formatLocalTime(std::time_t t) {
    std::tm tmBuf{};
    if (::localtime_r(&t, &tmBuf) == nullptr)
        return {};
    std::array<char, 32> buf{};
    std::strftime(buf.data(), buf.size(), "%Y-%m-%d %H:%M:%S", &tmBuf);
    return buf.data();
}

}  // namespace lops::util
