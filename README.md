# thread-pool-cpp

A fixed-size, header-only thread pool in modern C++ (C++17) — mutex/condition-variable task queue, `std::future`-based results, graceful and immediate shutdown modes, and exception safety.

Built to demonstrate core concurrency fundamentals: mutual exclusion, condition variables vs. busy-waiting, producer-consumer queues, and safe multithreaded resource teardown.

```cpp
ThreadPool pool(4);

auto future = pool.submit([](int a, int b) { return a + b; }, 3, 4);
std::cout << future.get(); // 7
```

## Features

- **Header-only** — drop `include/ThreadPool.hpp` into any project, no build system integration required
- **Future-based results** — `submit()` returns a `std::future<ReturnType>`, so you get results or exceptions back on your own schedule
- **No busy-waiting** — idle worker threads block on a `condition_variable`, not a spin loop, so they cost ~0 CPU
- **Exception-safe** — a task that throws surfaces its exception through the caller's future instead of crashing a worker thread or corrupting the pool
- **Two shutdown modes** — `shutdown()` drains all queued work before exiting; `shutdownNow()` discards anything not already running
- **Zero dependencies** — pure STL (`<thread>`, `<mutex>`, `<condition_variable>`, `<future>`)

## Getting started

Requires a C++17 compiler and pthreads (any recent Linux/macOS toolchain has both by default).

```bash
git clone https://github.com/Abhinavv-933/thread-pool-cpp.git
cd thread-pool-cpp

make demo   # minimal usage example
make bench  # serial vs. pooled speedup on a CPU-bound workload
make test   # correctness, exception-safety, and concurrency checks
```

Optional, requires Valgrind:
```bash
make race-check   # runs the test suite under Helgrind to check for data races
```

## Usage

```cpp
#include "ThreadPool.hpp"

int main() {
    ThreadPool pool(4); // 4 worker threads

    std::vector<std::future<int>> results;
    for (int i = 1; i <= 8; ++i) {
        results.push_back(pool.submit([i] { return i * i; }));
    }

    for (auto& f : results) {
        std::cout << f.get() << " ";
    }

    pool.shutdown(); // optional — destructor also shuts down gracefully
}
```

## Benchmarks

`make bench` counts primes below 3,000,000 across 32 chunks, comparing serial execution against the pool at 2, 4, and `hardware_concurrency()` threads. Expect near-linear speedup up to your core count on a CPU-bound workload like this one.

> Note: on a single-core machine or a constrained container, the pool adds scheduling overhead with no parallelism gain — flat or slightly-worse-than-serial numbers there are expected, not a bug.

## Design decisions

**Why a `condition_variable` instead of a spin loop?**
Workers call `condition_.wait(lock, predicate)`, which atomically releases the mutex and sleeps the thread until notified. A spin loop (`while (queue.empty()) {}`) would burn 100% CPU per idle thread; the condition variable keeps idle threads at ~0% CPU.

**How does `submit()` return a value without the pool knowing task types?**
Each task is wrapped in a `std::packaged_task<ReturnType()>`, paired with a `std::future`. The pool itself only ever stores type-erased `std::function<void()>` — it doesn't need to know what any given task returns. The `packaged_task` carries that type information.

**Why wrap the `packaged_task` in a `shared_ptr` inside `submit()`?**
`std::function` requires its target to be copyable, but `std::packaged_task` is move-only. Wrapping it in a `shared_ptr` makes the capturing lambda copyable, satisfying `std::function`'s constraint, while the task still only runs once.

**How is shutdown safe — no deadlocks, no silently dropped work?**
`stop_` is set under the same mutex that guards the queue, then `notify_all()` wakes every worker. Each worker re-checks the predicate: in graceful mode it keeps draining until the queue is empty; in hard-shutdown mode it exits immediately. `shutdown()`/`shutdownNow()` then `join()` every thread, so the pool is never destroyed while a worker is still running.

**What stops a throwing task from taking down a worker thread?**
The worker loop wraps each task call in try/catch. Under the hood, the exception is already captured by the `packaged_task` machinery and re-thrown when the caller calls `.get()` on the future — the worker's own catch block just guards against an uncaught exception unwinding out of the thread function, which would otherwise call `std::terminate`.

## Known limitations

- **Single shared queue** — one lock guards all task submission/consumption, so this isn't the design to reach for at very high thread counts. A work-stealing pool (per-thread queues, steal-when-idle) removes that contention point — see [Intel TBB](https://github.com/oneapi-src/oneTBB) for a production example of that pattern.
- **FIFO only** — no task priority. A `priority_queue`-backed variant would support that.
- **Fixed thread count** — set at construction, no dynamic resizing.

## Project structure

```
include/ThreadPool.hpp   the implementation (single header)
src/main.cpp             minimal usage demo
benchmark/benchmark.cpp  serial vs. pooled speedup benchmark
tests/tests.cpp          correctness, exception-safety, concurrency tests
Makefile                 build targets: demo, bench, test, race-check
```

## Author

Built by **Abhinav Dwivedi** 