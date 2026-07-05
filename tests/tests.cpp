#include "ThreadPool.hpp"
#include <cassert>
#include <iostream>
#include <atomic>
#include <numeric>

static int failures = 0;
#define CHECK(cond) \
    do { if (!(cond)) { std::cerr << "FAILED: " #cond " (line " << __LINE__ << ")\n"; ++failures; } \
         else { std::cout << "ok: " #cond "\n"; } } while (0)


static void test_basic_results() {
    ThreadPool pool(4);
    std::vector<std::future<int>> futures;
    for (int i = 0; i < 100; ++i) {
        futures.push_back(pool.submit([i] { return i * i; }));
    }
    bool allCorrect = true;
    for (int i = 0; i < 100; ++i) {
        if (futures[i].get() != i * i) allCorrect = false;
    }
    CHECK(allCorrect);
}


static void test_exception_propagation() {
    ThreadPool pool(2);
    auto badFuture = pool.submit([]() -> int {
        throw std::runtime_error("intentional test failure");
    });
    auto goodFuture = pool.submit([] { return 42; });

    bool threw = false;
    try {
        badFuture.get();
    } catch (const std::runtime_error&) {
        threw = true;
    }
    CHECK(threw);
    CHECK(goodFuture.get() == 42); // pool must still be alive/working
}

static void test_actual_concurrency() {
    const int N = 4;
    ThreadPool pool(N);
    std::atomic<int> concurrentCount{0};
    std::atomic<int> maxObservedConcurrency{0};

    std::vector<std::future<void>> futures;
    for (int i = 0; i < N; ++i) {
        futures.push_back(pool.submit([&] {
            int now = ++concurrentCount;
            int prevMax = maxObservedConcurrency.load();
            while (now > prevMax &&
                   !maxObservedConcurrency.compare_exchange_weak(prevMax, now)) {}
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            --concurrentCount;
        }));
    }
    for (auto& f : futures) f.get();
    CHECK(maxObservedConcurrency.load() > 1); 
}

static void test_graceful_shutdown_drains_queue() {
    auto pool = std::make_unique<ThreadPool>(1);
    std::atomic<int> completed{0};
    for (int i = 0; i < 20; ++i) {
        pool->submit([&] { ++completed; });
    }
    pool->shutdown(); 
    CHECK(completed.load() == 20);
}

int main() {
    test_basic_results();
    test_exception_propagation();
    test_actual_concurrency();
    test_graceful_shutdown_drains_queue();

    std::cout << "\n" << (failures == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED") << "\n";
    return failures == 0 ? 0 : 1;
}
