#pragma once
#include <atomic>
#include <mutex>

#include "app/CliOptions.hpp"
#include "collectors/CollectorRegistry.hpp"
#include "collectors/ProcReader.hpp"
#include "config/Config.hpp"
#include "core/EventLoop.hpp"
#include "core/ThreadPool.hpp"
#include "model/Metrics.hpp"

namespace lops::app {

// Agent 生命周期编排：
// - EventLoop 驱动采集定时器与信号（IO 线程）
// - 实际采集在线程池中执行，避免阻塞 IO 线程；用原子标志防止两轮采集重叠
// - --dump 模式：同步采样两次（间隔 500ms）输出 JSON，用于调试与验收
class Agent {
public:
    explicit Agent(config::AgentConfig cfg);

    // 返回进程退出码
    int run(const CliOptions& options);

private:
    void dumpOnce();
    void scheduleCollect();
    void collectAndLog();

    config::AgentConfig cfg_;
    collectors::ProcReader reader_;
    collectors::CollectorRegistry registry_;
    core::EventLoop loop_;  // 必须先于线程池构造，线程池工作线程才会继承信号屏蔽字
    core::ThreadPool pool_;
    std::atomic<bool> collecting_{false};
    std::mutex snapshotMutex_;
    model::MetricsSnapshot lastSnapshot_;
};

}  // namespace lops::app
