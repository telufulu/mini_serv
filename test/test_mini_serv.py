"""Integration tests for mini_serv.

Compiles the solution with the exam flags, starts it on a free port and
talks to it through real TCP clients, checking the behavior the subject asks for.

Usage (from the repository root):
    python3 test/test_mini_serv.py                 # tests my_mini_serv.c
    python3 test/test_mini_serv.py path/to/file.c  # tests another solution
"""

import os
import socket
import subprocess
import sys
import tempfile
import time
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SOURCE = os.path.join(ROOT, "my_mini_serv.c")
BINARY = None

TIMEOUT = 0.3  # seconds to wait for data before deciding nothing else is coming


def compile_solution(source):
    """Compile the solution with the exam flags and return the binary path."""
    out = os.path.join(tempfile.mkdtemp(), "mini_serv")
    result = subprocess.run(
        ["cc", "-Wall", "-Wextra", "-Werror", source, "-o", out],
        capture_output=True, text=True,
    )
    if result.returncode != 0:
        sys.exit("Compilation failed:\n" + result.stderr)
    return out


def free_port():
    """Ask the OS for a port that is free right now."""
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


class Client:
    """A chat client connected to the server."""

    def __init__(self, port):
        self.sock = socket.create_connection(("127.0.0.1", port))
        self.sock.settimeout(TIMEOUT)
        time.sleep(0.1)  # let the server accept and announce us

    def send(self, data):
        self.sock.sendall(data)
        time.sleep(0.1)

    def read(self):
        """Return everything received until the server goes quiet."""
        data = b""
        try:
            while True:
                chunk = self.sock.recv(65536)
                if not chunk:
                    break
                data += chunk
        except socket.timeout:
            pass
        return data

    def close(self):
        self.sock.close()
        time.sleep(0.1)


class TestArguments(unittest.TestCase):

    def test_no_arguments(self):
        result = subprocess.run([BINARY], capture_output=True, text=True)
        self.assertEqual(result.stderr, "Wrong number of arguments\n")
        self.assertEqual(result.returncode, 1)

    def test_too_many_arguments(self):
        result = subprocess.run([BINARY, "8080", "extra"], capture_output=True, text=True)
        self.assertEqual(result.stderr, "Wrong number of arguments\n")
        self.assertEqual(result.returncode, 1)

    def test_bind_error_is_fatal(self):
        # Occupy a port first so that the server's bind fails.
        with socket.socket() as busy:
            busy.bind(("127.0.0.1", 0))
            busy.listen()
            port = busy.getsockname()[1]
            result = subprocess.run([BINARY, str(port)], capture_output=True,
                                    text=True, timeout=5)
        self.assertEqual(result.stderr, "Fatal error\n")
        self.assertEqual(result.returncode, 1)


class TestChat(unittest.TestCase):

    def setUp(self):
        self.port = free_port()
        self.server = subprocess.Popen([BINARY, str(self.port)])
        time.sleep(0.2)
        self.clients = []

    def tearDown(self):
        for client in self.clients:
            client.sock.close()
        self.server.kill()
        self.server.wait()

    def connect(self):
        client = Client(self.port)
        self.clients.append(client)
        return client

    def test_arrival_is_announced_to_others(self):
        a = self.connect()
        b = self.connect()
        self.assertEqual(a.read(), b"server: client 1 just arrived\n")
        self.assertEqual(b.read(), b"", "a client must not get its own arrival")

    def test_message_goes_to_others_with_prefix(self):
        a = self.connect()
        b = self.connect()
        c = self.connect()
        a.read()
        b.read()
        b.send(b"hello\n")
        self.assertEqual(a.read(), b"client 1: hello\n")
        self.assertEqual(c.read(), b"client 1: hello\n")
        self.assertEqual(b.read(), b"", "the sender must not get its own message")

    def test_prefix_before_every_line(self):
        a = self.connect()
        b = self.connect()
        a.read()
        b.send(b"one\ntwo\nthree\n")
        self.assertEqual(a.read(), b"client 1: one\nclient 1: two\nclient 1: three\n")

    def test_partial_line_waits_for_newline(self):
        a = self.connect()
        b = self.connect()
        a.read()
        b.send(b"par")
        self.assertEqual(a.read(), b"", "an incomplete line must not be sent yet")
        b.send(b"tial\n")
        self.assertEqual(a.read(), b"client 1: partial\n")

    def test_line_longer_than_recv_buffer(self):
        a = self.connect()
        b = self.connect()
        a.read()
        line = b"y" * 5000 + b"\n"
        b.send(line)
        self.assertEqual(a.read(), b"client 1: " + line)

    def test_departure_is_announced(self):
        a = self.connect()
        b = self.connect()
        a.read()
        b.close()
        self.assertEqual(a.read(), b"server: client 1 just left\n")

    def test_ids_are_never_reused(self):
        a = self.connect()
        b = self.connect()
        a.read()
        b.close()
        a.read()
        self.connect()
        self.assertEqual(a.read(), b"server: client 2 just arrived\n")

    def test_lazy_client_does_not_block_server(self):
        a = self.connect()
        lazy = self.connect()
        b = self.connect()
        for _ in range(2000):  # fill the lazy client's socket buffer
            b.sock.sendall(b"x" * 500 + b"\n")
        time.sleep(0.5)
        a.read()
        self.assertIsNone(self.server.poll(), "the server must keep running")
        b.send(b"still alive\n")
        self.assertTrue(a.read().endswith(b"client 2: still alive\n"),
                        "the other clients must keep being served")
        lazy.sock.settimeout(1)
        self.assertNotEqual(lazy.sock.recv(1), b"",
                            "the lazy client must not be disconnected")


USE_COLOR = sys.stderr.isatty()
GREEN, RED, YELLOW, BOLD, RESET = "\033[32m", "\033[31m", "\033[33m", "\033[1m", "\033[0m"


def paint(text, color):
    return color + text + RESET if USE_COLOR else text


class ColorResult(unittest.TextTestResult):
    """Print one colored line per test, showing only the test name."""

    def getDescription(self, test):
        return test._testMethodName

    def startTest(self, test):
        unittest.TestResult.startTest(self, test)

    def addSuccess(self, test):
        unittest.TestResult.addSuccess(self, test)
        self.stream.writeln(paint("  OK    ", GREEN) + self.getDescription(test))

    def addFailure(self, test, err):
        unittest.TestResult.addFailure(self, test, err)
        self.stream.writeln(paint("  FAIL  ", RED) + self.getDescription(test))

    def addError(self, test, err):
        unittest.TestResult.addError(self, test, err)
        self.stream.writeln(paint("  ERROR ", YELLOW) + self.getDescription(test))

    def printErrors(self):
        self.stream.writeln()
        self.printErrorList(paint("FAIL", RED), self.failures)
        self.printErrorList(paint("ERROR", YELLOW), self.errors)


if __name__ == "__main__":
    if len(sys.argv) > 1:
        SOURCE = os.path.abspath(sys.argv.pop(1))
    BINARY = compile_solution(SOURCE)
    print(paint("Testing " + os.path.relpath(SOURCE), BOLD), file=sys.stderr)
    runner = unittest.TextTestRunner(resultclass=ColorResult, verbosity=0)
    result = unittest.main(testRunner=runner, exit=False).result
    if result.wasSuccessful():
        print(paint("All tests passed", GREEN), file=sys.stderr)
    else:
        print(paint("Some tests failed", RED), file=sys.stderr)
    sys.exit(0 if result.wasSuccessful() else 1)
