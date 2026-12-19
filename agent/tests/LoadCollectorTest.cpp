#include <gtest/gtest.h>

#include "FixtureUtil.hpp"
#include "collectors/LoadCollector.hpp"
#include "collectors/ProcReader.hpp"
#include "model/Metrics.hpp"

using namespace lops::collectors;
using namespace lops::model;

TEST(LoadCollectorTest, ParsesLoadavg) {
    ProcReader reader(fixturePath("load_root"));
    MetricsSnapshot snapshot;
    LoadCollector collector(reader);
    collector.collect(snapshot);

    EXPECT_DOUBLE_EQ(snapshot.cpu.load1, 0.52);
    EXPECT_DOUBLE_EQ(snapshot.cpu.load5, 0.61);
    EXPECT_DOUBLE_EQ(snapshot.cpu.load15, 0.48);
}
