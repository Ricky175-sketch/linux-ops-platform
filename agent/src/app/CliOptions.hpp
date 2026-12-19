#pragma once
#include <iosfwd>
#include <optional>
#include <string>

#include "util/Logger.hpp"

namespace lops::app {

struct CliOptions {
    std::string configPath = "/etc/lops/agent.yaml";
    bool dump = false;  // 采样两次后输出 JSON 并退出
    bool version = false;
    bool help = false;
    std::optional<util::LogLevel> logLevel;  // 覆盖配置文件中的日志级别
};

// 解析命令行参数；遇到未知参数或缺少值抛出 std::invalid_argument
CliOptions parseCli(int argc, char** argv);

void printUsage(std::ostream& os);

}  // namespace lops::app
