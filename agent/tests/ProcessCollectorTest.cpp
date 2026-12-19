#include <gtest/gtest.h>

#include <chrono>

#include "FixtureUtil.hpp"
#include "collectors/ProcReader.hpp"
#include "collectors/ProcessCollector.hpp"
#include "model/Metrics.hpp"

using namespace lops::collectors;
using namespace lops::model;
using std::chrono::seconds;

// proc_a：100(node, S, utime 500 + stime 250) 200(zombie, Z) 300(worker, R)
// proc_b：pid 100 的 utime 600 + stime 300（+150 ticks），其余相同
// proc_c：pid 100 的 starttime 变化（模拟 pid 复用），累计 CPU 时间更大
class ProcessCollectorTest : public ::testing::Test {
protected:
    ProcReader reader_;
    MetricsSnapshot snapshot_;
    SteadyTime now_ = SteadyTime{} + seconds(100);
    NowFn clock() {
        return [this] { return now_; };
    }
};

TEST_F(ProcessCollectorTest, CountsStates) {
    reader_.setRoot(fixturePath("proc_a"));
    ProcessCollector collector(reader_, 10, clock());
    collector.collect(snapshot_);

    EXPECT_EQ(snapshot_.processes.total, 3);
    EXPECT_EQ(snapshot_.processes.running, 1);
    EXPECT_EQ(snapshot_.processes.sleeping, 1);
    EXPECT_EQ(snapshot_.processes.zombie, 1);
    EXPECT_EQ(snapshot_.processes.stopped, 0);
}

TEST_F(ProcessCollectorTest, ComputesCpuPercentFromTwoSamples) {
    reader_.setRoot(fixturePath("proc_a"));
    ProcessCollector collector(reader_, 10, clock());
    collector.collect(snapshot_);  // 基线，cpuPercent 全为 0

    now_ += seconds(2);
    reader_.setRoot(fixturePath("proc_b"));
    collector.collect(snapshot_);

    // +150 ticks / 100 ticks/s = 1.5 CPU 秒；1.5 / 2s = 75%
    ASSERT_FALSE(snapshot_.processes.topCpu.empty());
    const auto& top = snapshot_.processes.topCpu.front();
    EXPECT_EQ(top.pid, 100);
    EXPECT_NEAR(top.cpuPercent, 75.0, 0.01);
    EXPECT_EQ(top.name, "node");
    EXPECT_EQ(top.username, "root");
    EXPECT_EQ(top.memoryBytes, 200ull * 4096u);  // statm 驻留 200 页
}

TEST_F(ProcessCollectorTest, DetectsPidReuse) {
    reader_.setRoot(fixturePath("proc_a"));
    ProcessCollector collector(reader_, 10, clock());
    collector.collect(snapshot_);
    now_ += seconds(2);
    reader_.setRoot(fixturePath("proc_c"));  // 同 pid，不同 starttime
    collector.collect(snapshot_);

    ASSERT_FALSE(snapshot_.processes.topCpu.empty());
    const auto& top = snapshot_.processes.topCpu.front();
    EXPECT_EQ(top.pid, 100);
    EXPECT_DOUBLE_EQ(top.cpuPercent, 0.0);  // starttime 不同，不能沿用上次的累计值
}

TEST_F(ProcessCollectorTest, TopNIsLimited) {
    reader_.setRoot(fixturePath("proc_a"));
    ProcessCollector collector(reader_, 1, clock());
    collector.collect(snapshot_);
    EXPECT_EQ(snapshot_.processes.topCpu.size(), 1u);
    EXPECT_EQ(snapshot_.processes.topMemory.size(), 1u);
}
