#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <unordered_set>

#include "unique_fd.hpp"
#include "thread_pool.hpp"

class TcpServer {
public:
    explicit TcpServer(
        std::uint16_t port,
        std::size_t worker_count = 4,
        std::size_t queue_capacity = 64,
        std::chrono::seconds io_timeout  = std::chrono::seconds{30}
    );

    void run(int signal_fd);

private:
    UniqueFd listener_;
    const std::chrono::seconds io_timeout_;

    std::mutex clients_mutex_;
    std::unordered_set<int> active_clients_;
    bool stopping_{false};

    struct ServerStats {
        std::atomic<std::uint64_t> accepted{0};
        std::atomic<std::uint64_t> rejected{0};
        std::atomic<std::uint64_t> serviced{0};
        std::atomic<std::uint64_t> cancelled{0};
        std::atomic<std::uint64_t> messages{0};
        std::atomic<std::uint64_t> bytes{0};
    };

    ServerStats stats_;

    ThreadPool pool_;

    void handle_connection(UniqueFd socket);

    void stop();

    void print_stats() const;
};
