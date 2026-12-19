#pragma once
#include <algorithm>
#include <condition_variable>
#include <deque>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <stop_token>
#include <thread>
#include <type_traits>
#include <vector>

// 固定线程数的线程池（C++20 std::jthread + std::stop_token）：
// - submit() 返回 future，异常通过 future 传回；
// - 析构时请求停止，工作线程会把队列中剩余任务执行完再退出（优雅收尾）。
namespace lops::core {

class ThreadPool {
public:
    explicit ThreadPool(std::size_t threadCount = defaultThreadCount());
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    template <class F, class... Args>
    auto submit(F&& f, Args&&... args)
        -> std::future<std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>> {
        using R = std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>;
        auto task = std::make_shared<std::packaged_task<R()>>(
            std::bind(std::forward<F>(f), std::forward<Args>(args)...));
        std::future<R> future = task->get_future();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (stopSource_.stop_requested())
                throw std::runtime_error("ThreadPool: 已停止，拒绝新任务");
            queue_.emplace_back([task] { (*task)(); });
        }
        cv_.notify_one();
        return future;
    }

    std::size_t size() const noexcept { return workers_.size(); }

    static std::size_t defaultThreadCount() noexcept {
        const unsigned hw = std::thread::hardware_concurrency();
        return std::max(2u, hw / 2u);
    }

private:
    void workerLoop(std::stop_token stopToken);

    std::stop_source stopSource_;
    std::vector<std::jthread> workers_;
    std::condition_variable_any cv_;
    std::mutex mutex_;
    std::deque<std::function<void()>> queue_;
};

}  // namespace lops::core
