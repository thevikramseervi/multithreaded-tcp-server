#include <exception>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <utility>

#include "bounded_queue.hpp"

namespace {
    void require(bool condition, std::string_view message) {
        if (!condition) {
            throw std::runtime_error(std::string{message});
        }
    }

    void test_fifo_and_capacity() {
        BoundedQueue<int> queue{2};
        require(queue.size() == 0, "Queue is not empty");
        require(queue.capacity() == 2, "Incorrect capacity");
        require(queue.try_push(10), "First push failed");
        require(queue.try_push(20), "Second push failed");
        require(!queue.try_push(30), "Queue exceeded capacity");
        require(queue.size() == 2, "Incorrect Queue size");
        require(queue.pop() == 10, "FIFO ordering failed");
        require(queue.pop() == 20, "FIFO ordering failed");
        require(queue.size() == 0, "Queue is not empty");
        std::cout << "[PASS] FIFO and capacity\n";
    }

    void test_closure() {
        BoundedQueue<int> queue{2};
        require(queue.try_push(42), "Push failed");
        queue.close();

        require(queue.closed(), "Queue was not closed");
        require(!queue.try_push(100), "Closed queue accepted data");
        require(queue.pop() == 42, "Pending task was lost");
        require(!queue.pop().has_value(), "Expected empty result");
        std::cout << "[PASS] Queue closure\n";
    }

    void test_concurrent_access() {
        BoundedQueue<int> queue{4};
        std::optional<int> result;
        std::jthread consumer{[&] {
            result=queue.pop();
        }};
        const bool accepted = queue.try_push(99);
        queue.close();
        consumer.join();

        require(accepted, "Producer failed");
        require(result == 99, "Consumer received incorrect data");
        std::cout << "[PASS] Concurrent producer-consumer\n";
    }

    void test_move_only_object() {
        BoundedQueue<std::unique_ptr<int>> queue{2};
        auto value = std::make_unique<int>(50);
        require(queue.try_push(std::move(value)), "Move-only push failed");
        require(!value, "Ownership was not transferred");

        auto result = queue.pop();
        require(result.has_value(), "Missing result");
        require(*result && **result == 50, "Incorrect value");
        std::cout << "[PASS] Move-only object support\n";
    }

    void test_invalid_capacity() {
        try {
            BoundedQueue<int>queue{0};
        } catch (const std::invalid_argument&) {
            std::cout << "[PASS] Invalid capacity\n";
            return;
        }
        throw std::runtime_error("Zero capacity was accepted");
    }

} // namespace

int main() {
    try {
        test_fifo_and_capacity();
        test_closure();
        test_concurrent_access();
        test_move_only_object();
        test_invalid_capacity();
        std::cout << "\nAll tests passed successfully.\n";
    } catch (const std::exception& error) {
        std::cerr << "[FAIL] " << error.what() << '\n';
        return 1;
    }
    return 0;
}
