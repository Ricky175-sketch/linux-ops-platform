#include "config/Config.hpp"

#include <stdexcept>
#include <string>

#include <spdlog/spdlog.h>
#include <yaml-cpp/yaml.h>

namespace lops::config {

namespace {

// 读取 node[key]，缺失时返回默认值；类型不匹配则抛出带字段名的错误
template <class T>
T getOr(const YAML::Node& node, const char* key, T defaultValue) {
    if (!node || !node[key])
        return defaultValue;
    try {
        return node[key].as<T>();
    } catch (const YAML::Exception& e) {
        throw std::runtime_error(std::string("配置字段类型错误: ") + key + " (" + e.what() + ")");
    }
}

template <class T>
std::vector<T> getVectorOr(const YAML::Node& node, const char* key, std::vector<T> defaultValue) {
    if (!node || !node[key])
        return defaultValue;
    try {
        return node[key].as<std::vector<T>>();
    } catch (const YAML::Exception& e) {
        throw std::runtime_error(std::string("配置字段类型错误: ") + key + " (" + e.what() + ")");
    }
}

}  // namespace

AgentConfig loadConfig(const std::string& path) {
    YAML::Node root;
    try {
        root = YAML::LoadFile(path);
    } catch (const YAML::BadFile&) {
        throw std::runtime_error("无法打开配置文件: " + path);
    } catch (const YAML::Exception& e) {
        throw std::runtime_error("配置文件解析失败: " + path + " (" + e.what() + ")");
    }
    // 空文件或仅含注释时 yaml-cpp 得到 Null 节点，视为空映射，全部使用默认值
    if (root.IsNull())
        root = YAML::Load("{}");
    if (!root.IsMap())
        throw std::runtime_error("配置文件顶层必须是映射: " + path);

    AgentConfig cfg;
    cfg.procRoot = getOr<std::string>(root, "proc_root", cfg.procRoot);

    if (const YAML::Node log = root["log"]; log) {
        if (auto level = getOr<std::string>(log, "level", ""); !level.empty()) {
            try {
                cfg.log.level = util::parseLogLevel(level);
            } catch (const std::invalid_argument& e) {
                throw std::runtime_error(std::string("log.level 无效: ") + e.what());
            }
        }
        cfg.log.file = getOr<std::string>(log, "file", "");
    }

    const YAML::Node collect = root["collect"];
    const long intervalMs = getOr<long>(collect, "interval_ms", 5000);
    if (intervalMs < 100)
        throw std::runtime_error("collect.interval_ms 不能小于 100");
    cfg.collect.interval = std::chrono::milliseconds(intervalMs);

    if (const YAML::Node cpu = collect["cpu"]; cpu) {
        cfg.collect.cpu.enabled = getOr<bool>(cpu, "enabled", true);
        cfg.collect.cpu.perCore = getOr<bool>(cpu, "per_core", true);
    }
    if (const YAML::Node mem = collect["memory"]; mem) {
        cfg.collect.memory.enabled = getOr<bool>(mem, "enabled", true);
    }
    if (const YAML::Node disk = collect["disk"]; disk) {
        cfg.collect.disk.enabled = getOr<bool>(disk, "enabled", true);
        cfg.collect.disk.mounts = getVectorOr<std::string>(disk, "mounts", {"/"});
    }
    if (const YAML::Node load = collect["load"]; load) {
        cfg.collect.load.enabled = getOr<bool>(load, "enabled", true);
    }
    if (const YAML::Node net = collect["network"]; net) {
        cfg.collect.network.enabled = getOr<bool>(net, "enabled", true);
        cfg.collect.network.interfaces = getVectorOr<std::string>(net, "interfaces", {});
    }
    if (const YAML::Node procs = collect["processes"]; procs) {
        cfg.collect.processes.enabled = getOr<bool>(procs, "enabled", true);
        cfg.collect.processes.topN = getOr<int>(procs, "top_n", 10);
    }
    if (cfg.collect.processes.topN < 1 || cfg.collect.processes.topN > 100) {
        throw std::runtime_error("collect.processes.top_n 必须在 1~100 之间");
    }
    if (cfg.collect.disk.mounts.empty()) {
        throw std::runtime_error("collect.disk.mounts 不能为空");
    }

    spdlog::debug("配置已加载: {}", path);
    return cfg;
}

}  // namespace lops::config
