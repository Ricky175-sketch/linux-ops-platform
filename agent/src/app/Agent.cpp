#include "app/Agent.hpp"

#include <chrono>
#include <iostream>
#include <thread>

#include <spdlog/spdlog.h>

#include "app/Version.hpp"
#include "util/TimeUtil.hpp"

namespace lops::app {

Agent::Agent(config::AgentConfig cfg)
    : cfg_(std::move(cfg)),
      reader_(cfg_.procRoot),
      registry_(collectors::CollectorRegistry::fromConfig(cfg_, reader_)) {}

int Agent::run(const CliOptions& options) {
    if (options.dump) {
        dumpOnce();
        return 0;
    }

    const auto interval = cfg_.collect.interval;
    spdlog::info("lops-agent {} 启动：采集间隔 {}ms，采集器 {} 个（{}）", kVersion,
                 interval.count(), registry_.names().size(), [&] {
                     std::string joined;
                     for (auto name : registry_.names()) {
                         if (!joined.empty())
                             joined += ",";
                         joined += name;
                     }
                     return joined;
                 }());

    loop_.addSignal(SIGINT, [this] {
        spdlog::info("收到 SIGINT，准备退出");
        loop_.stop();
    });
    loop_.addSignal(SIGTERM, [this] {
        spdlog::info("收到 SIGTERM，准备退出");
        loop_.stop();
    });
    loop_.addSignal(SIGHUP, [] { spdlog::info("收到 SIGHUP（配置热重载将在后续阶段实现）"); });

    loop_.runEvery(interval, [this] { scheduleCollect(); });
    loop_.run();

    spdlog::info("lops-agent 已退出");
    return 0;
}

void Agent::scheduleCollect() {
    // 上一轮还没结束就跳过本轮，避免采集任务在线程池里堆积
    if (collecting_.exchange(true)) {
        spdlog::debug("上一轮采集尚未结束，跳过本轮");
        return;
    }
    try {
        pool_.submit([this] {
            collectAndLog();
            collecting_ = false;
        });
    } catch (const std::exception& e) {
        collecting_ = false;
        spdlog::warn("提交采集任务失败: {}", e.what());
    }
}

void Agent::collectAndLog() {
    try {
        model::MetricsSnapshot snapshot;
        snapshot.intervalMs = cfg_.collect.interval.count();
        registry_.collect(snapshot);
        snapshot.timestampMs = util::nowEpochMs();

        {
            std::lock_guard<std::mutex> lock(snapshotMutex_);
            lastSnapshot_ = snapshot;
        }

        double diskUsage = snapshot.disks.empty() ? 0.0 : snapshot.disks.front().usagePercent;
        spdlog::info(
            "采集完成：cpu(user/system)={:.1f}%/{:.1f}%  mem={:.1f}%  disk={:.1f}%  load1={:.2f}  "
            "进程={}(zombie {})  网卡={}",
            snapshot.cpu.total.user, snapshot.cpu.total.system, snapshot.memory.usagePercent,
            diskUsage, snapshot.cpu.load1, snapshot.processes.total, snapshot.processes.zombie,
            snapshot.network.size());
        spdlog::debug("指标 JSON: {}", model::toJson(snapshot));
    } catch (const std::exception& e) {
        spdlog::error("采集异常: {}", e.what());
    }
}

void Agent::dumpOnce() {
    model::MetricsSnapshot baseline;
    registry_.collect(baseline);  // 第一次采样建立基线

    std::this_thread::sleep_for(std::chrono::milliseconds(500));

    model::MetricsSnapshot snapshot;
    snapshot.intervalMs = 500;
    registry_.collect(snapshot);  // 第二次采样得到速率
    snapshot.timestampMs = util::nowEpochMs();

    std::cout << model::toJson(snapshot) << '\n';
}

}  // namespace lops::app
