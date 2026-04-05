# System Architecture

## 1. Overview

The server implements a bounded, multithreaded TCP architecture using a dedicated accepting thread and a fixed-size pool of reusable worker threads.

The main thread is responsible for connection acceptance, task submission and shutdown coordination. Workers independently handle client communication.

## 2. Connection Lifecycle

```mermaid
flowchart TD
    A[Accept TCP Connection] --> B[UniqueFd Ownership]
    B --> C{Queue Has Capacity?}
    C -->|Yes| D[Queue Connection Task]
    C -->|No| E[Reject and Release Socket]
    D --> F[Worker Retrieves Task]
    F --> G{Server Stopping?}
    G -->|Yes| H[Cancel Connection]
    G -->|No| I[Register Active Socket]
    I --> J[Process TCP Messages]
    J --> K[Aggregate Statistics]
    K --> L[Unregister Socket]
    L --> M[RAII Socket Cleanup]
```

## 3. Resource Ownership

UniqueFd provides exclusive ownership of socket descriptors.

Ownership is transferred from the accepting thread into a move-only task and subsequently into a TcpConnection instance.

Copy operations are disabled to prevent duplicate ownership and accidental descriptor closure.

## 4. Concurrency Model

The server uses a fixed-size thread pool implemented with std::jthread.

A bounded queue coordinates the accepting thread and worker threads using a mutex and condition variable.

Workers block when no tasks are available, avoiding busy waiting.

Tasks are represented using std::packaged_task because C++20 std::function cannot directly store move-only callables.

## 5. Message Framing

TCP transports a continuous byte stream without preserving application message boundaries.

The application uses newline-delimited framing. Incomplete messages are buffered across receive operations, while multiple complete messages received together are processed independently.

Message payloads are restricted to 4095 bytes.

## 6. Overload Protection

The server bounds the number of pending connections using a configurable task queue.

When the queue reaches capacity, newly accepted connections are rejected and their socket resources are released automatically.

With N workers and queue capacity Q, the application can retain up to N active and Q queued client connections, excluding transient acceptance and the operating system's listen backlog.

## 7. Socket Timeouts

SO_RCVTIMEO and SO_SNDTIMEO limit individual blocking socket operations.

These timeouts reduce resource occupation by inactive or unresponsive clients but do not enforce an absolute connection lifetime.

## 8. Shutdown Strategy

SIGINT and SIGTERM are blocked before worker threads are created and are subsequently received through signalfd.

The accepting thread uses poll to monitor both the listening socket and the signal descriptor.

Shutdown proceeds as follows:

1. Stop accepting new connections.
2. Mark the server as stopping.
3. Interrupt registered active sockets using shutdown.
4. Release the connection registry mutex.
5. Close the task queue.
6. Cancel pending connection communication.
7. Join all worker threads.
8. Print final server statistics.

The registry mutex is deliberately released before joining workers to prevent deadlocks.

Active socket descriptors are removed from the registry before their owning connection objects close them, preventing descriptor reuse races.

## 9. Statistics

Connection-local counters track complete echoed messages and bytes.

Global counters use atomic operations with relaxed memory ordering because they do not participate in synchronization of other shared state.

Final statistics are collected after worker threads have joined.

## 10. Architectural Trade-offs

| Decision | Advantage | Limitation |
|---|---|---|
| Fixed-size thread pool | Predictable worker count | Limited simultaneous active clients |
| Blocking client sockets | Simpler communication logic | A connection occupies one worker |
| Bounded task queue | Controlled pending resources | Excess connections are rejected |
| Newline framing | Simple application protocol | Not a general-purpose binary protocol |
| Linux signalfd | Safe synchronous signal handling | Linux-specific implementation |
| Controlled cancellation | Prompt shutdown | Pending responses may be interrupted |

The architecture prioritizes correctness, maintainability and predictable resource management within the scope of a modern C++ educational systems programming project.