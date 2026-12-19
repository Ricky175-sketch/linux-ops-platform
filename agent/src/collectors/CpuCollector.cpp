#include "collectors/CpuCollector.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>

#include <spdlog/spdlog.h>

#include "util/FileUtil.hpp"

namespace lops::collectors {

bool CpuCollector::parseTimes(const std::vector<std::string_view>& fields, RawTimes& out) {
    // 格式：user nice system idle iowait irq softirq steal [guest [guest_nice]]
    if (fields.size() < 9)
        return false;

    std::array<std::uint64_t, 10> v{};
    const std::size_t n = std::min<std::size_t>(fields.size() - 1, v.size());
    for (std::size_t i = 0; i < n; ++i) {
        v[i] = std::strtoull(std::string(fields[i + 1]).c_str(), nullptr, 10);
    }
    std::uint64_t guest = n >= 9 ? v[8] : 0;
    std::uint64_t guestNice = n >= 10 ? v[9] : 0;
    if (guest > v[0])
        guest = v[0];
    if (guestNice > v[1])
        guestNice = v[1];

    out = {v[0] - guest, v[1] - guestNice, v[2], v[3], v[4], v[5], v[6], v[7]};
    return true;
}

bool CpuCollector::parseStat(const std::string& content, RawSample& sample) {
    sample = RawSample{};
    std::size_t pos = 0;
    while (pos < content.size()) {
        std::size_t eol = content.find('\n', pos);
        if (eol == std::string::npos)
            eol = content.size();
        std::string_view line(content.data() + pos, eol - pos);
        pos = eol + 1;

        const auto fields = util::splitFields(line);
        if (fields.empty())
            continue;
        const std::string_view label = fields[0];
        if (label == "cpu") {
            if (!parseTimes(fields, sample.total))
                return false;
        } else if (label.size() > 3 && label.substr(0, 3) == "cpu") {
            const std::string_view rest = label.substr(3);
            if (!std::all_of(rest.begin(), rest.end(),
                             [](unsigned char c) { return std::isdigit(c) != 0; })) {
                continue;
            }
            RawTimes times{};
            if (!parseTimes(fields, times))
                return false;
            const std::size_t core =
                static_cast<std::size_t>(std::strtoul(std::string(rest).c_str(), nullptr, 10));
            if (core >= sample.cores.size())
                sample.cores.resize(core + 1);
            sample.cores[core] = times;
        }
    }
    sample.valid = true;
    return true;
}

void CpuCollector::fillPercent(const RawTimes& current, const RawTimes& previous,
                               model::CpuTimes& out) {
    double delta[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    double total = 0;
    for (int i = 0; i < 8; ++i) {
        delta[i] = static_cast<double>(current[static_cast<std::size_t>(i)]) -
                   static_cast<double>(previous[static_cast<std::size_t>(i)]);
        if (delta[i] < 0)
            delta[i] = 0;
        total += delta[i];
    }
    if (total <= 0)
        return;  // 间隔内没有变化，保留上一次的值

    out.user = delta[0] / total * 100.0;
    out.nice = delta[1] / total * 100.0;
    out.system = delta[2] / total * 100.0;
    out.idle = delta[3] / total * 100.0;
    out.iowait = delta[4] / total * 100.0;
    out.irq = delta[5] / total * 100.0;
    out.softirq = delta[6] / total * 100.0;
    out.steal = delta[7] / total * 100.0;
}

void CpuCollector::collect(model::MetricsSnapshot& out) {
    std::string content;
    RawSample sample;
    if (!reader_.read("stat", content) || !parseStat(content, sample)) {
        spdlog::warn("读取 /proc/stat 失败");
        return;
    }

    out.cpu.count = static_cast<int>(sample.cores.size());
    if (hasPrevious_ && previous_.valid && sample.cores.size() == previous_.cores.size()) {
        fillPercent(sample.total, previous_.total, out.cpu.total);
        if (perCore_) {
            out.cpu.perCore.clear();
            out.cpu.perCore.reserve(sample.cores.size());
            for (std::size_t i = 0; i < sample.cores.size(); ++i) {
                model::CoreUsage usage;
                usage.core = static_cast<int>(i);
                fillPercent(sample.cores[i], previous_.cores[i], usage.times);
                out.cpu.perCore.push_back(std::move(usage));
            }
        }
    }

    previous_ = std::move(sample);
    hasPrevious_ = true;
}

}  // namespace lops::collectors
