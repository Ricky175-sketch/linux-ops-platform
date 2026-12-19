#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "collectors/IMetricCollector.hpp"
#include "collectors/ProcReader.hpp"

namespace lops::collectors {

// CPU 使用率：读取 /proc/stat，两次采样求差。
// Linux 中 user 已包含 guest、nice 已包含 guest_nice，解析时扣除以免重复计算。
class CpuCollector : public IMetricCollector {
public:
    CpuCollector(const ProcReader& reader, bool perCore) : reader_(reader), perCore_(perCore) {}

    std::string_view name() const override { return "cpu"; }
    void collect(model::MetricsSnapshot& out) override;
    void reset() override {
        hasPrevious_ = false;
        previous_ = RawSample{};
    }

private:
    // user nice system idle iowait irq softirq steal（单位：USER_HZ ticks）
    using RawTimes = std::array<std::uint64_t, 8>;

    struct RawSample {
        RawTimes total{};
        std::vector<RawTimes> cores;
        bool valid = false;
    };

    static bool parseStat(const std::string& content, RawSample& sample);
    static bool parseTimes(const std::vector<std::string_view>& fields, RawTimes& out);
    static void fillPercent(const RawTimes& current, const RawTimes& previous,
                            model::CpuTimes& out);

    const ProcReader& reader_;
    bool perCore_;
    bool hasPrevious_ = false;
    RawSample previous_;
};

}  // namespace lops::collectors
