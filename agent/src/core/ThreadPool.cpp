#include "core/ThreadPool.hpp"

namespace lops::core {

ThreadPool::ThreadPool(std::size_t threadCount) {
    if (threadCount == 0)
        threadCount = 1;
    workers_.reserve(threadCount);
    for (std::size_t i = 0; i < threadCount; ++i) {
        // 工作线程共享同一个 stop_source，析构时统一请求停止
        workers_.emplace_back([this, token = stopSource_.get_token()] { workerLoop(token); });
    }
}

ThreadPool::~ThreadPool() {
    stopSource_.request_stop();
    cv_.notify_all();
    // jthread 析构会 join；workerLoop 在停止请求后会先清空队列再退出
    workers_.clear();
}

void ThreadPool::workerLoop(std::stop_token stopToken) {
    for (;;) {
        std::function<void()> task;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            // 返回 false：已请求停止且队列为空 -> 退出；返回 true：拿到任务（即使已请求停止）
            if (!cv_.wait(lock, stopToken, [this] { return !queue_.empty(); }))
                return;
            task = std::move(queue_.front());
            queue_.pop_front();
        }
        task();
    }
}

}  // namespace lops::core
