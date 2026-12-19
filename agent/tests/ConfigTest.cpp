#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>

#include "config/Config.hpp"

using namespace lops::config;
namespace fs = std::filesystem;

namespace {

fs::path writeTempConfig(const std::string& content) {
    const fs::path path = fs::temp_directory_path() / "lops_agent_config_test.yaml";
    std::ofstream out(path);
    out << content;
    return path;
}

}  // namespace

TEST(ConfigTest, LoadsValuesAndAppliesDefaults) {
    const auto path = writeTempConfig(
        "log:\n"
        "  level: debug\n"
        "collect:\n"
        "  interval_ms: 1000\n"
        "  processes:\n"
        "    top_n: 5\n"
        "  network:\n"
        "    interfaces: [eth0, eth1]\n"
        "  disk:\n"
        "    mounts: [\"/\", \"/data\"]\n");
    const auto cfg = loadConfig(path.string());

    EXPECT_EQ(cfg.log.level, lops::util::LogLevel::Debug);
    EXPECT_EQ(cfg.collect.interval, std::chrono::milliseconds(1000));
    EXPECT_EQ(cfg.collect.processes.topN, 5);
    EXPECT_EQ(cfg.collect.network.interfaces, (std::vector<std::string>{"eth0", "eth1"}));
    EXPECT_EQ(cfg.collect.disk.mounts, (std::vector<std::string>{"/", "/data"}));
    // 未写的字段取默认值
    EXPECT_TRUE(cfg.collect.cpu.enabled);
    EXPECT_TRUE(cfg.collect.cpu.perCore);
    EXPECT_EQ(cfg.procRoot, "/proc");
}

TEST(ConfigTest, EmptyFileUsesDefaults) {
    const auto path = writeTempConfig("# 空配置\n");
    const auto cfg = loadConfig(path.string());
    EXPECT_EQ(cfg.collect.interval, std::chrono::milliseconds(5000));
    EXPECT_EQ(cfg.collect.processes.topN, 10);
    EXPECT_EQ(cfg.log.level, lops::util::LogLevel::Info);
}

TEST(ConfigTest, RejectsTooSmallInterval) {
    const auto path = writeTempConfig("collect:\n  interval_ms: 10\n");
    EXPECT_THROW(loadConfig(path.string()), std::runtime_error);
}

TEST(ConfigTest, RejectsInvalidTopN) {
    const auto path = writeTempConfig("collect:\n  processes:\n    top_n: 1000\n");
    EXPECT_THROW(loadConfig(path.string()), std::runtime_error);
}

TEST(ConfigTest, RejectsInvalidLogLevel) {
    const auto path = writeTempConfig("log:\n  level: verbose\n");
    EXPECT_THROW(loadConfig(path.string()), std::runtime_error);
}

TEST(ConfigTest, MissingFileThrows) {
    EXPECT_THROW(loadConfig("/nonexistent/lops-agent.yaml"), std::runtime_error);
}
