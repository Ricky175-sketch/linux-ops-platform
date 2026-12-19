#pragma once
#include <unistd.h>

namespace lops::util {

// POSIX 文件描述符的 RAII 包装：不可拷贝、可移动，析构时 close。
// EventLoop / 文件读取都用它保证异常安全，不出现 fd 泄漏。
class UniqueFd {
public:
    UniqueFd() = default;
    explicit UniqueFd(int fd) noexcept : fd_(fd) {}
    ~UniqueFd() { reset(); }

    UniqueFd(const UniqueFd&) = delete;
    UniqueFd& operator=(const UniqueFd&) = delete;

    UniqueFd(UniqueFd&& other) noexcept : fd_(other.release()) {}
    UniqueFd& operator=(UniqueFd&& other) noexcept {
        if (this != &other)
            reset(other.release());
        return *this;
    }

    int get() const noexcept { return fd_; }
    explicit operator bool() const noexcept { return fd_ >= 0; }

    // 交出所有权，调用方负责 close
    int release() noexcept {
        int fd = fd_;
        fd_ = -1;
        return fd;
    }

    // 关闭当前 fd 并接管新 fd（默认 -1 表示仅关闭）
    void reset(int fd = -1) noexcept {
        if (fd_ >= 0 && fd_ != fd)
            ::close(fd_);
        fd_ = fd;
    }

private:
    int fd_ = -1;
};

}  // namespace lops::util
