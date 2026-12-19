#include "core/EventLoop.hpp"

#include <cerrno>
#include <stdexcept>
#include <system_error>
#include <vector>

#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/signalfd.h>
#include <sys/timerfd.h>
#include <unistd.h>

#include <spdlog/spdlog.h>

namespace lops::core {

namespace {

void throwSystemError(const char* what) {
    throw std::system_error(errno, std::generic_category(), what);
}

}  // namespace

EventLoop::EventLoop() {
    epollFd_.reset(::epoll_create1(EPOLL_CLOEXEC));
    if (!epollFd_)
        throwSystemError("epoll_create1");
    eventFd_.reset(::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC));
    if (!eventFd_)
        throwSystemError("eventfd");
    timerFd_.reset(::timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC));
    if (!timerFd_)
        throwSystemError("timerfd_create");

    // 写入已关闭的 socket 时收到 SIGPIPE 的默认行为是终止进程，这里直接忽略
    ::signal(SIGPIPE, SIG_IGN);

    // 阻塞信号并交给 signalfd；pthread_sigmask 只影响当前线程及之后创建的线程，
    // 所以 EventLoop 必须先于 ThreadPool 构造
    ::sigemptyset(&signalMask_);
    for (int s : {SIGINT, SIGTERM, SIGHUP, SIGCHLD, SIGUSR1, SIGUSR2})
        ::sigaddset(&signalMask_, s);
    if (::pthread_sigmask(SIG_BLOCK, &signalMask_, nullptr) != 0)
        throwSystemError("pthread_sigmask");
    signalFd_.reset(::signalfd(-1, &signalMask_, SFD_NONBLOCK | SFD_CLOEXEC));
    if (!signalFd_)
        throwSystemError("signalfd");

    // 内部三个 fd 都注册 EPOLLIN
    for (int fd : {eventFd_.get(), timerFd_.get(), signalFd_.get()}) {
        ::epoll_event ev{};
        ev.events = EPOLLIN;
        ev.data.fd = fd;
        if (::epoll_ctl(epollFd_.get(), EPOLL_CTL_ADD, fd, &ev) != 0)
            throwSystemError("epoll_ctl ADD");
    }
}

void EventLoop::run() {
    loopThread_ = std::this_thread::get_id();
    running_ = true;
    std::vector<::epoll_event> events(64);

    while (running_) {
        int n = ::epoll_wait(epollFd_.get(), events.data(), static_cast<int>(events.size()), -1);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            throwSystemError("epoll_wait");
        }
        for (int i = 0; i < n; ++i) {
            const int fd = events[i].data.fd;
            if (fd == eventFd_.get()) {
                runPendingTasks();
            } else if (fd == timerFd_.get()) {
                handleTimerFd();
            } else if (fd == signalFd_.get()) {
                handleSignalFd();
            } else {
                auto it = watchers_.find(fd);
                if (it == watchers_.end())
                    continue;
                // 先拷贝回调再调用：回调内部可能 removeFd 使迭代器失效
                FdCallback callback = it->second.callback;
                callback(events[i].events);
            }
        }
        if (n == static_cast<int>(events.size()))
            events.resize(events.size() * 2);
    }
}

void EventLoop::stop() {
    running_ = false;
    wakeup();
}

void EventLoop::runInLoop(Task task) {
    if (isInLoopThread()) {
        task();
        return;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        pendingTasks_.push_back(std::move(task));
    }
    wakeup();
}

void EventLoop::wakeup() {
    std::uint64_t one = 1;
    ssize_t ignored = ::write(eventFd_.get(), &one, sizeof(one));
    (void)ignored;
}

void EventLoop::runPendingTasks() {
    std::uint64_t counter = 0;
    while (::read(eventFd_.get(), &counter, sizeof(counter)) ==
           static_cast<ssize_t>(sizeof(counter))) {
    }
    std::deque<Task> tasks;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        tasks.swap(pendingTasks_);
    }
    for (auto& task : tasks)
        task();
}

TimerId EventLoop::runAfter(Duration delay, Task task) {
    return schedule(Clock::now() + delay, Duration::zero(), std::move(task));
}

