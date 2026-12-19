#pragma once
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "collectors/IMetricCollector.hpp"
#include "collectors/ProcReader.hpp"

namespace lops::collectors {

// 磁盘：
// 1) 各挂载点容量（statvfs，与 df 口径一致：used/(used+avail)）
// 2) 各物理磁盘读写速率（/proc/diskstats 两次采样求差，扇区固定按 512 字节换算）
class DiskCollector : public IMetricCollector {
public:
    DiskCollector(const ProcReader& reader, std::vector<std::string> mounts, NowFn now = {})
        : reader_(reader), mounts_(std::move(mounts)), now_(std::move(now)) {}

    std::string_view name() const override { return "disk"; }
    void collect(model::MetricsSnapshot& out) override;
    void reset() override {
        previousIo_.clear();
        hasPrevious_ = false;
    }

private:
    struct IoCounter {
        std::uint64_t readSectors = 0;
        std::uint64_t writeSectors = 0;
        std::uint64_t readOps = 0;
        std::uint64_t writeOps = 0;
    };

    static void parseDiskstats(const std::string& content,
                               std::unordered_map<std::string, IoCounter>& out,
                               std::set<std::string>& names);
    // 去掉末尾数字后若与某个设备名相同（或为 nvme 的 pN 分区形式），视为分区
    static bool isPartition(const std::string& name, const std::set<std::string>& devices);
    static std::uint64_t delta(std::uint64_t current, std::uint64_t previous) {
        return current > previous ? current - previous : 0;
    }

    void collectMounts(model::MetricsSnapshot& out);
    void collectIo(model::MetricsSnapshot& out);

    const ProcReader& reader_;
    std::vector<std::string> mounts_;
    NowFn now_;

    std::unordered_map<std::string, IoCounter> previousIo_;
    SteadyTime previousTime_{};
    bool hasPrevious_ = false;
};

}  // namespace lops::collectors
