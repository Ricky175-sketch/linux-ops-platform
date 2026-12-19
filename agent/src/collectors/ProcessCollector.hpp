#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "collectors/IMetricCollector.hpp"
#include "collectors/ProcReader.hpp"

namespace lops::collectors {

// 进程：遍历 /proc/[pid]，统计状态计数，并给出 CPU / 内存 Top-N。
// - CPU% 需两次采样：delta(utime + stime) / CLK_TCK / 秒数，表示占单个核心的百分比
// - 用 starttime 识别 pid 复用：同一 pid 若 starttime 变化，则不沿用上次的累计值
// - 内存从 /proc/[pid]/statm 读取 RSS（页数 * 页大小），只对 Top-N 读 status 查用户名，
//   避免对每个进程都做昂贵的状态文件解析
class ProcessCollector : public IMetricCollector {
public:
    ProcessCollector(const ProcReader& reader, int topN, NowFn now = {})
        : reader_(reader), topN_(topN), now_(std::move(now)) {}

    std::string_view name() const override { return "processes"; }
    void collect(model::MetricsSnapshot& out) override;
    void reset() override {
        previous_.clear();
        hasPrevious_ = false;
    }

private:
    struct ProcState {
        std::uint64_t starttime = 0;
        std::uint64_t cpuTicks = 0;
    };
    struct RawProc {
        int pid = 0;
        std::string name;
        char state = '?';
        std::uint64_t cpuTicks = 0;
        std::uint64_t starttime = 0;
        std::uint64_t rssBytes = 0;
    };

    static bool readStat(const ProcReader& reader, int pid, RawProc& proc);
    static bool readRssBytes(const ProcReader& reader, int pid, std::uint64_t& bytes);
    static std::string lookupUsername(const ProcReader& reader, int pid);

    const ProcReader& reader_;
    int topN_;
    NowFn now_;

    std::unordered_map<int, ProcState> previous_;
    SteadyTime previousTime_{};
    bool hasPrevious_ = false;
};

}  // namespace lops::collectors
