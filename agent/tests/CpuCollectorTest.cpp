#include <gtest/gtest.h>

#include "FixtureUtil.hpp"
#include "collectors/CpuCollector.hpp"
#include "collectors/ProcReader.hpp"
#include "model/Metrics.hpp"

using namespace lops::collectors;
using namespace lops::model;

// 两次采样（cpu_a -> cpu_b）：
// user 950->1040 (+90)  system 500->520 (+20)  idle 8000->8900 (+900)  其它不变
// 合计 +1010 ticks => user 8.91%  system 1.98%  idle 89.11%
class CpuCollectorTest : public ::testing::Test {
protected:
    ProcReader reader_;
    MetricsSnapshot snapshot_;
};

TEST_F(CpuCollectorTest, FirstSampleOnlyRecordsBaseline) {
    reader_.setRoot(fixturePath("cpu_a"));
    CpuCollector collector(reader_, true);
    collector.collect(snapshot_);
    EXPECT_EQ(snapshot_.cpu.count, 2);
    EXPECT_DOUBLE_EQ(snapshot_.cpu.total.user, 0.0);  // 还没有差值
    EXPECT_TRUE(snapshot_.cpu.perCore.empty());
}

TEST_F(CpuCollectorTest, ComputesPercentFromTwoSamples) {
    reader_.setRoot(fixturePath("cpu_a"));
    CpuCollector collector(reader_, true);
    collector.collect(snapshot_);
    reader_.setRoot(fixturePath("cpu_b"));
    collector.collect(snapshot_);

    EXPECT_NEAR(snapshot_.cpu.total.user, 8.91, 0.01);
    EXPECT_NEAR(snapshot_.cpu.total.system, 1.98, 0.01);
    EXPECT_NEAR(snapshot_.cpu.total.idle, 89.11, 0.01);
    EXPECT_DOUBLE_EQ(snapshot_.cpu.total.iowait, 0.0);  // iowait 没有变化

    ASSERT_EQ(snapshot_.cpu.perCore.size(), 2u);
    EXPECT_EQ(snapshot_.cpu.perCore[1].core, 1);
    EXPECT_NEAR(snapshot_.cpu.perCore[1].times.user, 8.91, 0.01);
}

TEST_F(CpuCollectorTest, PerCoreCanBeDisabled) {
    reader_.setRoot(fixturePath("cpu_a"));
    CpuCollector collector(reader_, false);
    collector.collect(snapshot_);
    reader_.setRoot(fixturePath("cpu_b"));
    collector.collect(snapshot_);
    EXPECT_EQ(snapshot_.cpu.count, 2);
    EXPECT_TRUE(snapshot_.cpu.perCore.empty());
}

TEST_F(CpuCollectorTest, ResetClearsBaseline) {
    reader_.setRoot(fixturePath("cpu_b"));
    CpuCollector collector(reader_, true);
    collector.collect(snapshot_);
    collector.reset();
    collector.collect(snapshot_);  // 重新建立基线，不应产生百分比
    EXPECT_DOUBLE_EQ(snapshot_.cpu.total.user, 0.0);
}
