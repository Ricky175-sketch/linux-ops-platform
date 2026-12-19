#pragma once
#include <string_view>

#include "collectors/IMetricCollector.hpp"
#include "collectors/ProcReader.hpp"

namespace lops::collectors {

// 系统负载：/proc/loadavg 的前三个数值（1 / 5 / 15 分钟），写入 cpu 段
class LoadCollector : public IMetricCollector {
public:
    explicit LoadCollector(const ProcReader& reader) : reader_(reader) {}

    std::string_view name() const override { return "load"; }
    void collect(model::MetricsSnapshot& out) override;
    void reset() override {}

private:
    const ProcReader& reader_;
};

}  // namespace lops::collectors
