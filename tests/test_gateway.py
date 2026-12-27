"""The gateway (src/tools/gateway.py) with two consoles that are the real protocol code: net_peer in join mode."""
import csv
import pathlib
import random
import select
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import unittest
import zlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
NET = ROOT / "src/platform/net"
BUILD = "v0.1.0-test, linked 2026-12-27T12:00Z"
TICKS, DELAY = 900, 3
INPUT = 9  # the packet type, at byte 4


class BadLine(threading.Thread):
    """Between one console and the gateway: loses INPUT packets and lets later ones overtake others, both ways."""

    def __init__(self, gateway_port, seed):
        super().__init__(daemon=True)
        self.near = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.near.bind(("127.0.0.1", 0))
        self.far = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.far.connect(("127.0.0.1", gateway_port))
        self.port = self.near.getsockname()[1]
        self.random = random.Random(seed)
        self.console = None
        self.held = {}
        self.lost = self.overtaken = 0
        self.stop = False

    def run(self):
        while not self.stop:
            for sock in select.select([self.near, self.far], [], [], 0.05)[0]:
                try:
                    data, address = sock.recvfrom(2048)
                except ConnectionError:
                    continue
                if sock is self.near:
                    self.console = address
                    self.pass_on(data, self.far.send)
                elif self.console:
                    self.pass_on(data, lambda d: self.near.sendto(d, self.console))
        self.near.close()
        self.far.close()

    def pass_on(self, data, send):
        way = send.__name__
        if data[4] == INPUT:
            roll = self.random.random()
            if roll < 0.15:
                self.lost += 1
                return
            if roll < 0.30 and way not in self.held:
                self.held[way] = data
                return
        send(data)
        late = self.held.pop(way, None)
        if late:
            self.overtaken += 1
            send(late)


class GatewayTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.peer = pathlib.Path(cls.tmp.name) / "net_peer"
        subprocess.run(["gcc", "-std=c99", "-O1", "-Wall", "-Wextra", "-Werror", "-D_DEFAULT_SOURCE", f"-I{NET}",
                        f"-I{ROOT / 'src/platform/pad'}", str(NET / "net_session.c"), str(NET / "net_udp.c"),
                        str(NET / "net_play.c"), str(ROOT / "src/tools/net_peer.c"), "-o", str(cls.peer)], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def setUp(self):
        self.dir = pathlib.Path(tempfile.mkdtemp(dir=self.tmp.name))
        card = self.dir / "card.raw"
        card.write_bytes(bytes(i * 7 & 0xFF for i in range(40000)))
        self.gateway = subprocess.Popen(
            [sys.executable, str(ROOT / "src/tools/gateway.py"), "--port", "0", "--card", str(card), "--delay", str(DELAY),
             "--out", str(self.dir / "sessions")], stdout=subprocess.PIPE, text=True)
        line = self.gateway.stdout.readline()
        self.assertIn("listening on UDP port", line)
        self.port = int(line.split()[-1])
        self.procs = []

    def tearDown(self):
        for p in self.procs + [self.gateway]:
            if p.poll() is None:
                p.kill()
            p.wait()
            if p.stdout:
                p.stdout.close()

    def join(self, *extra, build=BUILD, port=None):
        p = subprocess.Popen([str(self.peer), "join", f"127.0.0.1:{port or self.port}", build, "GFZE01", "-", str(TICKS), *extra],
                             stdout=subprocess.PIPE, text=True)
        self.procs.append(p)
        return p

    def stop_gateway(self):
        self.gateway.send_signal(signal.SIGINT)
        out, _ = self.gateway.communicate(timeout=10)
        return out

    def session(self):
        found = sorted((self.dir / "sessions").iterdir())
        self.assertEqual(len(found), 1, found)
        return found[0]

    def inputs(self):
        with open(self.session() / "inputs.csv", newline="") as f:
            return {(int(r["tick"]), int(r["player"])): int(r["buttons"], 16) for r in csv.DictReader(f)}

    def test_two_consoles_meet_and_everything_is_recorded(self):
        first = self.join("100:10:6")          # START at tick 100
        time.sleep(0.5)
        second = self.join("200:1:6")          # A at tick 200
        out1, _ = first.communicate(timeout=40)
        out2, _ = second.communicate(timeout=40)
        self.assertEqual((first.returncode, second.returncode), (0, 0), out1 + out2)
        self.assertIn("this console is player 1", out1)
        self.assertIn("this console is player 2", out2)
        self.assertIn("player 2 buttons 0x0 -> 0x1", out1)
        self.assertIn("player 1 buttons 0x0 -> 0x10", out2)
        self.stop_gateway()
        pads = self.inputs()
        self.assertEqual(pads[100 + DELAY, 1], 0x10)
        self.assertEqual(pads[200 + DELAY, 2], 0x1)
        self.assertEqual(pads[200 + DELAY, 1], 0)
        self.assertEqual(pads[1, 1], 0)        # the first ticks are at rest and never sent
        sums = [(self.session() / f"net_sum_p{p}.bin").read_bytes() for p in (1, 2)]
        self.assertEqual(len(sums[0]), 4 * TICKS)
        self.assertEqual(sums[0], sums[1])
        t = 203
        want = zlib.crc32(struct.pack("<IHH", t, pads[t, 1], pads[t, 2]))
        self.assertEqual(struct.unpack_from("<I", sums[0], 4 * (t - 1))[0], want)
        self.assertEqual((self.session() / "differ.csv").read_text().splitlines(), ["tick,player1,player2"])

    def test_a_bad_line_leaves_no_hole_in_the_records(self):
        lines = [BadLine(self.port, seed) for seed in (1, 2)]
        for line in lines:
            line.start()
        first = self.join("100:10:6", port=lines[0].port)
        time.sleep(0.5)
        second = self.join("200:1:6", port=lines[1].port)
        out1, _ = first.communicate(timeout=90)
        out2, _ = second.communicate(timeout=90)
        self.stop_gateway()
        for line in lines:
            line.stop = True
            line.join()
            self.assertGreater(line.lost, 50)
            self.assertGreater(line.overtaken, 50)
        pads = self.inputs()
        for player in (1, 2):
            ticks = sorted(t for t, p in pads if p == player)
            self.assertEqual(ticks, list(range(1, len(ticks) + 1)), out1 + out2)
            self.assertGreaterEqual(len(ticks), TICKS, out1 + out2)
        self.assertEqual(pads[100 + DELAY, 1], 0x10)
        self.assertEqual(pads[200 + DELAY, 2], 0x1)
        sums = [(self.session() / f"net_sum_p{p}.bin").read_bytes() for p in (1, 2)]
        self.assertEqual(sums[0], sums[1])
        self.assertEqual(len(sums[0]), 4 * TICKS)

    def test_a_tick_that_differs_is_reported(self):
        first = self.join()
        second = self.join("bad:500")
        first.communicate(timeout=40)
        second.communicate(timeout=40)
        out = self.stop_gateway()
        rows = (self.session() / "differ.csv").read_text().splitlines()
        self.assertEqual(len(rows), 2, rows)
        self.assertTrue(rows[1].startswith("500,"), rows)
        self.assertIn("tick 500 differs", out)

    def test_another_nro_is_refused_and_a_third_console_too(self):
        first = self.join()
        time.sleep(0.3)
        other = self.join(build="another build")
        out, _ = other.communicate(timeout=20)
        self.assertNotEqual(other.returncode, 0)
        self.assertIn("do not run the same NRO", out)
        second = self.join()
        time.sleep(0.3)
        third = self.join()
        out, _ = third.communicate(timeout=20)
        self.assertNotEqual(third.returncode, 0)
        self.assertIn("already has two consoles", out)
        first.communicate(timeout=40)
        second.communicate(timeout=40)
        self.assertEqual((first.returncode, second.returncode), (0, 0))


if __name__ == "__main__":
    unittest.main()