TimerId EventLoop::runEvery(Duration interval, Task task) {
    if (interval <= Duration::zero())
        throw std::invalid_argument("timer interval must be positive");
    return schedule(Clock::now() + interval, interval, std::move(task));
}

TimerId EventLoop::schedule(Clock::time_point when, Duration interval, Task task) {
    auto timer = std::make_shared<Timer>();
    timer->id = nextTimerId_++;
    timer->interval = interval;
    timer->task = std::move(task);
    timersById_.emplace(timer->id, timer);
    timers_.emplace(when, timer);
    armTimerFd();
    return TimerId{timer->id};
}

void EventLoop::cancelTimer(TimerId id) {
    auto it = timersById_.find(id.value);
    if (it == timersById_.end())
        return;
    // 只标记失效，multimap 中的节点在到期时惰性删除
    it->second->active = false;
    timersById_.erase(it);
    armTimerFd();
}

void EventLoop::handleTimerFd() {
    std::uint64_t expirations = 0;
    while (::read(timerFd_.get(), &expirations, sizeof(expirations)) ==
           static_cast<ssize_t>(sizeof(expirations))) {
    }

    const auto now = Clock::now();
    for (;;) {
        auto it = timers_.begin();
        if (it == timers_.end() || it->first > now)
            break;
        const auto when = it->first;
        auto timer = it->second;
        timers_.erase(it);

        if (!timer->active) {
            timersById_.erase(timer->id);
            continue;
        }
        if (timer->interval > Duration::zero()) {
            // 以原到期时间为基准累加，避免漂移；落后太多则跳过错过的周期，不连续补发
            auto next = when + timer->interval;
            if (next <= now)
                next = now + timer->interval;
            timers_.emplace(next, timer);
        } else {
            timersById_.erase(timer->id);
        }
        timer->task();
    }
    armTimerFd();
}

void EventLoop::armTimerFd() {
    ::itimerspec spec{};
    if (!timers_.empty()) {
        const auto earliest = timers_.begin()->first;
        const auto now = Clock::now();
        auto delta = earliest > now ? earliest - now : Duration::zero();
        auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(delta).count();
        if (ns <= 0)
            ns = 1;
        spec.it_value.tv_sec = static_cast<time_t>(ns / 1'000'000'000);
        spec.it_value.tv_nsec = static_cast<long>(ns % 1'000'000'000);
    }
    if (::timerfd_settime(timerFd_.get(), 0, &spec, nullptr) != 0) {
        spdlog::warn("timerfd_settime 失败: {}",
                     std::error_code(errno, std::generic_category()).message());
    }
}

void EventLoop::handleSignalFd() {
    for (;;) {
        ::signalfd_siginfo info{};
        ssize_t n = ::read(signalFd_.get(), &info, sizeof(info));
        if (n != static_cast<ssize_t>(sizeof(info)))
            break;
        auto it = signalHandlers_.find(info.ssi_signo);
        if (it != signalHandlers_.end())
            it->second();
    }
}

void EventLoop::addSignal(int signum, SignalHandler handler) {
    if (!::sigismember(&signalMask_, signum)) {
        spdlog::warn("信号 {} 未在构造时阻塞，可能在其它线程被默认处理", signum);
    }
    signalHandlers_[signum] = std::move(handler);
}

void EventLoop::addFd(int fd, std::uint32_t events, FdCallback callback) {
    ::epoll_event ev{};
    ev.events = events;
    ev.data.fd = fd;
    if (::epoll_ctl(epollFd_.get(), EPOLL_CTL_ADD, fd, &ev) != 0)
        throwSystemError("epoll_ctl ADD");
    watchers_[fd] = FdWatcher{events, std::move(callback)};
}

void EventLoop::modFd(int fd, std::uint32_t events) {
    ::epoll_event ev{};
    ev.events = events;
    ev.data.fd = fd;
    if (::epoll_ctl(epollFd_.get(), EPOLL_CTL_MOD, fd, &ev) != 0)
        throwSystemError("epoll_ctl MOD");
    auto it = watchers_.find(fd);
    if (it != watchers_.end())
        it->second.events = events;
}

void EventLoop::removeFd(int fd) {
    ::epoll_ctl(epollFd_.get(), EPOLL_CTL_DEL, fd, nullptr);
    watchers_.erase(fd);
}

}  // namespace lops::core
