# Multithreaded TCP Server

![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)
![Platform](https://img.shields.io/badge/Platform-Linux-orange)
![Build](https://img.shields.io/badge/Build-CMake-green)
![Networking](https://img.shields.io/badge/Networking-POSIX_Sockets-lightgrey)

A multithreaded TCP echo server built from scratch using modern C++20 and Linux POSIX socket APIs. Designed with an emphasis on concurrency, resource management, protocol correctness, overload protection and controlled shutdown.

## Features

- Custom fixed-size thread pool using `std::jthread`.
- Generic bounded thread-safe task queue.
- RAII-based socket ownership with move semantics.
- Concurrent TCP client communication.
- Newline-delimited application-level message framing.
- Fragmented and combined message handling.
- Partial write and interrupted system call handling.
- Configurable receive and send timeouts.
- Bounded connection admission and overload rejection.
- Controlled shutdown using `signalfd()` and `poll()`.
- Thread-safe server statistics.
- Configurable worker count, queue capacity and I/O timeout.
- Automated unit and integration tests using CTest.
- Performance benchmarking and latency percentile measurement.

## System Architecture

```mermaid
flowchart TD
    A[TCP Clients] --> B[TcpServer]
    B --> C[Bounded Task Queue]
    C --> D[Custom Thread Pool]
    D --> E[Worker Thread 1]
    D --> F[Worker Thread 2]
    D --> G[Worker Thread N]
    E --> H[TcpConnection]
    F --> I[TcpConnection]
    G --> J[TcpConnection]
    K[Signal FD] --> B
    H --> L[Server Statistics]
    I --> L
    J --> L
```

The main server thread accepts incoming TCP connections and transfers socket ownership to a bounded task queue. Reusable worker threads retrieve tasks and independently manage client communication.

The queue limits pending work, while socket timeouts prevent inactive connections from indefinitely occupying workers.

## Core Components

| Component | Responsibility |
|---|---|
| UniqueFd | Exclusive RAII ownership of file descriptors |
| BoundedQueue | Thread-safe bounded FIFO task storage |
| ThreadPool | Worker lifecycle and task execution |
| TcpServer | Connection acceptance, admission control and shutdown |
| TcpConnection | Socket communication, message framing and timeouts |
| TCP Client | Interactive client for server communication |

## Technology Stack

- C++20
- Linux POSIX socket APIs
- CMake
- Ninja
- CTest
- Python 3 for integration testing and benchmarking

## Prerequisites

- Linux operating system
- C++20-compatible compiler
- CMake 4.4 or newer
- Ninja
- Python 3

## Build

```bash
git clone https://github.com/thevikramseervi/multithreaded-tcp-server
cd multithreaded-tcp-server

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

## Usage

Start the server:

```bash
./build/multithreaded_tcp_server
```

Start the client in another terminal:

```bash
./build/tcp_client
```

Example interaction:

```text
Connected to server at 127.0.0.1:8080
Client: Hello Server
Server: Hello Server
Client: Modern C++20
Server: Modern C++20
Client: /quit
Disconnected from server
```

## Configuration

The server supports optional command-line configuration.

```bash
./build/multithreaded_tcp_server [workers queue_capacity timeout_seconds]
```

Example:

```bash
./build/multithreaded_tcp_server 8 128 30
```

Default configuration:

| Parameter | Default |
|---|---|
| Address | 127.0.0.1 |
| Port | 8080 |
| Worker threads | 4 |
| Queue capacity | 64 |
| Socket I/O timeout | 30 seconds |
| Maximum message payload | 4095 bytes |

## Controlled Shutdown

The server handles SIGINT and SIGTERM through a Linux signal file descriptor.

During shutdown, the server stops accepting new connections, interrupts active socket operations, cancels pending connections, joins worker threads and releases socket resources.

Final connection and message statistics are printed before termination.

Press `Ctrl+C` in the server terminal to initiate shutdown.

## Testing

Run all registered test suites:

```bash
ctest --test-dir build --output-on-failure
```

Test coverage includes:

- FIFO ordering and queue capacity.
- Queue closure and move-only object support.
- Concurrent producer-consumer operations.
- Thread pool execution and task draining.
- Concurrent TCP connections.
- Fragmented and combined messages.
- Oversized and incomplete messages.
- Receive timeouts.
- Overload rejection and recovery.
- Controlled shutdown.
- Server statistics consistency.

## Performance Benchmarking

Performance benchmarking is conducted using a Python-based load-testing utility that simulates concurrent TCP clients communicating with the C++ server over the localhost interface.

### Running the Benchmark

Build the optimized Release configuration:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Start the server in one terminal. Specify the worker count being evaluated:

```bash
./build/multithreaded_tcp_server 2 64 30
```

Run the benchmark in another terminal:

```bash
python3 benchmarks/load_test.py --clients 32 --messages 1000 --size 64
```

Repeat the experiment for each worker configuration (1, 2, 4, 8 and 16), restarting the server with the corresponding worker count.

The benchmarking utility reports:

- Total messages processed.
- Overall throughput (messages per second).
- Average response latency.
- P50 latency.
- P95 latency.
- P99 latency.
- Maximum observed latency.

### Benchmark Environment

| Component | Specification |
|---|---|
| Processor | Intel Core i7-3770 @ 3.40 GHz |
| Physical cores | 4 |
| Logical processors | 8 |
| Maximum CPU frequency | 3.90 GHz |
| L3 cache | 8 MB |
| RAM | 8 GB |
| Operating system | Arch Linux (Rolling Release) |
| Architecture | x86_64 |
| Build configuration | Release |
| Build system | CMake + Ninja |
| Network | Localhost (Loopback Interface) |

### Benchmark Workload

- Concurrent client sessions: 32
- Messages per client: 1,000
- Total messages: 32,000
- Message size: 64 bytes, including newline delimiter
- Queue capacity: 64
- Socket I/O timeout: 30 seconds
- Network: Localhost

### Benchmark Results

The server was evaluated using five different worker-thread configurations to understand the relationship between concurrency and performance.

Each configuration was benchmarked 11 times using an identical workload. The median of the measured results is reported.

| Worker threads | Throughput (msg/s) | P95 latency (ms) | P99 latency (ms) |
|---:|---:|---:|---:|
| 1 | 22,310.61 | 0.078 | 0.097 |
| **2** | **55,178.03** | **0.057** | **0.090** |
| 4 | 51,952.34 | 0.132 | 0.179 |
| 8 | 45,791.40 | 0.355 | 0.493 |
| 16 | 45,301.30 | 0.775 | 1.080 |

### Benchmark Analysis

- The 2-worker configuration achieved the highest median throughput of **55,178.03 messages per second**.
- Compared with a single worker, two workers improved median throughput by approximately **147.3%**.
- The 2-worker configuration also recorded the lowest P95 and P99 latency.
- Increasing the worker count beyond two did not improve throughput under the tested workload.
- The results demonstrate the importance of workload-specific thread-pool sizing and the trade-offs between concurrency, throughput and latency.

These results identify two worker threads as the best-performing configuration among those tested on the benchmark hardware and workload.

Results represent local end-to-end measurements and include benchmark-client overhead. Performance depends on hardware, operating-system scheduling, compiler optimizations and system load.

## Project Structure

```text
multithreaded-tcp-server/
├── CMakeLists.txt
├── README.md
├── .gitignore
├── include/
│   ├── unique_fd.hpp
│   ├── bounded_queue.hpp
│   ├── thread_pool.hpp
│   ├── tcp_connection.hpp
│   └── tcp_server.hpp
├── src/
│   ├── main.cpp
│   ├── tcp_server.cpp
│   ├── tcp_connection.cpp
│   └── thread_pool.cpp
├── client/
│   └── tcp_client.cpp
├── tests/
│   ├── test_bounded_queue.cpp
│   ├── test_thread_pool.cpp
│   └── test_tcp_server.py
├── benchmarks/
│   └── load_test.py
└── docs/
    └── architecture.md
```

## Design Principles

- RAII and deterministic resource cleanup.
- Exclusive ownership and move semantics.
- Separation of responsibilities.
- Bounded resource consumption.
- Explicit thread lifecycle management.
- Thread-safe shared state.
- Minimal external dependencies.

## Known Limitations

- Linux-specific networking and signal handling.
- Blocking connection-per-worker architecture.
- IPv4 loopback binding.
- Newline-delimited protocol rather than a general-purpose binary protocol.
- Socket timeouts do not impose an absolute connection lifetime.
- Controlled shutdown may interrupt in-flight messages.
- Benchmark results are workload- and hardware-dependent.

## Future Improvements

- Event-driven I/O using epoll.
- Absolute message and connection deadlines.
- TLS support.
- Live operational metrics.
- Cross-platform networking support.

## Author

Developed as a modern C++ systems programming project exploring networking, concurrent programming, operating system concepts and software reliability.