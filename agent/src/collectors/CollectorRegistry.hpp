#pragma once
#include <memory>
#include <string_view>
#include <vector>

#include "collectors/IMetricCollector.hpp"
#include "collectors/ProcReader.hpp"
#include "config/Config.hpp"

namespace lops::collectors {

// 持有全部采集器并按顺序执行。单个采集器抛异常只记录警告，不影响其它采集器。
class CollectorRegistry {
public:
    CollectorRegistry() = default;
    CollectorRegistry(CollectorRegistry&&) = default;
    CollectorRegistry& operator=(CollectorRegistry&&) = default;
    CollectorRegistry(const CollectorRegistry&) = delete;
    CollectorRegistry& operator=(const CollectorRegistry&) = delete;

    void add(std::unique_ptr<IMetricCollector> collector);
    void collect(model::MetricsSnapshot& out) const;
    std::vector<std::string_view> names() const;

    // 按配置装配启用的采集器。reader 由调用方持有并共享。
    static CollectorRegistry fromConfig(const config::AgentConfig& cfg, const ProcReader& reader,
                                        const NowFn& now = {});

private:
    std::vector<std::unique_ptr<IMetricCollector>> collectors_;
};

}  // namespace lops::collectors
