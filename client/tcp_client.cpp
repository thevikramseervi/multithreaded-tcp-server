#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

#include <netinet/in.h>
#include <sys/socket.h>

#include "unique_fd.hpp"

namespace {
    void send_all(int fd, std::string_view data) {
        while (!data.empty()) {
            const auto sent = ::send(
                fd, data.data(), data.size(), MSG_NOSIGNAL
            );

            if (sent < 0) {
                if (errno == EINTR) continue;
                throw std::system_error(errno, std::generic_category(), "send");
            }

            if (sent == 0) {
                throw std::runtime_error("No data sent");
            }

            data.remove_prefix(static_cast<std::size_t>(sent));
        }
    }

    [[nodiscard]] std::string receive_exact(int fd, std::size_t size) {
        std::string response(size, '\0');
        std::size_t total_received{0};

        while (total_received < size) {
            const auto received = ::recv(
                fd, response.data() + total_received, size - total_received, 0
            );

            if (received == 0) {
                throw std::runtime_error("Server disconnected before completing response");
            }

            if (received < 0) {
                if (errno == EINTR) continue;
                throw std::system_error(errno, std::generic_category(), "recv");
            }

            total_received += static_cast<std::size_t>(received);
        }
        return response;
    }
}


int main() {
    constexpr std::uint16_t port{8080};
    constexpr std::size_t max_message_size{4096};

    try {
        UniqueFd connection{::socket(AF_INET, SOCK_STREAM, 0)};

        if (!connection) {
            throw std::system_error(errno, std::generic_category(), "socket");
        }

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(port);
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

        if (::connect(
            connection.get(), reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == -1
            ) {
            throw std::system_error(errno, std::generic_category(), "connect");
        }
        std::cout << "Connected to server at 127.0.0.1:" << port << '\n';
        std::cout << "Type /quit to disconnect.\n";

        std::string message;
        while (true) {
            std::cout << "Client: ";
            if (!std::getline(std::cin, message)) break;
            if (message == "/quit") break;
            if (message.size() >= max_message_size) {
                std::cerr << "Message is too large\n";
                continue;
            }
            message.push_back('\n');
            send_all(connection.get(),message);

            const auto response = receive_exact(
                connection.get(), message.size()
            );
            std::cout << "Server: " << response;
        }
        std::cout << "Disconnected from server\n";
    } catch (const std::exception& error) {
        std::cerr << "Client error: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
