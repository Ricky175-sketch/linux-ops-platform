#include "collectors/LoadCollector.hpp"

#include <cstdlib>

#include <spdlog/spdlog.h>

#include "util/FileUtil.hpp"

namespace lops::collectors {

void LoadCollector::collect(model::MetricsSnapshot& out) {
    std::string content;
    if (!reader_.read("loadavg", content)) {
        spdlog::warn("读取 /proc/loadavg 失败");
        return;
    }
    const auto fields = util::splitFields(content);
    if (fields.size() < 3) {
        spdlog::warn("/proc/loadavg 格式异常");
        return;
    }
    try {
        out.cpu.load1 = std::stod(std::string(fields[0]));
        out.cpu.load5 = std::stod(std::string(fields[1]));
        out.cpu.load15 = std::stod(std::string(fields[2]));
    } catch (const std::exception&) {
        spdlog::warn("/proc/loadavg 解析失败");
    }
}

}  // namespace lops::collectors
