#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "unique_fd.hpp"

class TcpConnection {
public:
    explicit TcpConnection(
        UniqueFd socket,
        std::chrono::seconds io_timeout
    ) noexcept;

    void run();

    [[nodiscard]] std::uint64_t messages_echoed() const noexcept;
    [[nodiscard]] std::uint64_t bytes_echoed() const noexcept;

private:
    static constexpr std::size_t buffer_size{4096};
    static constexpr std::size_t max_message_size{4095};

    UniqueFd socket_;
    const std::chrono::seconds io_timeout_;

    std::uint64_t messages_echoed_{0};
    std::uint64_t bytes_echoed_{0};

    void configure_timeouts();
    void send_all(std::string_view data);
};