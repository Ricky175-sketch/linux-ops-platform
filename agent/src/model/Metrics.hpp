#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

// 一次采集得到的完整指标快照，以及它到 JSON 的序列化。
// JSON 字段名是 Agent / Go 后端 / Grafana / 前端共同依赖的契约，修改需同步 docs/01。
namespace lops::model {

struct CpuTimes {
    double user = 0;
    double nice = 0;
    double system = 0;
    double idle = 0;
    double iowait = 0;
    double irq = 0;
    double softirq = 0;
    double steal = 0;
};

struct CoreUsage {
    int core = 0;
    CpuTimes times;
};

struct CpuMetrics {
    int count = 0;   // 逻辑核心数
    CpuTimes total;  // 各态占比（%），由两次采样求差得到
    std::vector<CoreUsage> perCore;
    double load1 = 0;
    double load5 = 0;
    double load15 = 0;
};

struct MemoryMetrics {
    std::uint64_t totalBytes = 0;
    std::uint64_t availableBytes = 0;
    std::uint64_t freeBytes = 0;
    std::uint64_t buffersBytes = 0;
    std::uint64_t cachedBytes = 0;
    std::uint64_t swapTotalBytes = 0;
    std::uint64_t swapFreeBytes = 0;
    double usagePercent = 0;  // (total - available) / total

