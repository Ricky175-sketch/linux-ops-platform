#include "collectors/CollectorRegistry.hpp"

#include <spdlog/spdlog.h>

#include "collectors/CpuCollector.hpp"
#include "collectors/DiskCollector.hpp"
#include "collectors/LoadCollector.hpp"
#include "collectors/MemoryCollector.hpp"
#include "collectors/NetworkCollector.hpp"
#include "collectors/ProcessCollector.hpp"

namespace lops::collectors {

void CollectorRegistry::add(std::unique_ptr<IMetricCollector> collector) {
    collectors_.push_back(std::move(collector));
}

void CollectorRegistry::collect(model::MetricsSnapshot& out) const {
    for (const auto& collector : collectors_) {
        try {
            collector->collect(out);
        } catch (const std::exception& e) {
            spdlog::warn("采集器 {} 失败: {}", collector->name(), e.what());
        }
    }
}

std::vector<std::string_view> CollectorRegistry::names() const {
    std::vector<std::string_view> result;
    result.reserve(collectors_.size());
    for (const auto& collector : collectors_)
        result.push_back(collector->name());
    return result;
}

CollectorRegistry CollectorRegistry::fromConfig(const config::AgentConfig& cfg,
                                                const ProcReader& reader, const NowFn& now) {
    CollectorRegistry registry;
    const auto& c = cfg.collect;
    if (c.cpu.enabled)
        registry.add(std::make_unique<CpuCollector>(reader, c.cpu.perCore));
    if (c.memory.enabled)
        registry.add(std::make_unique<MemoryCollector>(reader));
    if (c.disk.enabled)
        registry.add(std::make_unique<DiskCollector>(reader, c.disk.mounts, now));
    if (c.load.enabled)
        registry.add(std::make_unique<LoadCollector>(reader));
    if (c.network.enabled)
        registry.add(std::make_unique<NetworkCollector>(reader, c.network.interfaces, now));
    if (c.processes.enabled)
        registry.add(std::make_unique<ProcessCollector>(reader, c.processes.topN, now));
    return registry;
}

}  // namespace lops::collectors
