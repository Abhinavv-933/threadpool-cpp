#include "ThreadPool.hpp"
#include <iostream>
#include <vector>

int main() {
    ThreadPool pool(4); 

    std::vector<std::future<int>> results;
    for (int i = 1; i <= 8; ++i) {
        results.push_back(pool.submit([i] {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            return i * i;
        }));
    }

    std::cout << "Submitted 8 tasks to a 4-thread pool.\n";
    std::cout << "Squares: ";
    for (auto& f : results) {
        std::cout << f.get() << " ";
    }
    std::cout << "\n";

    pool.shutdown();
    return 0;
}
