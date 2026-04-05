#include <charconv>
#include <chrono>
#include <cstddef>
#include <stdexcept>
#include <string_view>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <exception>
#include <iostream>
#include <system_error>

#include <pthread.h>
#include <signal.h>
#include <sys/signalfd.h>

#include "tcp_server.hpp"
#include "unique_fd.hpp"

namespace {
    [[nodiscard]] UniqueFd create_signal_fd() {
        sigset_t mask{};
        if (::sigemptyset(&mask) == -1 ||
            ::sigaddset(&mask, SIGINT) == -1 ||
            ::sigaddset(&mask, SIGTERM) == -1) {
            throw std::system_error(errno, std::generic_category(), "Signal mask initialization");
        }

        const int result = ::pthread_sigmask(SIG_BLOCK, &mask, nullptr);

        if (result != 0) {
            throw std::system_error(result, std::generic_category(), "pthread_sigmask");
        }

        UniqueFd signal_fd{::signalfd(-1, &mask, SFD_CLOEXEC)};

        if (!signal_fd) {
            throw std::system_error(errno, std::generic_category(), "signalfd");
        }
        return signal_fd;
    }


    [[nodiscard]] std::size_t parse_positive(
        std::string_view value,
        std::size_t maximum
    ) {
        std::size_t result{};

        const auto [ptr, error] = std::from_chars(
            value.data(),
            value.data() + value.size(),
            result
        );

        if (error != std::errc{} ||
            ptr != value.data() + value.size() ||
            result == 0 ||
            result > maximum) {
            throw std::invalid_argument(
                "Invalid configuration argument"
            );
            }

        return result;
    }


}

int main(int argc, char* argv[]) {
    constexpr std::uint16_t port{8080};

    try {

        std::size_t workers{4};
        std::size_t capacity{64};
        std::chrono::seconds timeout{30};

        if (argc == 4) {
            workers = parse_positive(argv[1], 256);
            capacity = parse_positive(argv[2], 65536);

            timeout = std::chrono::seconds{
                static_cast<std::chrono::seconds::rep>(
                    parse_positive(argv[3], 3600)
                )
            };
        } else if (argc != 1) {
            throw std::invalid_argument(
                "Usage: multithreaded_tcp_server "
                "[workers queue_capacity timeout_seconds]"
            );
        }

        auto signal_fd = create_signal_fd();

        TcpServer server{
            port,
            workers,
            capacity,
            timeout
        };

        std::cout << "TCP server listening on port " << port << std::endl;

        server.run(signal_fd.get());

        std::cout << "Server stopped cleanly\n";
    } catch (const std::exception& error) {
        std::cerr << "Server error: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
