#include "collectors/NetworkCollector.hpp"

#include <algorithm>
#include <cstdlib>

#include "util/FileUtil.hpp"
#include "util/TimeUtil.hpp"

namespace lops::collectors {

bool NetworkCollector::wanted(const std::string& iface) const {
    if (iface == "lo")
        return false;
    if (interfaces_.empty())
        return true;
    return std::find(interfaces_.begin(), interfaces_.end(), iface) != interfaces_.end();
}

void NetworkCollector::parseNetDev(const std::string& content,
                                   std::unordered_map<std::string, Counters>& out) {
    // 每行格式：iface: rx_bytes rx_packets rx_errs rx_drop rx_fifo rx_frame rx_compressed
    // rx_multicast
    //                 tx_bytes tx_packets tx_errs tx_drop tx_fifo tx_colls tx_carrier tx_compressed
    std::size_t pos = 0;
    while (pos < content.size()) {
        std::size_t eol = content.find('\n', pos);
        if (eol == std::string::npos)
            eol = content.size();
        std::string_view line(content.data() + pos, eol - pos);
        pos = eol + 1;

        const std::size_t colon = line.find(':');
        if (colon == std::string_view::npos)
            continue;  // 表头行
        const std::string iface(util::trim(line.substr(0, colon)));
        const auto fields = util::splitFields(line.substr(colon + 1));
        if (fields.size() < 16)
            continue;

        auto num = [&fields](std::size_t i) {
            return std::strtoull(std::string(fields[i]).c_str(), nullptr, 10);
        };
        Counters counters;
        counters.rxBytes = num(0);
        counters.rxPackets = num(1);
        counters.rxErr = num(2);
        counters.rxDrop = num(3);
        counters.txBytes = num(8);
        counters.txPackets = num(9);
        counters.txErr = num(10);
        counters.txDrop = num(11);
        out[iface] = counters;
    }
}

void NetworkCollector::collect(model::MetricsSnapshot& out) {
    std::string content;
    if (!reader_.read("net/dev", content))
        return;

    std::unordered_map<std::string, Counters> current;
    parseNetDev(content, current);

    const auto now = nowOr(now_);
    out.network.clear();
    if (hasPrevious_) {
        const double elapsed = util::toSeconds(now - previousTime_);
        if (elapsed > 0) {
            for (const auto& [iface, counters] : current) {
                if (!wanted(iface))
                    continue;
                auto previous = previous_.find(iface);
                if (previous == previous_.end())
                    continue;
                model::NetworkMetrics metrics;
                metrics.iface = iface;
                metrics.rxBytesPerSec =
                    static_cast<double>(delta(counters.rxBytes, previous->second.rxBytes)) /
                    elapsed;
                metrics.txBytesPerSec =
                    static_cast<double>(delta(counters.txBytes, previous->second.txBytes)) /
                    elapsed;
                metrics.rxPacketsPerSec =
                    static_cast<double>(delta(counters.rxPackets, previous->second.rxPackets)) /
                    elapsed;
                metrics.txPacketsPerSec =
                    static_cast<double>(delta(counters.txPackets, previous->second.txPackets)) /
                    elapsed;
                metrics.rxErr = counters.rxErr;
                metrics.txErr = counters.txErr;
                metrics.rxDrop = counters.rxDrop;
                metrics.txDrop = counters.txDrop;
                out.network.push_back(std::move(metrics));
            }
        }
    }

    std::sort(out.network.begin(), out.network.end(),
              [](const model::NetworkMetrics& a, const model::NetworkMetrics& b) {
                  return a.iface < b.iface;
              });
    previous_ = std::move(current);
    previousTime_ = now;
    hasPrevious_ = true;
}

}  // namespace lops::collectors
