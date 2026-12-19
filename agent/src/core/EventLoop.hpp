#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

#include <signal.h>

#include "util/UniqueFd.hpp"

// 基于 epoll 的事件循环：
// - 单线程（IO 线程）驱动所有 fd 事件、定时器、信号；
// - 定时器用「一个 timerfd + 按到期时间排序的 map」实现，而不是每个定时器一个 fd；
// - 其它线程通过 runInLoop() 把任务投递回 IO 线程（eventfd 唤醒）；
// - 阻塞操作（/proc 扫描、statvfs 等）不应在这里执行，交给 ThreadPool。
namespace lops::core {

using Clock = std::chrono::steady_clock;
using Duration = Clock::duration;
using Task = std::function<void()>;

struct TimerId {
    std::uint64_t value = 0;
};

class EventLoop {
public:
    using FdCallback = std::function<void(std::uint32_t events)>;
    using SignalHandler = std::function<void()>;

    // 构造时阻塞一组常见信号（SIGINT/SIGTERM/SIGHUP/SIGCHLD/SIGUSR1/SIGUSR2），
    // 之后创建的线程会继承该屏蔽字，信号统一由 signalfd 在 IO 线程处理。
    // 注意：EventLoop 必须在其它线程（如 ThreadPool）创建之前构造。
    EventLoop();
    ~EventLoop() = default;

    EventLoop(const EventLoop&) = delete;
    EventLoop& operator=(const EventLoop&) = delete;

    // 阻塞运行直到 stop()。只能由一个线程调用。
    void run();

    // 线程安全；可在任意线程（含 IO 线程内的回调）调用
    void stop();

    // 在 IO 线程执行 task；若当前已在 IO 线程则立即执行。线程安全。
    void runInLoop(Task task);

    // ---- 以下接口只允许在 IO 线程调用（run() 之后，或 run() 之前的配置阶段）----
    TimerId runAfter(Duration delay, Task task);
    TimerId runEvery(Duration interval, Task task);
    void cancelTimer(TimerId id);

    // 注册 fd 事件回调（不接管 fd 的所有权）
    void addFd(int fd, std::uint32_t events, FdCallback callback);
    void modFd(int fd, std::uint32_t events);
    void removeFd(int fd);

    // 注册信号处理函数；信号必须是构造时已阻塞的集合之一
    void addSignal(int signum, SignalHandler handler);

    bool isInLoopThread() const noexcept { return std::this_thread::get_id() == loopThread_; }

private:
    struct Timer {
        std::uint64_t id = 0;
        Duration interval{};  // 0 表示一次性
        Task task;
        bool active = true;
    };
    struct FdWatcher {
        std::uint32_t events = 0;
        FdCallback callback;
    };

    TimerId schedule(Clock::time_point when, Duration interval, Task task);
    void wakeup();
    void runPendingTasks();
    void handleTimerFd();
    void handleSignalFd();
    void armTimerFd();

    util::UniqueFd epollFd_;
    util::UniqueFd eventFd_;
    util::UniqueFd timerFd_;
    util::UniqueFd signalFd_;
    sigset_t signalMask_{};
    std::map<int, SignalHandler> signalHandlers_;

    std::thread::id loopThread_;
    std::atomic<bool> running_{false};

    std::mutex mutex_;
    std::deque<Task> pendingTasks_;

    std::multimap<Clock::time_point, std::shared_ptr<Timer>> timers_;
    std::map<std::uint64_t, std::shared_ptr<Timer>> timersById_;
    std::uint64_t nextTimerId_ = 1;

    std::map<int, FdWatcher> watchers_;
};

}  // namespace lops::core
