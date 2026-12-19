#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace lops::collectors {

// /proc 读取器。根路径可配置：默认 /proc；单元测试指向 fixtures 目录，
// 这样采集器解析逻辑可以在任何机器上测试，而不依赖真实的 /proc。
class ProcReader {
public:
    explicit ProcReader(std::string root = "/proc");

    const std::string& root() const noexcept { return root_; }
    void setRoot(std::string root) { root_ = std::move(root); }

    std::string path(std::string_view rel) const;
    bool read(std::string_view rel, std::string& out) const;

    // 列出根目录下所有以数字命名的子目录，即进程 pid，升序返回
    std::vector<int> listPids() const;

private:
    std::string root_;
};

// 解析 /proc/meminfo 这类 "key:  value [kB]" 格式的文件，返回 key -> 数值（已换算为字节）
std::unordered_map<std::string, std::uint64_t> parseKiloByteFile(const std::string& content);

}  // namespace lops::collectors
