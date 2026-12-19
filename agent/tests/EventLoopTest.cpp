#include <gtest/gtest.h>

#include <unistd.h>
#include <atomic>
#include <chrono>
#include <csignal>
#include <future>
#include <string>
#include <thread>

#include <sys/epoll.h>

#include "core/EventLoop.hpp"

using namespace lops::core;
using namespace std::chrono_literals;

TEST(EventLoopTest, RunAfterFiresOnce) {
    EventLoop loop;
    std::promise<void> fired;
    auto future = fired.get_future();
    loop.runAfter(20ms, [&fired] { fired.set_value(); });

    std::jthread runner([&loop] { loop.run(); });
    EXPECT_EQ(future.wait_for(2s), std::future_status::ready);
    loop.stop();
    runner.join();
}

TEST(EventLoopTest, RunEveryFiresRepeatedlyAndCanBeCancelled) {
    EventLoop loop;
    std::atomic<int> count{0};
    TimerId id;
    id = loop.runEvery(10ms, [&] {
        if (++count == 3) {
            loop.cancelTimer(id);
            loop.stop();
        }
    });
    loop.run();  // 回调中 stop()，run() 返回
    EXPECT_EQ(count.load(), 3);
}

TEST(EventLoopTest, RunInLoopExecutesOnLoopThread) {
    EventLoop loop;
    std::jthread runner([&loop] { loop.run(); });
    std::this_thread::sleep_for(20ms);  // 等 loop 线程进入 epoll_wait

    std::promise<std::thread::id> promise;
    auto future = promise.get_future();
    loop.runInLoop([&] { promise.set_value(std::this_thread::get_id()); });

    EXPECT_EQ(future.get(), runner.get_id());
    loop.stop();
    runner.join();
}

TEST(EventLoopTest, HandlesSignalViaSignalfd) {
    EventLoop loop;
    std::promise<int> promise;
    auto future = promise.get_future();
    loop.addSignal(SIGUSR1, [&promise] { promise.set_value(SIGUSR1); });

    std::jthread runner([&loop] { loop.run(); });
    std::this_thread::sleep_for(20ms);
    ::kill(::getpid(), SIGUSR1);  // 进程级信号进入共享 pending 队列，signalfd 可读

    EXPECT_EQ(future.wait_for(2s), std::future_status::ready);
    loop.stop();
    runner.join();
}

TEST(EventLoopTest, FdEventsAreDispatched) {
    EventLoop loop;
    int pipeFd[2];
    ASSERT_EQ(::pipe(pipeFd), 0);

    std::promise<std::string> promise;
    auto future = promise.get_future();
    loop.addFd(pipeFd[0], EPOLLIN, [&, readFd = pipeFd[0]](std::uint32_t events) {
        EXPECT_TRUE(events & EPOLLIN);
        char buf[8];
        const ssize_t n = ::read(readFd, buf, sizeof(buf));
        promise.set_value(std::string(buf, static_cast<std::size_t>(n)));
    });

    std::jthread runner([&loop] { loop.run(); });
    std::this_thread::sleep_for(20ms);
    ASSERT_EQ(::write(pipeFd[1], "ping", 4), 4);
    EXPECT_EQ(future.get(), "ping");

    loop.stop();
    runner.join();
    ::close(pipeFd[0]);
    ::close(pipeFd[1]);
}
