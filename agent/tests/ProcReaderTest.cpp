#include <gtest/gtest.h>

#include "FixtureUtil.hpp"
#include "collectors/ProcReader.hpp"
#include "util/FileUtil.hpp"

using namespace lops::collectors;
using namespace lops::util;

TEST(ProcReaderTest, BuildsPathAndReadsFile) {
    ProcReader reader(fixturePath("mem_root"));
    EXPECT_EQ(reader.path("meminfo"), fixturePath("mem_root") + "/meminfo");
    std::string content;
    ASSERT_TRUE(reader.read("meminfo", content));
    EXPECT_NE(content.find("MemTotal:"), std::string::npos);
    EXPECT_FALSE(reader.read("does-not-exist", content));
}

TEST(ProcReaderTest, ListsNumericDirectoriesOnly) {
    ProcReader reader(fixturePath("proc_a"));
    const auto pids = reader.listPids();
    EXPECT_EQ(pids, (std::vector<int>{100, 200, 300}));
}

TEST(ProcReaderTest, ParsesKiloByteFile) {
    const std::string content =
        "MemTotal:       16384000 kB\nMemFree: 2 kB\nInvalid line\nSwapTotal: 0 kB\n";
    const auto kv = parseKiloByteFile(content);
    EXPECT_EQ(kv.at("MemTotal"), 16384000ull * 1024);
    EXPECT_EQ(kv.at("MemFree"), 2ull * 1024);
    EXPECT_EQ(kv.at("SwapTotal"), 0u);
    EXPECT_EQ(kv.count("Invalid"), 0u);
}

TEST(FileUtilTest, TrimAndSplit) {
    EXPECT_EQ(trim("  a b  "), "a b");
    EXPECT_EQ(trim("\t\n"), "");
    const auto fields = splitFields("  a   b c ");
    ASSERT_EQ(fields.size(), 3u);
    EXPECT_EQ(fields[0], "a");
    EXPECT_EQ(fields[2], "c");
}
