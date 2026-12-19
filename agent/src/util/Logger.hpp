#pragma once
#include <string>

namespace lops::util {

enum class LogLevel { Trace, Debug, Info, Warn, Error, Off };

// 解析配置中的日志级别字符串（trace/debug/info/warn/error/off）
LogLevel parseLogLevel(const std::string& s);

// 初始化 spdlog 默认 logger。file 为空输出到 stderr，否则写入文件。
// 之后代码直接使用 spdlog::info()/debug()/warn()/error()。
void initLogger(LogLevel level, const std::string& file);

}  // namespace lops::util
