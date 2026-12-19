#include <gtest/gtest.h>

#include "FixtureUtil.hpp"
#include "collectors/MemoryCollector.hpp"
#include "collectors/ProcReader.hpp"
#include "model/Metrics.hpp"

using namespace lops::collectors;
using namespace lops::model;

// fixture: MemTotal 16384000 kB, MemAvailable 12000000 kB, Cached 800000 kB, SReclaimable 50000 kB
TEST(MemoryCollectorTest, ParsesMeminfoAndComputesUsage) {
    ProcReader reader(fixturePath("mem_root"));
    MetricsSnapshot snapshot;
    MemoryCollector collector(reader);
    collector.collect(snapshot);

    EXPECT_EQ(snapshot.memory.totalBytes, 16384000ull * 1024);
    EXPECT_EQ(snapshot.memory.availableBytes, 12000000ull * 1024);
    EXPECT_EQ(snapshot.memory.usedBytes(), (16384000ull - 12000000ull) * 1024);
    EXPECT_EQ(snapshot.memory.cachedBytes, (800000ull + 50000ull) * 1024);
    EXPECT_NEAR(snapshot.memory.usagePercent, 26.76, 0.01);
}
