#include "tcp_connection.hpp"

#include <array>
#include <cerrno>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

#include <sys/socket.h>

#include "../../../../../usr/include/asm-generic/errno.h"
#include "../../../../../usr/include/c++/16/atomic"
#include "../../../../../usr/include/c++/16/stdexcept"
#include "../../../../../usr/include/c++/16/stdexcept"
#include "../../../../../usr/include/c++/16/system_error"

TcpConnection::TcpConnection(
    UniqueFd socket,
    std::chrono::seconds io_timeout
) noexcept
    : socket_{std::move(socket)},
      io_timeout_{io_timeout} {
}

void TcpConnection::run() {

    configure_timeouts();

    std::array<char, buffer_size> buffer{};

    std::string pending;

    pending.reserve(max_message_size + 1);

    while (true) {
        const auto received = ::recv(
            socket_.get(),
            buffer.data(),
            buffer.size(),
            0
        );

        if (received == 0) {
            if (!pending.empty()) {
                throw std::runtime_error("Incomplete message at disconnect");
            }
            return;
        }

        if (received < 0) {
            if (errno == EINTR) continue;

            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                throw std::runtime_error("Receive timeout");
            }

            throw std::system_error(errno, std::generic_category(), "recv");
        }

        std::string_view chunk{buffer.data(), static_cast<std::size_t>(received)};

        while (!chunk.empty()) {
            const auto delimiter = chunk.find('\n');
            const auto fragment = chunk.substr(0, delimiter);
            if (fragment.size() > max_message_size - pending.size()) {
                throw std::runtime_error("Maximum message size exceeded");
            }
            pending.append(fragment);
            if (delimiter == std::string_view::npos) break;
            pending.push_back('\n');
            send_all(pending);

            ++messages_echoed_;
            bytes_echoed_ += pending.size();

            pending.clear();
            chunk.remove_prefix(delimiter + 1);
        }
    }
}

void TcpConnection::send_all(std::string_view data) {
    while (!data.empty()) {
        const auto sent = ::send(
            socket_.get(),
            data.data(),
            data.size(),
            MSG_NOSIGNAL
        );
        if (sent < 0) {
            if (errno == EINTR) continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                throw std::runtime_error("Send timeout");
            }
            throw std::system_error(errno, std::generic_category(), "send");
        }
        if (sent == 0) {
            throw std::runtime_error("No data sent");
        }
        data.remove_prefix(static_cast<std::size_t>(sent));
    }
}


void TcpConnection::configure_timeouts() {
    if (io_timeout_ <= std::chrono::seconds::zero()) {
        throw std::invalid_argument("Socket timeout must be positive");
    }
    const timeval timeout{
        .tv_sec = static_cast<decltype(timeval{}.tv_sec)>(io_timeout_.count()),
        .tv_usec = 0
    };

    if (::setsockopt(
        socket_.get(),
        SOL_SOCKET,
        SO_RCVTIMEO,
        &timeout,
        sizeof(timeout)
    ) == -1) {
        throw std::system_error(errno, std::generic_category(), "SO_RCVTIMEO");
    }

    if (::setsockopt(
        socket_.get(),
        SOL_SOCKET,
        SO_SNDTIMEO,
        &timeout,
        sizeof(timeout)
    ) == -1) {
        throw std::system_error(errno, std::generic_category(), "SO_SNDTIMEO");
    }
}

std::uint64_t TcpConnection::messages_echoed() const noexcept {
    return messages_echoed_;
}

std::uint64_t TcpConnection::bytes_echoed() const noexcept {
    return bytes_echoed_;
}