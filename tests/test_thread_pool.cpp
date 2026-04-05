#include <atomic>
#include <exception>
#include <future>
#include <iostream>
#include <stdexcept>

#include "thread_pool.hpp"

int main() {
    try {
        std::atomic<int> completed{0};
        {
            ThreadPool pool{4, 100};
            for (int i = 0; i < 20; ++i) {
                ThreadPool::Task task{
                    [&completed] {
                        completed.fetch_add(1, std::memory_order_relaxed);
                    }
                };
                if (!pool.try_submit(std::move(task))) {
                    throw std::runtime_error("Task submission failed");
                }
            }
            pool.close();

            // No tasks should be accepted after closure.
            if (pool.try_submit(ThreadPool::Task{[]{}})) {
                throw std::runtime_error("Closed pool accepted task");
            }

            // Destructor joins all workers.
        }

        std::cout << "Completed tasks: " << completed.load() << std::endl;

        if (completed.load() != 20) {
            throw std::runtime_error("Not all tasks were executed");
        }

        std::cout << "[PASS] Task execution\n";
        std::cout << "[PASS] Queue draining\n";
        std::cout << "[PASS] Shutdown and thread joining\n";
        std::cout << "[PASS] Rejection after closure\n";
        std::cout << "\nAll thread pool smoke tests passed.\n";

    } catch (const std::exception& error) {
        std::cerr << "[FAIL] " << error.what() << '\n';
        return 1;
    }
    return 0;
}
