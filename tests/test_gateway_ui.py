"""The gateway's curses interface (src/tools/gateway_ui.py): the views as text, and the real thing in a pseudo-terminal."""
import os
import pathlib
import pty
import re
import select
import signal
import struct
import subprocess
import sys
import tempfile
import time
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
TOOLS = ROOT / "src/tools"
NET = ROOT / "src/platform/net"
sys.path.insert(0, str(TOOLS))

import gateway  # noqa: E402

try:
    import gateway_ui  # noqa: E402
except ImportError as error:  # a Python without curses has the plain gateway only
    print(f"test_gateway_ui: skipped ({error})")
    sys.exit(0)

A, START, R = 0x1, 0x10, 0x80
BUILD = b"v0.1.0-test\x1b]0;pwned\x07"


def hello(nonce):
    body = gateway.HELLO_BODY.pack(nonce, BUILD, b"GFZE01", 0, 0)
    return gateway.packet(gateway.HELLO, 0, body)


def input_packet(session, first, pad, sum_first, value):
    body = struct.pack("<IIB", 0, first, 1) + gateway.PAD.pack(*pad) + struct.pack("<IBI", sum_first, 1, value)
    return gateway.packet(gateway.INPUT, session, body)


def text(lines):
    return "\n".join("".join(part for part, _ in line) for line in lines)


class ViewsTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.log = []
        self.gw = gateway.Gateway(b"card" * 100, {"delay": 3, "hz": 60, "wide": 1, "audio": 1, "one_view": 1},
                                  self.tmp.name, self.log.append)
        self.info = {"port": 41990, "addresses": ["192.0.2.7"], "card": "Card.raw"}

    def tearDown(self):
        self.gw.close()
        self.tmp.cleanup()

    def view(self, name, now=10.0):
        return text(gateway_ui.render(name, self.gw, self.info, self.log, now, 58.0, 0))

    def start(self):
        for n, address in enumerate((("192.0.2.1", 1000), ("192.0.2.2", 2000))):
            self.gw.receive(hello(n + 1), address, 1.0)
        for address in (("192.0.2.1", 1000), ("192.0.2.2", 2000)):
            self.gw.receive(gateway.packet(gateway.DONE, self.gw.session), address, 2.0)

    def test_waiting_shows_what_to_type_and_two_free_places(self):
        out = self.view("Status")
        self.assertIn("192.0.2.7", out)
        self.assertIn("41990", out)
        self.assertIn("delay 3", out)
        self.assertEqual(out.count("waiting for a console"), 2)

    def test_a_running_session_shows_players_pads_and_sync(self):
        self.start()
        s = self.gw.session
        self.gw.receive(input_packet(s, 4, (A | R, 32767, 0, 0, 0, 0, 255), 1, 0x1234), ("192.0.2.1", 1000), 3.0)
        self.gw.receive(input_packet(s, 4, (START, 0, -32767, 0, 0, 128, 0), 1, 0x1234), ("192.0.2.2", 2000), 3.0)
        status = self.view("Status")
        self.assertIn("192.0.2.1:1000", status)
        self.assertIn("v0.1.0-test", status)
        self.assertNotIn("\x1b", status)  # a build line comes from the network
        self.assertNotIn("\x1b", "".join(self.log))
        self.assertIn("58", status)
        pads = gateway_ui.render("Pads", self.gw, self.info, self.log, 10.0, 58.0, 0)
        lit = [part.strip() for line in pads for part, style in line if style == "hot"]
        self.assertEqual(lit, ["A", "R", "START"])
        sync = self.view("Sync")
        self.assertIn("compared 1", sync)
        self.assertIn("differing 0", sync)

    def test_a_difference_is_listed(self):
        self.start()
        s = self.gw.session
        self.gw.receive(input_packet(s, 4, (0,) * 7, 1, 0x11), ("192.0.2.1", 1000), 3.0)
        self.gw.receive(input_packet(s, 4, (0,) * 7, 1, 0x22), ("192.0.2.2", 2000), 3.0)
        sync = self.view("Sync")
        self.assertIn("differing 1", sync)
        self.assertIn("0x00000011", sync)
        self.assertIn("0x00000022", sync)

    def test_a_console_left_behind_is_shown_alone(self):
        self.start()
        self.gw.receive(gateway.packet(gateway.BYE, self.gw.session), ("192.0.2.1", 1000), 3.0)
        status = self.view("Status")
        self.assertIn("left", status)
        self.assertIn("alone", status)
        self.assertNotIn("playing", status)

    def test_the_last_session_stays_on_screen_after_it_closes(self):
        self.start()
        self.gw.close()
        self.assertIn("last session", self.view("Status"))
        self.assertIn("compared", self.view("Sync"))

    def test_the_log_view_shows_the_end_and_scrolls(self):
        self.log.extend(f"line {i}" for i in range(100))
        end = text(gateway_ui.render("Log", self.gw, self.info, self.log, 0.0, 0.0, 0, height=10))
        self.assertIn("line 99", end)
        self.assertNotIn("line 50", end)
        back = text(gateway_ui.render("Log", self.gw, self.info, self.log, 0.0, 0.0, 49, height=10))
        self.assertIn("line 50", back)
        self.assertNotIn("line 99", back)


