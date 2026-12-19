#include "collectors/ProcessCollector.hpp"

#include <pwd.h>
#include <unistd.h>
#include <algorithm>
#include <array>
#include <cstdlib>

#include <spdlog/spdlog.h>

#include "util/FileUtil.hpp"
#include "util/TimeUtil.hpp"

namespace lops::collectors {

bool ProcessCollector::readStat(const ProcReader& reader, int pid, RawProc& proc) {
    std::string line;
    if (!reader.read(std::to_string(pid) + "/stat", line))
        return false;  // 进程可能已退出

    // comm 可能含空格和括号，所以用第一个 '(' 与最后一个 ')' 定位
    const std::size_t begin = line.find('(');
    const std::size_t end = line.rfind(')');
    if (begin == std::string::npos || end == std::string::npos || end <= begin)
        return false;
    if (end + 2 > line.size())
        return false;

    proc.pid = pid;
    proc.name = line.substr(begin + 1, end - begin - 1);

    // ')' 之后的字段从第 3 个开始：state ppid ... utime(14) stime(15) ... starttime(22) ... rss(24)
    const auto fields = util::splitFields(std::string_view(line).substr(end + 2));
    if (fields.size() < 22)
        return false;

    auto num = [&fields](std::size_t index) {
        return std::strtoull(std::string(fields[index]).c_str(), nullptr, 10);
    };
    proc.state = fields[0].empty() ? '?' : fields[0][0];
    proc.cpuTicks = num(11) + num(12);  // utime + stime
    proc.starttime = num(19);
    return true;
}

bool ProcessCollector::readRssBytes(const ProcReader& reader, int pid, std::uint64_t& bytes) {
    std::string line;
    if (!reader.read(std::to_string(pid) + "/statm", line))
        return false;
    const auto fields = util::splitFields(line);
    if (fields.size() < 2)
        return false;
    const long pageSize = ::sysconf(_SC_PAGESIZE);
    if (pageSize <= 0)
        return false;
    const std::uint64_t residentPages = std::strtoull(std::string(fields[1]).c_str(), nullptr, 10);
    bytes = residentPages * static_cast<std::uint64_t>(pageSize);
    return true;
}

std::string ProcessCollector::lookupUsername(const ProcReader& reader, int pid) {
    std::string status;
    if (!reader.read(std::to_string(pid) + "/status", status))
        return {};

    std::uint32_t uid = 0;
    std::size_t pos = 0;
    while (pos < status.size()) {
        std::size_t eol = status.find('\n', pos);
        if (eol == std::string::npos)
            eol = status.size();
        std::string_view line(status.data() + pos, eol - pos);
        pos = eol + 1;
        if (line.rfind("Uid:", 0) != 0)
            continue;
        const auto fields = util::splitFields(line.substr(4));
        if (fields.empty())
            return {};
        uid = static_cast<std::uint32_t>(std::strtoul(std::string(fields[0]).c_str(), nullptr, 10));
        break;
    }

    struct passwd entry{};
    struct passwd* result = nullptr;
    std::array<char, 1024> buffer{};
    if (::getpwuid_r(uid, &entry, buffer.data(), buffer.size(), &result) == 0 &&
        result != nullptr) {
        return entry.pw_name != nullptr ? entry.pw_name : std::to_string(uid);
    }
    return std::to_string(uid);
}

void ProcessCollector::collect(model::MetricsSnapshot& out) {
    const auto now = nowOr(now_);
    const double clockTicks = static_cast<double>(::sysconf(_SC_CLK_TCK));
    if (clockTicks <= 0)
        return;

    std::vector<RawProc> procs;
    procs.reserve(256);
    for (int pid : reader_.listPids()) {
        RawProc proc;
        if (!readStat(reader_, pid, proc))
            continue;
        std::uint64_t rssBytes = 0;
        if (readRssBytes(reader_, pid, rssBytes))
            proc.rssBytes = rssBytes;
        procs.push_back(std::move(proc));
    }

    const double elapsed = hasPrevious_ ? util::toSeconds(now - previousTime_) : 0.0;

    model::ProcessMetrics metrics;
    std::vector<model::ProcessInfo> infos;
    infos.reserve(procs.size());
    std::unordered_map<int, ProcState> current;

    for (const auto& proc : procs) {
        ++metrics.total;
        switch (proc.state) {
            case 'R':
                ++metrics.running;
                break;
            case 'Z':
                ++metrics.zombie;
                break;
            case 'T':
            case 't':
                ++metrics.stopped;
                break;
            default:
                ++metrics.sleeping;  // S、D（不可中断睡眠）、I 等都算睡眠
                break;
        }

        model::ProcessInfo info;
        info.pid = proc.pid;
        info.name = proc.name;
        info.state = proc.state;
        info.memoryBytes = proc.rssBytes;

        auto previous = previous_.find(proc.pid);
        if (previous != previous_.end() && previous->second.starttime == proc.starttime &&
            elapsed > 0) {
            const std::uint64_t previousTicks = previous->second.cpuTicks;
            const std::uint64_t deltaTicks =
                proc.cpuTicks > previousTicks ? proc.cpuTicks - previousTicks : 0;
            info.cpuPercent = (static_cast<double>(deltaTicks) / clockTicks) / elapsed * 100.0;
        }
        current[proc.pid] = ProcState{proc.starttime, proc.cpuTicks};
        infos.push_back(std::move(info));
    }

    const std::size_t topCount =
        std::min<std::size_t>(static_cast<std::size_t>(topN_), infos.size());
    const double totalMemory = static_cast<double>(out.memory.totalBytes);
    auto fillDetails = [&](model::ProcessInfo& info) {
        info.username = lookupUsername(reader_, info.pid);
        if (totalMemory > 0)
            info.memoryPercent = static_cast<double>(info.memoryBytes) / totalMemory * 100.0;
    };

    // partial_sort 只排前 N 个，比全量 sort 便宜
    std::vector<model::ProcessInfo> byCpu = infos;
    std::partial_sort(byCpu.begin(), byCpu.begin() + static_cast<std::ptrdiff_t>(topCount),
                      byCpu.end(), [](const model::ProcessInfo& a, const model::ProcessInfo& b) {
                          if (a.cpuPercent != b.cpuPercent)
                              return a.cpuPercent > b.cpuPercent;
                          return a.pid < b.pid;
                      });
    metrics.topCpu.assign(byCpu.begin(), byCpu.begin() + static_cast<std::ptrdiff_t>(topCount));
    for (auto& info : metrics.topCpu)
        fillDetails(info);

    std::vector<model::ProcessInfo> byMemory = infos;
    std::partial_sort(byMemory.begin(), byMemory.begin() + static_cast<std::ptrdiff_t>(topCount),
                      byMemory.end(), [](const model::ProcessInfo& a, const model::ProcessInfo& b) {
                          if (a.memoryBytes != b.memoryBytes)
                              return a.memoryBytes > b.memoryBytes;
                          return a.pid < b.pid;
                      });
    metrics.topMemory.assign(byMemory.begin(),
                             byMemory.begin() + static_cast<std::ptrdiff_t>(topCount));
    for (auto& info : metrics.topMemory)
        fillDetails(info);

    out.processes = std::move(metrics);
    previous_.swap(current);
    previousTime_ = now;
    hasPrevious_ = true;
}

}  // namespace lops::collectors
