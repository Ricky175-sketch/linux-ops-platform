#include <gtest/gtest.h>

#include <chrono>
#include <string>

#include "FixtureUtil.hpp"
#include "collectors/DiskCollector.hpp"
#include "collectors/ProcReader.hpp"
#include "model/Metrics.hpp"

using namespace lops::collectors;
using namespace lops::model;
using std::chrono::seconds;

// disk_a -> disk_b，间隔 2 秒：sda 读扇区 +1024、写扇区 +1024、读/写完成数各 +10
// sda1 是分区、loop0 是回环设备，都不应出现在结果里
TEST(DiskCollectorTest, ComputesIoRatesAndFiltersPartitions) {
    ProcReader reader(fixturePath("disk_a"));
    auto now = SteadyTime{} + seconds(100);
    DiskCollector collector(reader, {fixturePath("disk_a")}, [&now] { return now; });
    MetricsSnapshot snapshot;

    collector.collect(snapshot);
    EXPECT_TRUE(snapshot.diskIo.empty());
    ASSERT_EQ(snapshot.disks.size(), 1u);
    EXPECT_GT(snapshot.disks[0].totalBytes, 0u);
    EXPECT_GE(snapshot.disks[0].usagePercent, 0.0);
    EXPECT_LE(snapshot.disks[0].usagePercent, 100.0);

    now += seconds(2);
    reader.setRoot(fixturePath("disk_b"));
    collector.collect(snapshot);

    ASSERT_EQ(snapshot.diskIo.size(), 1u);
    EXPECT_EQ(snapshot.diskIo[0].device, "sda");
    EXPECT_NEAR(snapshot.diskIo[0].readBytesPerSec, 1024.0 * 512.0 / 2.0, 0.01);
    EXPECT_NEAR(snapshot.diskIo[0].writeBytesPerSec, 1024.0 * 512.0 / 2.0, 0.01);
    EXPECT_NEAR(snapshot.diskIo[0].readOpsPerSec, 5.0, 0.01);
    EXPECT_NEAR(snapshot.diskIo[0].writeOpsPerSec, 5.0, 0.01);
}
