#pragma once
#include <string_view>

#include "collectors/IMetricCollector.hpp"
#include "collectors/ProcReader.hpp"

namespace lops::collectors {

// 内存：解析 /proc/meminfo。usagePercent = (MemTotal - MemAvailable) / MemTotal，
// 用 MemAvailable 而不是 MemFree，因为后者不含可回收的缓存页。
class MemoryCollector : public IMetricCollector {
public:
    explicit MemoryCollector(const ProcReader& reader) : reader_(reader) {}

    std::string_view name() const override { return "memory"; }
    void collect(model::MetricsSnapshot& out) override;
    void reset() override {}

private:
    const ProcReader& reader_;
};

}  // namespace lops::collectors