class TerminalTest(unittest.TestCase):
    """gateway.py in a pseudo-terminal, two consoles that are the real protocol code, and the keys."""

    def test_the_interface_is_the_default_and_the_keys_change_the_view(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = pathlib.Path(tmp)
            peer = tmp / "net_peer"
            subprocess.run(["gcc", "-std=c99", "-O1", "-Wall", "-Wextra", "-Werror", "-D_DEFAULT_SOURCE", f"-I{NET}",
                            f"-I{ROOT / 'src/platform/pad'}", str(NET / "net_session.c"), str(NET / "net_udp.c"),
                            str(NET / "net_play.c"), str(TOOLS / "net_peer.c"), "-o", str(peer)], check=True)
            (tmp / "card.raw").write_bytes(bytes(range(256)) * 8)
            port = 42000 + os.getpid() % 2000
            child, master = pty.fork()
            if child == 0:
                os.environ.update(TERM="xterm", LINES="40", COLUMNS="100")
                os.execv(sys.executable, [sys.executable, str(TOOLS / "gateway.py"), "--port", str(port), "--card",
                                          str(tmp / "card.raw"), "--out", str(tmp / "sessions")])
            screen = bytearray()

            def read_for(seconds, until=None):
                end = time.monotonic() + seconds
                while time.monotonic() < end:
                    if select.select([master], [], [], 0.05)[0]:
                        try:
                            data = os.read(master, 65536)
                        except OSError:
                            return False
                        if not data:
                            return False
                        screen.extend(data)
                    if until and until in plain():
                        return True
                return until is None

            def plain():
                return re.sub(rb"\x1b\[[0-9;?]*[A-Za-z]|\x1b[()][A-Z0-9]|\x1b[=>]", b"", bytes(screen)).decode("utf-8", "replace")

            try:
                self.assertTrue(read_for(10, "waiting for a console"), plain())
                peers = [subprocess.Popen([str(peer), "join", f"127.0.0.1:{port}", "test build", "GFZE01", "-", ticks],
                                          stdout=subprocess.DEVNULL) for ticks in ("600", "900")]
                # the shorter one reaches its end; the other is told and stops short (net_peer's exit code 1)
                self.assertEqual([p.wait(timeout=40) for p in peers], [0, 1])
                read_for(1)
                for key, word in ((b"2", "Triggers"), (b"3", "compared"), (b"4", "games start"), (b"1", "alone")):
                    screen.clear()
                    os.write(master, key)
                    self.assertTrue(read_for(5, word), f"{key}: {plain()}")
                screen.clear()
                os.write(master, b"q")  # the session is still open: asked again
                self.assertTrue(read_for(2, "q again"), plain())
                os.write(master, b"q")
                read_for(10)
                _, status = os.waitpid(child, 0)
                child = None
                self.assertEqual(status, 0, plain())
                self.assertEqual(len(list((tmp / "sessions").iterdir())), 1)
            finally:
                if child:
                    os.kill(child, signal.SIGKILL)
                    os.waitpid(child, 0)
                os.close(master)


if __name__ == "__main__":
    unittest.main()
