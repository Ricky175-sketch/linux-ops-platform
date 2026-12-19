#include "collectors/DiskCollector.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <system_error>

#include <sys/statvfs.h>

#include <spdlog/spdlog.h>

#include "util/FileUtil.hpp"
#include "util/TimeUtil.hpp"

namespace lops::collectors {

namespace {
constexpr std::uint64_t kSectorBytes = 512;
}

bool DiskCollector::isPartition(const std::string& name, const std::set<std::string>& devices) {
    std::size_t end = name.size();
    while (end > 0 && std::isdigit(static_cast<unsigned char>(name[end - 1])) != 0)
        --end;
    if (end == name.size())
        return false;  // 不以数字结尾，不是分区
    std::string base = name.substr(0, end);
    if (devices.count(base))
        return true;  // sda1 -> sda
    // nvme0n1p1 -> nvme0n1
    if (!base.empty() && base.back() == 'p') {
        base.pop_back();
        if (devices.count(base))
            return true;
    }
    return false;
}

void DiskCollector::parseDiskstats(const std::string& content,
                                   std::unordered_map<std::string, IoCounter>& out,
                                   std::set<std::string>& names) {
    // 格式：major minor name reads_completed reads_merged sectors_read time_reading
    //       writes_completed writes_merged sectors_written time_writing ...
    std::size_t pos = 0;
    while (pos < content.size()) {
        std::size_t eol = content.find('\n', pos);
        if (eol == std::string::npos)
            eol = content.size();
        std::string_view line(content.data() + pos, eol - pos);
        pos = eol + 1;

        const auto fields = util::splitFields(line);
        if (fields.size() < 10)
            continue;
        const std::string name(fields[2]);
        if (name.rfind("loop", 0) == 0 || name.rfind("ram", 0) == 0)
            continue;

        auto num = [&fields](std::size_t i) {
            return std::strtoull(std::string(fields[i]).c_str(), nullptr, 10);
        };
        IoCounter counter;
        counter.readOps = num(3);
        counter.readSectors = num(5);
        counter.writeOps = num(7);
        counter.writeSectors = num(9);
        names.insert(name);
        out[name] = counter;
    }

    // 只保留整盘，去掉分区
    for (auto it = out.begin(); it != out.end();) {
        if (isPartition(it->first, names)) {
            it = out.erase(it);
        } else {
            ++it;
        }
    }
}

void DiskCollector::collectMounts(model::MetricsSnapshot& out) {
    out.disks.clear();
    for (const auto& mount : mounts_) {
        struct statvfs st{};
        if (::statvfs(mount.c_str(), &st) != 0) {
            spdlog::debug("statvfs({}) 失败: {}", mount,
                          std::error_code(errno, std::generic_category()).message());
            continue;
        }
        const std::uint64_t fragmentSize = st.f_frsize != 0
                                               ? static_cast<std::uint64_t>(st.f_frsize)
                                               : static_cast<std::uint64_t>(st.f_bsize);
        model::DiskMetrics disk;
        disk.mount = mount;
        disk.totalBytes = static_cast<std::uint64_t>(st.f_blocks) * fragmentSize;
        disk.usedBytes = static_cast<std::uint64_t>(st.f_blocks - st.f_bfree) * fragmentSize;
        disk.freeBytes = static_cast<std::uint64_t>(st.f_bavail) * fragmentSize;
        const std::uint64_t denominator = disk.usedBytes + disk.freeBytes;
        if (denominator > 0)
            disk.usagePercent =
                static_cast<double>(disk.usedBytes) / static_cast<double>(denominator) * 100.0;
        out.disks.push_back(std::move(disk));
    }
}

void DiskCollector::collectIo(model::MetricsSnapshot& out) {
    std::string content;
    if (!reader_.read("diskstats", content))
        return;

    std::unordered_map<std::string, IoCounter> current;
    std::set<std::string> names;
    parseDiskstats(content, current, names);

    const auto now = nowOr(now_);
    out.diskIo.clear();
    if (hasPrevious_) {
        const double elapsed = util::toSeconds(now - previousTime_);
        if (elapsed > 0) {
            for (const auto& [device, counter] : current) {
                auto previous = previousIo_.find(device);
                if (previous == previousIo_.end())
                    continue;
                model::DiskIoMetrics metrics;
                metrics.device = device;
                metrics.readBytesPerSec =
                    static_cast<double>(delta(counter.readSectors, previous->second.readSectors)) *
                    static_cast<double>(kSectorBytes) / elapsed;
                metrics.writeBytesPerSec =
                    static_cast<double>(
                        delta(counter.writeSectors, previous->second.writeSectors)) *
                    static_cast<double>(kSectorBytes) / elapsed;
                metrics.readOpsPerSec =
                    static_cast<double>(delta(counter.readOps, previous->second.readOps)) / elapsed;
                metrics.writeOpsPerSec =
                    static_cast<double>(delta(counter.writeOps, previous->second.writeOps)) /
                    elapsed;
                out.diskIo.push_back(std::move(metrics));
            }
        }
    }

    std::sort(out.diskIo.begin(), out.diskIo.end(),
              [](const model::DiskIoMetrics& a, const model::DiskIoMetrics& b) {
                  return a.device < b.device;
              });
    previousIo_ = std::move(current);
    previousTime_ = now;
    hasPrevious_ = true;
}

void DiskCollector::collect(model::MetricsSnapshot& out) {
    collectMounts(out);
    collectIo(out);
}

}  // namespace lops::collectors
