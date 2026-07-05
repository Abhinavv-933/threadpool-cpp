# C++ Thread Pool

A fixed-size thread pool in modern C++ (C++17) with a lock/condition-variable
task queue, `std::future`-based result retrieval, exception safety, and
graceful vs. immediate shutdown modes.

## Why this exists

Built to demonstrate concurrent programming fundamentals: mutual exclusion,
condition variables (vs. busy-waiting), producer-consumer queues, and safe
resource teardown — skills that come up directly in systems/performance
engineering interviews.

## Build & run

Requires g++ with C++17 and pthreads (any recent Linux/macOS toolchain has both).

```
make demo   # basic usage example
make bench  # single-thread vs. pooled speedup on a prime-counting workload
make test   # correctness + concurrency + exception-safety checks
```

Optional (requires valgrind installed):
```
make race-check   # runs the test suite under helgrind to check for data races
```

## Design decisions (read this before an interview)

**Why a condition_variable instead of a spin loop?**
Worker threads call `condition_.wait(lock, predicate)`, which atomically
releases the mutex and puts the thread to sleep until notified. A spin loop
(`while (queue.empty()) {}`) would burn 100% CPU on every idle worker thread.
The condition variable means idle threads cost ~0 CPU.

**How does `submit()` return a value if the pool doesn't know task types?**
Each task is wrapped in a `std::packaged_task<ReturnType()>`, which pairs the
callable with a `std::future`. The pool itself only ever stores
`std::function<void()>` (type-erased) — it doesn't need to know or care what
each task returns. The `packaged_task` is what remembers the return type.

**Why `std::shared_ptr` around the packaged_task in submit()?**
`std::function` requires its target to be copyable, but `std::packaged_task`
is move-only. Wrapping it in a `shared_ptr` makes the lambda that captures it
copyable, satisfying `std::function`'s requirement, while still only running
the task once.

**How is shutdown made safe (no deadlock, no dropped tasks by default)?**
`stop_` is set under the same mutex that guards the queue, then
`notify_all()` wakes every worker. Each worker re-checks the predicate: if
`stop_` is true and (graceful mode and queue is empty) OR (hard-shutdown
mode), it exits; otherwise it keeps draining the queue. `shutdown()` then
`join()`s every thread, so the destructor never returns while a worker is
still running.

**What stops one bad task from crashing a worker thread?**
The worker loop wraps `task()` in a try/catch. Since the task is really
invoking the `packaged_task`, any exception thrown inside the user's callable
is already captured by the `packaged_task` machinery and stored for later —
it will be re-thrown when the caller calls `.get()` on the future. The
worker's own catch block just prevents an *uncaught* exception from unwinding
out of the thread function (which would call `std::terminate`).

**What's an actual race condition this design avoids?**
Without the mutex around `taskQueue_`, two workers could simultaneously call
`queue.front()`/`queue.pop()` and either read the same task twice or corrupt
the internal queue state (e.g. via a torn read on the underlying deque). The
mutex around every queue access — including the `pendingTasks()` accessor —
prevents that.

## Known limitations (be ready to name these if asked "what would you improve?")

- Single shared queue = single point of lock contention. A production-grade
  pool (e.g. Intel TBB) uses **per-thread work-stealing queues** so threads
  mostly touch their own queue and only steal from others when idle.
- No task priority — all tasks are FIFO. A priority_queue variant would let
  urgent work jump ahead.
- No dynamic resizing — thread count is fixed at construction.

## Benchmark caveat

The benchmark compares serial execution against the pool across 1/2/4/all
available cores. Speedup will only appear on a machine with more than 1
physical/logical core — on a single-core machine (or a constrained VM), the
pool adds scheduling overhead with no parallelism gain, so numbers will look
flat or slightly worse than serial. That's expected, not a bug.
