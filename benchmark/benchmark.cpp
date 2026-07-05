#include "ThreadPool.hpp"
#include <iostream>
#include <vector>
#include <chrono>
#include <numeric>

static bool isPrime(long n) {
    if (n < 2) return false;
    for (long i = 2; i * i <= n; ++i) {
        if (n % i == 0) return false;
    }
    return true;
}

static long countPrimesInRange(long start, long end) {
    long count = 0;
    for (long n = start; n < end; ++n) {
        if (isPrime(n)) ++count;
    }
    return count;
}

static long runSerial(long rangeEnd, int chunks) {
    long total = 0;
    long chunkSize = rangeEnd / chunks;
    for (int i = 0; i < chunks; ++i) {
        long start = i * chunkSize;
        long end = (i == chunks - 1) ? rangeEnd : start + chunkSize;
        total += countPrimesInRange(start, end);
    }
    return total;
}

static long runPooled(long rangeEnd, int chunks, size_t numThreads) {
    ThreadPool pool(numThreads);
    std::vector<std::future<long>> futures;
    futures.reserve(chunks);

    long chunkSize = rangeEnd / chunks;
    for (int i = 0; i < chunks; ++i) {
        long start = i * chunkSize;
        long end = (i == chunks - 1) ? rangeEnd : start + chunkSize;
        futures.push_back(pool.submit(countPrimesInRange, start, end));
    }

    long total = 0;
    for (auto& f : futures) total += f.get();
    return total;
}

template <class Fn>
static double timeMs(Fn&& fn) {
    auto t0 = std::chrono::high_resolution_clock::now();
    fn();
    auto t1 = std::chrono::high_resolution_clock::now();
    return std::chrono::duration<double, std::milli>(t1 - t0).count();
}

int main() {
    const long RANGE_END = 3'000'000;   // count primes below this
    const int CHUNKS = 32;              // work split into this many tasks

    std::cout << "Workload: counting primes below " << RANGE_END
              << " split into " << CHUNKS << " chunks\n\n";

    long serialResult = 0;
    double serialMs = timeMs([&] { serialResult = runSerial(RANGE_END, CHUNKS); });
    std::cout << "Serial (1 thread):        " << serialMs << " ms  (found "
              << serialResult << " primes)\n";

    for (size_t threads : {2u, 4u, std::thread::hardware_concurrency()}) {
        long pooledResult = 0;
        double ms = timeMs([&] { pooledResult = runPooled(RANGE_END, CHUNKS, threads); });
        double speedup = serialMs / ms;
        std::cout << "Pool with " << threads << " threads:      " << ms
                  << " ms  (speedup " << speedup << "x)"
                  << (pooledResult == serialResult ? "" : "  [MISMATCH - bug!]")
                  << "\n";
    }

    return 0;
}
