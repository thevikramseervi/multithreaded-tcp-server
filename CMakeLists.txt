cmake_minimum_required(VERSION 4.4)

project(multithreaded_tcp_server LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Server executable
add_executable(multithreaded_tcp_server
        src/main.cpp
        src/tcp_server.cpp
        src/thread_pool.cpp
        src/tcp_connection.cpp
)

target_include_directories(multithreaded_tcp_server
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Client executable
add_executable(tcp_client
    client/tcp_client.cpp
)

target_include_directories(tcp_client
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)


# Threading support
find_package(Threads REQUIRED)

target_link_libraries(multithreaded_tcp_server
    PRIVATE
        Threads::Threads
)

# Enable automated testing
enable_testing()

# Bounded queue test
add_executable(test_bounded_queue
    tests/test_bounded_queue.cpp
)

target_include_directories(test_bounded_queue
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(test_bounded_queue
    PRIVATE
        Threads::Threads
)

add_test(
        NAME bounded_queue_tests
        COMMAND test_bounded_queue
)


# Thread pool tests
add_executable(test_thread_pool
    tests/test_thread_pool.cpp
        src/thread_pool.cpp
)

target_include_directories(test_thread_pool
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(test_thread_pool
    PRIVATE
        Threads::Threads
)

add_test(
        NAME thread_pool_tests
        COMMAND test_thread_pool
)

# Prevent indefinitely hanging concurrency tests
set_tests_properties(
        bounded_queue_tests
        thread_pool_tests
        PROPERTIES TIMEOUT 10
)



# TCP server integration tests
find_package(Python3 REQUIRED COMPONENTS Interpreter)

add_test(
        NAME tcp_server_tests
        COMMAND
        ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_tcp_server.py
        $<TARGET_FILE:multithreaded_tcp_server>
)

set_tests_properties(
        tcp_server_tests
        PROPERTIES
        TIMEOUT 30
        RUN_SERIAL TRUE
)
