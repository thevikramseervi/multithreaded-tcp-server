
import signal
import socket
import subprocess
import sys
import tempfile
import time

from pathlib import Path

SERVER = sys.argv[1]
ADDRESS = ("127.0.0.1", 8080)


def connect():
    return socket.create_connection(ADDRESS, timeout=3)


def receive_exact(client, size):
    data = bytearray()

    while len(data) < size:
        chunk = client.recv(size - len(data))

        if not chunk:
            raise RuntimeError("Unexpected disconnect")

        data.extend(chunk)

    return bytes(data)


def check_echo(client, message):
    client.sendall(message)
    assert receive_exact(client, len(message)) == message


def expect_disconnect(client):
    try:
        assert client.recv(1024) == b""
    except ConnectionResetError:
        pass


def test_framing():
    with connect() as client:
        client.sendall(b"Hel")
        client.settimeout(0.2)

        try:
            client.recv(1024)
        except TimeoutError:
            pass
        else:
            raise AssertionError("Unexpected early response")

        client.settimeout(3)
        client.sendall(b"lo\nWorld\n")

        assert receive_exact(client, 12) == b"Hello\nWorld\n"

        check_echo(client, b"\n")
        check_echo(client, b"A" * 4095 + b"\n")

    print("[PASS] Framing and message boundaries")


def test_oversized_message():
    with connect() as client:
        client.sendall(b"A" * 4096 + b"\n")
        expect_disconnect(client)

    print("[PASS] Oversized message rejection")


def test_incomplete_message():
    with connect() as client:
        client.sendall(b"Incomplete")
        client.shutdown(socket.SHUT_WR)
        expect_disconnect(client)

    print("[PASS] Incomplete message at disconnect")


def test_concurrency():
    with connect() as first, connect() as second:
        check_echo(first, b"First\n")
        check_echo(second, b"Second\n")
        check_echo(first, b"Still connected\n")

    print("[PASS] Concurrent clients")


def test_overload():
    clients = []

    try:
        for _ in range(2):
            client = connect()
            clients.append(client)
            check_echo(client, b"Active\n")

        queued = []

        for _ in range(2):
            client = connect()
            clients.append(client)
            queued.append(client)
            client.sendall(b"Queued\n")

        with connect() as extra:
            expect_disconnect(extra)

        clients[0].close()
        clients[1].close()

        for client in queued:
            assert receive_exact(client, 7) == b"Queued\n"

    finally:
        for client in clients:
            client.close()

    print("[PASS] Overload rejection and recovery")


def test_timeout():
    with connect() as client:
        client.settimeout(8)

        start = time.monotonic()
        expect_disconnect(client)
        elapsed = time.monotonic() - start

        assert 4 <= elapsed <= 8, elapsed

    print("[PASS] Receive timeout")


def main():
    with tempfile.TemporaryDirectory() as directory:
        log = Path(directory) / "server.log"

        with log.open("w") as output:
            process = subprocess.Popen(
                [SERVER, "2", "2", "5"],
                stdout=output,
                stderr=subprocess.STDOUT
            )

        try:
            deadline = time.monotonic() + 5

            while "listening" not in log.read_text():
                if process.poll() is not None:
                    raise RuntimeError(log.read_text())

                if time.monotonic() >= deadline:
                    raise RuntimeError("Server startup timeout")

                time.sleep(0.05)

            test_framing()
            test_oversized_message()
            test_incomplete_message()
            test_concurrency()
            test_overload()
            test_timeout()

            with connect() as first, connect() as second:
                check_echo(first, b"Active\n")
                check_echo(second, b"Active\n")

                with connect() as queued:
                    queued.sendall(b"Pending\n")

                    process.send_signal(signal.SIGTERM)
                    process.wait(timeout=3)

                    assert process.returncode == 0

                    expect_disconnect(first)
                    expect_disconnect(second)
                    expect_disconnect(queued)

            print("[PASS] Shutdown with connected clients")

            output = log.read_text()

            assert "Server stopped cleanly" in output

            stats = {}

            for line in output.splitlines():
                if ":" in line:
                    key, value = line.split(":", 1)

                    if value.strip().isdigit():
                        stats[key.strip()] = int(value.strip())

            assert stats["Accepted connections"] == (
                    stats["Serviced connections"]
                    + stats["Rejected connections"]
                    + stats["Cancelled connections"]
            )

            assert stats["Rejected connections"] >= 1
            assert stats["Messages echoed"] > 0

            print("[PASS] Server statistics")
            print("\nAll integration tests passed.")

        except Exception:
            print(log.read_text())
            raise

        finally:
            if process.poll() is None:
                process.kill()
                process.wait()


if __name__ == "__main__":
    main()
