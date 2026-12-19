#pragma once
#include <string>

// 返回 tests/fixtures 下的绝对路径
inline std::string fixturePath(const std::string& relative) {
    return std::string(LOPS_FIXTURES_DIR) + "/" + relative;
}
