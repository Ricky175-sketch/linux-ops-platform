#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "collectors/IMetricCollector.hpp"
#include "collectors/ProcReader.hpp"

namespace lops::collectors {

// 网卡流量：解析 /proc/net/dev 两次采样求差得到速率，错误/丢包计数取当前值。
// interfaces 为空时采集除 lo 以外的全部网卡。
class NetworkCollector : public IMetricCollector {
public:
    NetworkCollector(const ProcReader& reader, std::vector<std::string> interfaces, NowFn now = {})
        : reader_(reader), interfaces_(std::move(interfaces)), now_(std::move(now)) {}

    std::string_view name() const override { return "network"; }
    void collect(model::MetricsSnapshot& out) override;
    void reset() override {
        previous_.clear();
        hasPrevious_ = false;
    }

private:
    struct Counters {
        std::uint64_t rxBytes = 0, rxPackets = 0, rxErr = 0, rxDrop = 0;
        std::uint64_t txBytes = 0, txPackets = 0, txErr = 0, txDrop = 0;
    };

    static void parseNetDev(const std::string& content,
                            std::unordered_map<std::string, Counters>& out);
    static std::uint64_t delta(std::uint64_t current, std::uint64_t previous) {
        return current > previous ? current - previous : 0;
    }
    bool wanted(const std::string& iface) const;

    const ProcReader& reader_;
    std::vector<std::string> interfaces_;
    NowFn now_;

    std::unordered_map<std::string, Counters> previous_;
    SteadyTime previousTime_{};
    bool hasPrevious_ = false;
};

}  // namespace lops::collectors
