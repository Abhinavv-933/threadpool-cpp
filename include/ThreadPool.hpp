#pragma once

#include <vector>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <future>
#include <functional>
#include <stdexcept>
#include <atomic>

class ThreadPool {
public:
    explicit ThreadPool(size_t numThreads = std::thread::hardware_concurrency())
        : stop_(false), discardPending_(false)
    {
        if (numThreads == 0) numThreads = 1;
        workers_.reserve(numThreads);
        for (size_t i = 0; i < numThreads; ++i) {
            workers_.emplace_back([this] { workerLoop(); });
        }
    }

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;


    template <class F, class... Args>
    auto submit(F&& f, Args&&... args) -> std::future<std::invoke_result_t<F, Args...>>
    {
        using ReturnType = std::invoke_result_t<F, Args...>;

        auto boundTask = std::make_shared<std::packaged_task<ReturnType()>>(
            std::bind(std::forward<F>(f), std::forward<Args>(args)...)
        );
        std::future<ReturnType> resultFuture = boundTask->get_future();

        {
            std::unique_lock<std::mutex> lock(queueMutex_);
            if (stop_) {
                throw std::runtime_error("submit() called on a stopped ThreadPool");
            }
            taskQueue_.emplace([boundTask]() { (*boundTask)(); });
        }
        condition_.notify_one();
        return resultFuture;
    }

    size_t threadCount() const { return workers_.size(); }
    size_t pendingTasks() const {
        std::unique_lock<std::mutex> lock(queueMutex_);
        return taskQueue_.size();
    }

    void shutdown() { doShutdown(false); }

    
    void shutdownNow() { doShutdown(true); }

    ~ThreadPool() {
        if (!stop_) shutdown();
    }

private:
    void workerLoop() {
        for (;;) {
            std::function<void()> task;
            {
                std::unique_lock<std::mutex> lock(queueMutex_);
                condition_.wait(lock, [this] {
                    return stop_ || !taskQueue_.empty();
                });

                if (stop_ && (discardPending_ || taskQueue_.empty())) {
                    return; 
                }

                task = std::move(taskQueue_.front());
                taskQueue_.pop();
            }

            try {
                task();
            } catch (...) {
            }
        }
    }

    void doShutdown(bool discard) {
        {
            std::unique_lock<std::mutex> lock(queueMutex_);
            if (stop_) return;
            stop_ = true;
            discardPending_ = discard;
        }
        condition_.notify_all();
        for (auto& worker : workers_) {
            if (worker.joinable()) worker.join();
        }
    }

    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> taskQueue_;

    mutable std::mutex queueMutex_;
    std::condition_variable condition_;
    std::atomic<bool> stop_;
    bool discardPending_;
};
