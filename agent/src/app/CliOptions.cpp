#include "app/CliOptions.hpp"

#include <cstring>
#include <ostream>
#include <stdexcept>
#include <string_view>

namespace lops::app {

namespace {

std::string nextArg(int argc, char** argv, int& index, const char* option) {
    if (index + 1 >= argc)
        throw std::invalid_argument(std::string("参数缺少值: ") + option);
    return argv[++index];
}

}  // namespace

CliOptions parseCli(int argc, char** argv) {
    CliOptions options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--config") {
            options.configPath = nextArg(argc, argv, i, "--config");
        } else if (arg == "--dump") {
            options.dump = true;
        } else if (arg == "--version") {
            options.version = true;
        } else if (arg == "--help" || arg == "-h") {
            options.help = true;
        } else if (arg == "--log-level") {
            options.logLevel = util::parseLogLevel(nextArg(argc, argv, i, "--log-level"));
        } else if (arg.rfind("--config=", 0) == 0) {
            options.configPath = std::string(arg.substr(9));
        } else if (arg.rfind("--log-level=", 0) == 0) {
            options.logLevel = util::parseLogLevel(std::string(arg.substr(12)));
        } else {
            throw std::invalid_argument("未知参数: " + std::string(arg));
        }
    }
    return options;
}

void printUsage(std::ostream& os) {
    os << "lops-agent - Linux 设备监控 Agent\n"
          "\n用法:\n"
          "  lops-agent [选项]\n"
          "\n选项:\n"
          "  --config <path>      配置文件路径（默认 /etc/lops/agent.yaml）\n"
          "  --dump               采样两次后输出指标 JSON 并退出（用于调试）\n"
          "  --log-level <level>  覆盖日志级别: trace/debug/info/warn/error/off\n"
          "  --version            输出版本号\n"
          "  -h, --help           显示帮助\n";
}

}  // namespace lops::app