    std::uint64_t usedBytes() const {
        return totalBytes > availableBytes ? totalBytes - availableBytes : 0;
    }
};

struct DiskMetrics {
    std::string mount;
    std::uint64_t totalBytes = 0;
    std::uint64_t usedBytes = 0;
    std::uint64_t freeBytes = 0;  // 非 root 可用空间（与 df 一致）
    double usagePercent = 0;
};

struct DiskIoMetrics {
    std::string device;
    double readBytesPerSec = 0;
    double writeBytesPerSec = 0;
    double readOpsPerSec = 0;
    double writeOpsPerSec = 0;
};

struct NetworkMetrics {
    std::string iface;
    double rxBytesPerSec = 0;
    double txBytesPerSec = 0;
    double rxPacketsPerSec = 0;
    double txPacketsPerSec = 0;
    std::uint64_t rxErr = 0;
    std::uint64_t txErr = 0;
    std::uint64_t rxDrop = 0;
    std::uint64_t txDrop = 0;
};

struct ProcessInfo {
    int pid = 0;
    std::string name;       // comm（最长 15 字符）
    std::string username;   // 实际 uid 对应用户名，查不到则为数字字符串
    char state = '?';       // R/S/D/Z/T
    double cpuPercent = 0;  // 占单个核心的百分比，多线程可超过 100
    std::uint64_t memoryBytes = 0;
    double memoryPercent = 0;
};

struct ProcessMetrics {
    int total = 0;
    int running = 0;
    int sleeping = 0;  // 含 D（不可中断睡眠）
    int stopped = 0;
    int zombie = 0;
    std::vector<ProcessInfo> topCpu;
    std::vector<ProcessInfo> topMemory;
};

struct MetricsSnapshot {
    std::int64_t timestampMs = 0;  // Unix 毫秒
    std::int64_t intervalMs = 0;   // 本次采样与上次采样的间隔
    CpuMetrics cpu;
    MemoryMetrics memory;
    std::vector<DiskMetrics> disks;
    std::vector<DiskIoMetrics> diskIo;
    std::vector<NetworkMetrics> network;
    ProcessMetrics processes;
};

// 百分比保留 1 位小数，减少传输体积
inline double round1(double v) {
    return std::round(v * 10.0) / 10.0;
}

inline void to_json(nlohmann::json& j, const CpuTimes& t) {
    j = nlohmann::json::object();
    j["user"] = round1(t.user);
    j["nice"] = round1(t.nice);
    j["system"] = round1(t.system);
    j["idle"] = round1(t.idle);
    j["iowait"] = round1(t.iowait);
    j["irq"] = round1(t.irq);
    j["softirq"] = round1(t.softirq);
    j["steal"] = round1(t.steal);
}

inline void to_json(nlohmann::json& j, const CoreUsage& c) {
    j = nlohmann::json::object();
    j["core"] = c.core;
    j["times"] = c.times;
}

inline void to_json(nlohmann::json& j, const CpuMetrics& c) {
    j = nlohmann::json::object();
    j["count"] = c.count;
    j["total"] = c.total;
    j["per_core"] = c.perCore;
    j["load1"] = round1(c.load1 * 100.0) / 100.0;
    j["load5"] = round1(c.load5 * 100.0) / 100.0;
    j["load15"] = round1(c.load15 * 100.0) / 100.0;
}

inline void to_json(nlohmann::json& j, const MemoryMetrics& m) {
    j = nlohmann::json::object();
    j["total_bytes"] = m.totalBytes;
    j["available_bytes"] = m.availableBytes;
    j["used_bytes"] = m.usedBytes();
    j["free_bytes"] = m.freeBytes;
    j["buffers_bytes"] = m.buffersBytes;
    j["cached_bytes"] = m.cachedBytes;
    j["swap_total_bytes"] = m.swapTotalBytes;
    j["swap_free_bytes"] = m.swapFreeBytes;
    j["usage_percent"] = round1(m.usagePercent);
}

inline void to_json(nlohmann::json& j, const DiskMetrics& d) {
    j = nlohmann::json::object();
    j["mount"] = d.mount;
    j["total_bytes"] = d.totalBytes;
    j["used_bytes"] = d.usedBytes;
    j["free_bytes"] = d.freeBytes;
    j["usage_percent"] = round1(d.usagePercent);
}

inline void to_json(nlohmann::json& j, const DiskIoMetrics& d) {
    j = nlohmann::json::object();
    j["device"] = d.device;
    j["read_bytes_per_sec"] = round1(d.readBytesPerSec);
    j["write_bytes_per_sec"] = round1(d.writeBytesPerSec);
    j["read_ops_per_sec"] = round1(d.readOpsPerSec);
    j["write_ops_per_sec"] = round1(d.writeOpsPerSec);
}

inline void to_json(nlohmann::json& j, const NetworkMetrics& n) {
    j = nlohmann::json::object();
    j["iface"] = n.iface;
    j["rx_bytes_per_sec"] = round1(n.rxBytesPerSec);
    j["tx_bytes_per_sec"] = round1(n.txBytesPerSec);
    j["rx_packets_per_sec"] = round1(n.rxPacketsPerSec);
    j["tx_packets_per_sec"] = round1(n.txPacketsPerSec);
    j["rx_err"] = n.rxErr;
    j["tx_err"] = n.txErr;
    j["rx_drop"] = n.rxDrop;
    j["tx_drop"] = n.txDrop;
}

inline void to_json(nlohmann::json& j, const ProcessInfo& p) {
    j = nlohmann::json::object();
    j["pid"] = p.pid;
    j["name"] = p.name;
    j["username"] = p.username;
    j["state"] = std::string(1, p.state);
    j["cpu_percent"] = round1(p.cpuPercent);
    j["memory_bytes"] = p.memoryBytes;
    j["memory_percent"] = round1(p.memoryPercent);
}

inline void to_json(nlohmann::json& j, const ProcessMetrics& p) {
    j = nlohmann::json::object();
    j["total"] = p.total;
    j["running"] = p.running;
    j["sleeping"] = p.sleeping;
    j["stopped"] = p.stopped;
    j["zombie"] = p.zombie;
    j["top_cpu"] = p.topCpu;
    j["top_memory"] = p.topMemory;
}

inline void to_json(nlohmann::json& j, const MetricsSnapshot& s) {
    j = nlohmann::json::object();
    j["timestamp"] = s.timestampMs;
    j["interval_ms"] = s.intervalMs;
    j["cpu"] = s.cpu;
    j["memory"] = s.memory;
    j["disks"] = s.disks;
    j["disk_io"] = s.diskIo;
    j["network"] = s.network;
    j["processes"] = s.processes;
}

inline std::string toJson(const MetricsSnapshot& s) {
    return nlohmann::json(s).dump();
}

}  // namespace lops::model
