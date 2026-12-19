#include <exception>
#include <iostream>

#include <spdlog/spdlog.h>

#include "app/Agent.hpp"
#include "app/CliOptions.hpp"
#include "app/Version.hpp"
#include "config/Config.hpp"
#include "util/Logger.hpp"

int main(int argc, char** argv) {
    using namespace lops;
    try {
        const auto options = app::parseCli(argc, argv);
        if (options.help) {
            app::printUsage(std::cout);
            return 0;
        }
        if (options.version) {
            std::cout << "lops-agent " << app::kVersion << '\n';
            return 0;
        }

        auto cfg = config::loadConfig(options.configPath);
        util::initLogger(options.logLevel.value_or(cfg.log.level), cfg.log.file);
        spdlog::info("配置文件: {}", options.configPath);

        app::Agent agent(std::move(cfg));
        return agent.run(options);
    } catch (const std::exception& e) {
        spdlog::error("致命错误: {}", e.what());
        return 1;
    }
}
