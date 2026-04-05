#pragma once

#include <cstddef>
#include <future>
#include <thread>
#include <vector>

#include "bounded_queue.hpp"

class ThreadPool {
public:
    using Task = std::packaged_task<void()>;

    ThreadPool(
        std::size_t worker_count,
        std::size_t queue_capacity
    );

    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(ThreadPool&&) = delete;

    [[nodiscard]] bool try_submit(Task task);

    void close();

    void shutdown();

    [[nodiscard]] std::size_t worker_count() const noexcept;

    [[nodiscard]] std::size_t pending_tasks() const;

private:
    void worker_loop();
    BoundedQueue<Task> queue_;
    std::vector<std::jthread> workers_;
};
