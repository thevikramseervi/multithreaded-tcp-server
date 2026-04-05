
import argparse
import math
import socket
import statistics
import time

from concurrent.futures import ThreadPoolExecutor


def receive_exact(client, size):
    data = bytearray()

    while len(data) < size:
        chunk = client.recv(size - len(data))

        if not chunk:
            raise RuntimeError("Server disconnected")

        data.extend(chunk)

    return bytes(data)


def run_client(messages, payload):
    latencies = []

    with socket.create_connection(
            ("127.0.0.1", 8080),
            timeout=30
    ) as client:

        for _ in range(messages):
            start = time.perf_counter()

            client.sendall(payload)

            response = receive_exact(
                client, len(payload)
            )

            if response != payload:
                raise RuntimeError("Incorrect response")

            elapsed = time.perf_counter() - start
            latencies.append(elapsed * 1000)

    return latencies


def percentile(values, percent):
    index = math.ceil(
        len(values) * percent / 100
    ) - 1

    return values[index]


def main():
    parser = argparse.ArgumentParser()

    parser.add_argument("--clients", type=int, default=4)
    parser.add_argument("--messages", type=int, default=1000)
    parser.add_argument("--size", type=int, default=64)

    args = parser.parse_args()

    if not 1 <= args.clients <= 256:
        parser.error("Clients must be between 1 and 256")

    if args.messages <= 0:
        parser.error("Messages must be positive")

    if not 1 <= args.size <= 4096:
        parser.error("Size must be between 1 and 4096")

    payload = b"X" * (args.size - 1) + b"\n"

    start = time.perf_counter()

    with ThreadPoolExecutor(
            max_workers=args.clients
    ) as executor:

        futures = [
            executor.submit(
                run_client,
                args.messages,
                payload
            )
            for _ in range(args.clients)
        ]

        latencies = [
            latency
            for future in futures
            for latency in future.result()
        ]

    elapsed = time.perf_counter() - start

    latencies.sort()

    total = len(latencies)

    print("\n========== Benchmark Results ==========")
    print(f"Clients             : {args.clients}")
    print(f"Message size        : {args.size} bytes")
    print(f"Total messages      : {total}")
    print(f"Elapsed time        : {elapsed:.3f} s")
    print(f"Throughput          : {total / elapsed:.2f} msg/s")
    print(f"Average latency     : {statistics.mean(latencies):.3f} ms")
    print(f"P50 latency         : {percentile(latencies, 50):.3f} ms")
    print(f"P95 latency         : {percentile(latencies, 95):.3f} ms")
    print(f"P99 latency         : {percentile(latencies, 99):.3f} ms")
    print(f"Maximum latency     : {max(latencies):.3f} ms")
    print("=======================================")


if __name__ == "__main__":
    main()
