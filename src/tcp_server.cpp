#include "tcp_server.hpp"
#include "tcp_connection.hpp"

#include <array>
#include <cerrno>
#include <iostream>
#include <system_error>
#include <syncstream>
#include <utility>

#include <poll.h>
#include <netinet/in.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <unistd.h>

TcpServer::TcpServer(
    std::uint16_t port,
    std::size_t worker_count,
    std::size_t queue_capacity,
    std::chrono::seconds io_timeout
) : listener_{::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0)},
    io_timeout_{io_timeout},
    pool_{worker_count, queue_capacity} {

    if (!listener_) {
        throw std::system_error(errno, std::generic_category(), "socket");
    }

    if (io_timeout_ <= std::chrono::seconds::zero()) {
        throw std::invalid_argument("Socket timeout must be positive");
    }

    const int reuse{-1};

    if (::setsockopt(
            listener_.get(),
            SOL_SOCKET,
            SO_REUSEADDR,
            &reuse,
            sizeof(reuse)) == -1) {
        throw std::system_error(errno, std::generic_category(), "setsockopt");
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (::bind(
            listener_.get(),
            reinterpret_cast<const sockaddr*>(&address),
            sizeof(address)) == -1) {
        throw std::system_error(errno, std::generic_category(), "bind");
    }

    if (::listen(listener_.get(),SOMAXCONN) == -1) {
        throw std::system_error(errno, std::generic_category(), "listen");
    }
}

void TcpServer::run(int signal_fd) {
    std::array<pollfd, 2> descriptors{
        {
            {listener_.get(), POLLIN, 0},
            {signal_fd, POLLIN, 0}
        }};

    try {
        while (true) {
            const int ready = ::poll(
                descriptors.data(),
                descriptors.size(),
                -1
            );
            if (ready == -1) {
                if (errno == EINTR) continue;
                throw std::system_error(errno, std::generic_category(), "poll");
            }

            // Prioritize shutdown signals.
            if (descriptors[1].revents & POLLIN) {
                signalfd_siginfo info{};
                const auto received = ::read(
                    signal_fd,
                    &info,
                    sizeof(info)
                );

                if (received == -1) {
                    if (errno == EINTR) continue;
                    throw std::system_error(errno, std::generic_category(), "signalfd read");
                }

                if (received != static_cast<ssize_t>(sizeof(info))) {
                    throw std::runtime_error("Incomplete signal information");
                }

                std::osyncstream(std::cout) << "Shutdown signal received: " << info.ssi_signo << '\n';
                break;
            }

            constexpr short error_events {POLLERR | POLLHUP | POLLNVAL };

            if ((descriptors[0].revents & error_events) || (descriptors[1].revents & error_events)) {
                throw std::runtime_error("Unexpected poll descriptor error");
            }

            if (!(descriptors[0].revents & POLLIN)) continue;

            UniqueFd client{
                ::accept4(
                    listener_.get(),
                    nullptr,
                    nullptr,
                    SOCK_CLOEXEC
                )
            };

            if (!client) {
                if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK || errno == ECONNABORTED) {
                    continue;
                }
                throw std::system_error(errno, std::generic_category(), "accept4");
            }

            stats_.accepted.fetch_add(1, std::memory_order_relaxed);

            ThreadPool::Task task {
                [this, socket = std::move(client)]() mutable {
                    handle_connection(std::move(socket));
                }
            };

            if (!pool_.try_submit(std::move(task))) {
                stats_.rejected.fetch_add(1, std::memory_order_relaxed);
                std::osyncstream(std::cerr) << "Connection rejected: task queue is full or closed\n";
            }
        }
    } catch (...) {
            stop();
            throw;
    }

    stop();
}

void TcpServer::handle_connection(UniqueFd socket) {
    const int fd = socket.get();

    TcpConnection connection{std::move(socket), io_timeout_};

    {
        std::lock_guard lock{clients_mutex_};
        if (stopping_) {
            stats_.cancelled.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        active_clients_.insert(fd);
    }

    struct RegistrationGuard {
        std::mutex& mutex;
        std::unordered_set<int>& clients;
        int fd;

        ~RegistrationGuard() {
            std::lock_guard lock{mutex};
            clients.erase(fd);
        }
    };

    std::osyncstream(std::cout) << "Client connected | Worker: " << std::this_thread::get_id() << '\n';

    try {
        connection.run();
    } catch (const std::exception& error) {
        std::osyncstream(std::cerr) << "Client error: " << error.what() << '\n';
    }

    stats_.messages.fetch_add(connection.messages_echoed(), std::memory_order_relaxed);
    stats_.bytes.fetch_add(connection.bytes_echoed(), std::memory_order_relaxed);
    stats_.serviced.fetch_add(1, std::memory_order_relaxed);

    std::osyncstream(std::cout) << "Client disconnected | Worker: " << std::this_thread::get_id() << '\n';
}

void TcpServer::stop() {
    listener_.reset();
    {
        std::lock_guard lock{clients_mutex_};
        stopping_ = true;
        for (const int fd : active_clients_) {
            // Interrupt communication without taking ownership of the descriptor.
            (void)::shutdown(fd, SHUT_RDWR);
        }
    }

    std::osyncstream(std::cout) << "Waiting for worker threads...\n";

    pool_.shutdown();

    std::osyncstream(std::cout) << "All worker threads stopped\n";

    print_stats();
}

void TcpServer::print_stats() const {
    std::cout << "\n========== Server Statistics ==========\n"
              << "Accepted connections : " << stats_.accepted.load() << '\n'
              << "Rejected connections : " << stats_.rejected.load() << '\n'
              << "Serviced connections : " << stats_.serviced.load() << '\n'
              << "Cancelled connections: " << stats_.cancelled.load() << '\n'
              << "Messages echoed      : " << stats_.messages.load() << '\n'
              << "Bytes echoed         : " << stats_.bytes.load() << '\n'
              << "========================================\n";
}


// void TcpServer::handle_client(int client_fd) {
//     std::array<char, 4096> buffer{};
//
//     while (true) {
//         const auto received = ::recv(client_fd, buffer.data(), buffer.size(), 0);
//
//         if (received == 0) return;
//
//         if (received < 0) {
//             if (errno == EINTR) continue;
//             throw std::system_error(errno, std::generic_category(), "recv");
//         }
//
//         std::string_view remaining{buffer.data(), static_cast<std::size_t>(received) };
//
//         while (!remaining.empty()) {
//             const auto sent = ::send(
//                 client_fd,
//                 remaining.data(),
//                 remaining.size(),
//                 MSG_NOSIGNAL
//             );
//
//             if (sent < 0) {
//                 if (errno == EINTR) continue;
//                 throw std::system_error(errno, std::generic_category(), "send");
//             }
//
//             if (sent == 0) {
//                 throw std::runtime_error("No data sent");
//             }
//
//             remaining.remove_prefix(static_cast<std::size_t>(sent));
//         }
//     }
// }
