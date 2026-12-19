#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace lops::util {

// 读取整个文件。使用 read() 循环而不是 ifstream，因为 /proc 下的文件
// stat 报告的 size 为 0，按大小读取会得到空内容。失败返回 false。
bool readFile(const std::string& path, std::string& out);

// 去掉首尾空白字符
std::string_view trim(std::string_view s);

// 按空白字符切分为字段（空字段自动跳过）
std::vector<std::string_view> splitFields(std::string_view line);

}  // namespace lops::util
