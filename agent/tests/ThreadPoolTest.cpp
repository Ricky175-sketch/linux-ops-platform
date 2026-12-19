#include <gtest/gtest.h>

#include <atomic>
#include <stdexcept>
#include <vector>

#include "core/ThreadPool.hpp"

using namespace lops::core;

TEST(ThreadPoolTest, SubmitReturnsValueThroughFuture) {
    ThreadPool pool(2);
    auto future = pool.submit([](int a, int b) { return a + b; }, 2, 3);
    EXPECT_EQ(future.get(), 5);
}

TEST(ThreadPoolTest, RunsManyTasks) {
    ThreadPool pool(4);
    std::atomic<int> sum{0};
    std::vector<std::future<void>> futures;
    for (int i = 0; i < 1000; ++i) {
        futures.push_back(pool.submit([&sum] { sum.fetch_add(1); }));
    }
    for (auto& future : futures)
        future.get();
    EXPECT_EQ(sum.load(), 1000);
}

TEST(ThreadPoolTest, ExceptionPropagatesThroughFuture) {
    ThreadPool pool(1);
    auto future = pool.submit([]() -> int { throw std::runtime_error("boom"); });
    EXPECT_THROW(future.get(), std::runtime_error);
}

TEST(ThreadPoolTest, DrainsQueuedTasksBeforeExit) {
    std::atomic<int> executed{0};
    {
        ThreadPool pool(1);
        for (int i = 0; i < 50; ++i)
            pool.submit([&executed] { executed.fetch_add(1); });
    }  // 析构：请求停止，队列中任务仍会执行完再退出
    EXPECT_EQ(executed.load(), 50);
}

TEST(ThreadPoolTest, ReportsThreadCount) {
    ThreadPool pool(3);
    EXPECT_EQ(pool.size(), 3u);
}
