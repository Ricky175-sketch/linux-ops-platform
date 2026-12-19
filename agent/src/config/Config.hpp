#pragma once
#include <chrono>
#include <string>
#include <vector>

#include "util/Logger.hpp"

namespace lops::config {

struct LogConfig {
    util::LogLevel level = util::LogLevel::Info;
    std::string file;  // 为空则输出到 stderr
};

struct CpuConfig {
    bool enabled = true;
    bool perCore = true;
};

struct MemoryConfig {
    bool enabled = true;
};

struct DiskConfig {
    bool enabled = true;
    std::vector<std::string> mounts{"/"};
};

struct LoadConfig {
    bool enabled = true;
};

struct NetworkConfig {
    bool enabled = true;
    std::vector<std::string> interfaces;  // 为空表示除 lo 以外的全部网卡
};

struct ProcessesConfig {
    bool enabled = true;
    int topN = 10;
};

struct CollectConfig {
    std::chrono::milliseconds interval{5000};
    CpuConfig cpu;
    MemoryConfig memory;
    DiskConfig disk;
    LoadConfig load;
    NetworkConfig network;
    ProcessesConfig processes;
};

struct AgentConfig {
    std::string procRoot = "/proc";  // /proc 根路径，测试时可指向 fixtures
    LogConfig log;
    CollectConfig collect;
};

// 加载并校验 YAML 配置；任何错误抛出 std::runtime_error，信息包含字段名
AgentConfig loadConfig(const std::string& path);

}  // namespace lops::config
