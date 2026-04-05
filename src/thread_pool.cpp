#include "thread_pool.hpp"

#include <stdexcept>
#include <utility>

ThreadPool::ThreadPool(std::size_t worker_count, std::size_t queue_capacity) : queue_(queue_capacity){
    if (worker_count == 0) {
        throw std::invalid_argument("Thread pool must have atleast one worker");
    }

    workers_.reserve(worker_count);

    try {
        for (std::size_t i = 0; i < worker_count; ++i) {
            workers_.emplace_back([this] {
                worker_loop();
            });
        }
    } catch (...) {
        queue_.close();
        throw;
    }

}

ThreadPool::~ThreadPool() {
    close();
}

bool ThreadPool::try_submit(Task task) {
    if (!task.valid()) {
        throw std::invalid_argument("Invalid task");
    }
    return queue_.try_push(std::move(task));
}

void ThreadPool::close() {
    queue_.close();
}

void ThreadPool::shutdown() {
    close();
    for (auto& worker : workers_) {
        if (worker.joinable()) {
            worker.join();
        }
    }
}

std::size_t ThreadPool::worker_count() const noexcept {
    return workers_.size();
}

std::size_t ThreadPool::pending_tasks() const {
    return queue_.size();
}

void ThreadPool::worker_loop() {
    while (auto task = queue_.pop()) {
        (*task)();
    }
}

