#pragma once
#include <chrono>
#include <functional>
#include <string_view>

#include "model/Metrics.hpp"

namespace lops::collectors {

using SteadyTime = std::chrono::steady_clock::time_point;

// 可注入的时钟：差值类采集器用它计算"距上次采样过去了多久"，测试时可注入固定时间。
// 为空表示使用真实的 steady_clock。
using NowFn = std::function<SteadyTime()>;

inline SteadyTime nowOr(const NowFn& now) {
    return now ? now() : std::chrono::steady_clock::now();
}

// 所有采集器的统一接口。
// collect() 由 CollectorRegistry 在线程池的同一个工作线程中串行调用，实现内部无需加锁。
class IMetricCollector {
public:
    virtual ~IMetricCollector() = default;

    virtual std::string_view name() const = 0;

    // 把自己负责的指标填入快照。不应抛出异常，Registry 会兜底捕获。
    virtual void collect(model::MetricsSnapshot& out) = 0;

    // 清空上一次采样状态（差值类采集器需要，一次性采集器可为空实现）
    virtual void reset() = 0;
};

}  // namespace lops::collectors
