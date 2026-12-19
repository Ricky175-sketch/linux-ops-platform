#include <gtest/gtest.h>

#include <chrono>

#include "FixtureUtil.hpp"
#include "collectors/NetworkCollector.hpp"
#include "collectors/ProcReader.hpp"
#include "model/Metrics.hpp"

using namespace lops::collectors;
using namespace lops::model;
using std::chrono::seconds;

// net_a -> net_b，间隔 2 秒：eth0 rx +1000 字节 / +10 包，tx +1000 字节 / +5 包
TEST(NetworkCollectorTest, ComputesRatesAndSkipsLoopback) {
    ProcReader reader(fixturePath("net_a"));
    auto now = SteadyTime{} + seconds(100);
    NetworkCollector collector(reader, {}, [&now] { return now; });
    MetricsSnapshot snapshot;

    collector.collect(snapshot);  // 基线
    EXPECT_TRUE(snapshot.network.empty());

    now += seconds(2);
    reader.setRoot(fixturePath("net_b"));
    collector.collect(snapshot);

    ASSERT_EQ(snapshot.network.size(), 1u);  // lo 被排除
    const auto& eth0 = snapshot.network[0];
    EXPECT_EQ(eth0.iface, "eth0");
    EXPECT_NEAR(eth0.rxBytesPerSec, 500.0, 0.01);
    EXPECT_NEAR(eth0.txBytesPerSec, 500.0, 0.01);
    EXPECT_NEAR(eth0.rxPacketsPerSec, 5.0, 0.01);
    EXPECT_NEAR(eth0.txPacketsPerSec, 2.5, 0.01);
}

TEST(NetworkCollectorTest, HonoursInterfaceFilter) {
    ProcReader reader(fixturePath("net_a"));
    auto now = SteadyTime{} + seconds(100);
    NetworkCollector collector(reader, {"wlan0"}, [&now] { return now; });
    MetricsSnapshot snapshot;
    collector.collect(snapshot);
    now += seconds(1);
    reader.setRoot(fixturePath("net_b"));
    collector.collect(snapshot);
    EXPECT_TRUE(snapshot.network.empty());  // fixture 里没有 wlan0
}
