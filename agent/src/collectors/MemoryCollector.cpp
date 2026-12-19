#include "collectors/MemoryCollector.hpp"

#include <algorithm>

#include <spdlog/spdlog.h>

namespace lops::collectors {

void MemoryCollector::collect(model::MetricsSnapshot& out) {
    std::string content;
    if (!reader_.read("meminfo", content)) {
        spdlog::warn("读取 /proc/meminfo 失败");
        return;
    }
    const auto kv = parseKiloByteFile(content);
    auto get = [&kv](const char* key, std::uint64_t fallback = 0) -> std::uint64_t {
        auto it = kv.find(key);
        return it == kv.end() ? fallback : it->second;
    };

    auto& m = out.memory;
    m.totalBytes = get("MemTotal");
    m.freeBytes = get("MemFree");
    m.availableBytes = get("MemAvailable", m.freeBytes);
    m.buffersBytes = get("Buffers");
    // 可回收的 slab 页（SReclaimable）与 Cached 性质相近，一并计入
    m.cachedBytes = get("Cached") + get("SReclaimable");
    m.swapTotalBytes = get("SwapTotal");
    m.swapFreeBytes = get("SwapFree");

    if (m.totalBytes > 0) {
        const std::uint64_t available = std::min(m.totalBytes, m.availableBytes);
        m.usagePercent = static_cast<double>(m.totalBytes - available) /
                         static_cast<double>(m.totalBytes) * 100.0;
    }
}

}  // namespace lops::collectors
