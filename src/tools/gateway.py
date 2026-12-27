#!/usr/bin/env python3
"""A gateway for online play: the host that two consoles on different networks both join.

    python3 gateway.py --card MemoryCardA.USA.raw [--port 41990] [--delay 4] [--out sessions]

On each console choose Online: Join and type the gateway's address. The first to arrive is player 1. The gateway gives
both the same memory card and settings, passes their packets to each other, and records the session: the controllers of
both players at every tick (inputs.csv), both checksum files as the consoles write them (net_sum_p1.bin,
net_sum_p2.bin: 4 bytes a tick from tick 1) and the ticks whose checksums differ (differ.csv).

In a terminal it shows an interface (gateway_ui.py: status, pads, sync, log); --plain prints the log only, as does a
redirected output. On Windows the interface needs: python -m pip install windows-curses.

It speaks the protocol of src/platform/net/net_session.c. Only the machine that runs it has to be reachable: open its
UDP port. It has no password: whoever reaches that port and speaks the protocol while a place is free receives the
card; the second console must have the first one's build, disc and script. Standard library only, but for the interface on Windows (below).
"""
import argparse
import collections
import os
import pathlib
import signal
import socket
import struct
import sys
import time
import zlib

MAGIC = 0x4E5A4646
PROTOCOL = 2
HELLO, WELCOME, REFUSE, CARD_REQ, CARD, DONE, GO, READY, INPUT, BYE, WAIT = range(1, 12)
BAD_PROTOCOL, BAD_BUILD, BAD_DISC, BAD_SCRIPT, BUSY = 1, 2, 3, 4, 6
HEADER = struct.Struct("<IBBHI")  # magic, type, protocol, 0, session
HELLO_BODY = struct.Struct("<I64s8sBI")  # nonce, build line, game id, revision, auto_input checksum
WELCOME_BODY = struct.Struct("<IBBBBBBII")  # nonce, delay, Hz, wide, audio, one view, player, card size, card checksum
PAD = struct.Struct("<HhhhhBB")  # buttons, stick, C stick, triggers
PIECE = 1024
CARD_MAX = 16 << 20
DELAY_MAX = 10
JOINING_SILENCE = 15.0  # s before a console that has not started is forgotten
RUNNING_SILENCE = 30.0  # s without a packet from either before the session is closed


def packet(kind, session, body=b""):
    return HEADER.pack(MAGIC, kind, PROTOCOL, 0, session) + body


def shown(raw):
    """A string that came from the network, made fit for a terminal and a file."""
    return "".join(c if " " <= c <= "~" else "?" for c in raw.rstrip(b"\0").decode("latin-1"))


class Slot:
    def __init__(self, address, nonce, identity, now):
        self.address, self.nonce, self.identity, self.heard = address, nonce, identity, now
        self.done = self.left = False
        self.build = shown(identity[0])
        self.game = f"{shown(identity[1])} rev {identity[2]}"
        self.packets = 0


class Recorder:
    """The files of one session, written as the packets come: a stopped gateway loses nothing it has seen."""

    def __init__(self, root, header, delay, log):
        name = time.strftime("%Y%m%d-%H%M%S")
        for n in range(1, 1000):
            self.dir = pathlib.Path(root) / f"{name}-{n}"
            if not self.dir.exists():
                break
        self.dir.mkdir(parents=True)
        (self.dir / "session.txt").write_text(header)
        self.inputs = open(self.dir / "inputs.csv", "w", buffering=1)
        self.inputs.write("tick,player,buttons,stick_x,stick_y,substick_x,substick_y,trigger_l,trigger_r\n")
        self.differ = open(self.dir / "differ.csv", "w", buffering=1)
        self.differ.write("tick,player1,player2\n")
        self.sum_files = [open(self.dir / f"net_sum_p{p}.bin", "w+b", buffering=0) for p in (1, 2)]
        self.sums = ({}, {})
        self.top = [delay, delay]  # the last tick each player's controller is recorded for
        self.differing = self.compared = 0
        self.pads = [(0, (0,) * 7), (0, (0,) * 7)]  # each player's last recorded controller and its tick
        self.recent = collections.deque(maxlen=8)    # the last differing ticks
        self.started = time.monotonic()
        self.log = log
        for tick in range(1, delay + 1):  # at rest on both consoles, and never sent
            for player in (0, 1):
                self._pad(tick, player, (0,) * 7)

    def _pad(self, tick, player, pad):
        self.pads[player] = (tick, pad)
        self.inputs.write(f"{tick},{player + 1},0x{pad[0]:x},{','.join(str(v) for v in pad[1:])}\n")

    def input(self, player, body):
        """One console's INPUT packet: its controllers from `first` on, then its last checksums."""
        try:
            _ack, first, count = struct.unpack_from("<IIB", body)
            at = 9
            pads = [PAD.unpack_from(body, at + i * PAD.size) for i in range(count)]
            at += count * PAD.size
            sum_first, sums = struct.unpack_from("<IB", body, at)
            values = struct.unpack_from(f"<{sums}I", body, at + 5)
        except struct.error:
            return
        for i, pad in enumerate(pads):
            if first + i == self.top[player] + 1:
                self._pad(first + i, player, pad)
                self.top[player] = first + i
        for i, value in enumerate(values):
            self._sum(player, sum_first + i, value)

    def _sum(self, player, tick, value):
        if tick < 1 or tick in self.sums[player]:
            return
        self.sums[player][tick] = value
        self.sum_files[player].seek(4 * (tick - 1))
        self.sum_files[player].write(struct.pack("<I", value))
        other = self.sums[1 - player].get(tick)
        if other is None:
            return
        self.compared += 1
        if other != value:
            a, b = self.sums[0][tick], self.sums[1][tick]
            self.differ.write(f"{tick},0x{a:08x},0x{b:08x}\n")
            self.differing += 1
            self.recent.append((tick, a, b))
            if self.differing <= 20:
                self.log(f"tick {tick} differs: 0x{a:08x} for player 1, 0x{b:08x} for player 2")

    def close(self):
        """The files closed; what the session was, in one line."""
        missing = [max(s, default=0) - len(s) for s in self.sums]
        summary = (f"{min(self.top)} ticks, {self.compared} checksums compared, {self.differing} differing, "
                   f"{missing[0]} and {missing[1]} not received")
        self.log(f"session written to {self.dir}: {summary}")
        for f in [self.inputs, self.differ, *self.sum_files]:
            f.close()
        return summary


class Gateway:
    """The host's side of the protocol for two guests. No socket here: packets in, (packet, address) pairs out."""

    def __init__(self, card, settings, out, log):
        self.card, self.settings, self.out, self.log = card, settings, out, log
        self.last = None  # the summary of the last session closed
        self.reset()

    def reset(self):
        self.slots = [None, None]
        self.session = int.from_bytes(os.urandom(4), "little") or 1
        self.started = False
        self.recorder = None

    def close(self):
        if self.recorder:
            self.last = self.recorder.close()
        self.reset()

    def _refuse(self, nonce, why, address):
        return [(packet(REFUSE, 0, struct.pack("<IB", nonce, why)), address)]

    def _welcome(self, player, address):
        s = self.settings
        body = WELCOME_BODY.pack(self.slots[player].nonce, s["delay"], s["hz"], s["wide"], s["audio"], s["one_view"], player,
                                 len(self.card), zlib.crc32(self.card))
        return [(packet(WELCOME, self.session, body), address)]

    def _hello(self, protocol, body, address, now):
        if len(body) < 4:
            return []
        nonce = struct.unpack_from("<I", body)[0]
        if protocol != PROTOCOL or len(body) != HELLO_BODY.size:
            return self._refuse(nonce, BAD_PROTOCOL, address)
        identity = HELLO_BODY.unpack(body)[1:]
        player = next((i for i, s in enumerate(self.slots) if s and s.address == address), None)
        if player is not None and self.slots[player].nonce == nonce:
            self.slots[player].heard = now
            return self._welcome(player, address)
        if self.started:
            return self._refuse(nonce, BUSY, address)
        if player is None:
            player = next((i for i, s in enumerate(self.slots) if s is None), None)
            if player is None:
                return self._refuse(nonce, BUSY, address)
        other = self.slots[1 - player]
        if other:
            build, game, revision, script = other.identity
            why = (BAD_BUILD if identity[0] != build else BAD_DISC if identity[1:3] != (game, revision)
                   else BAD_SCRIPT if identity[3] != script else 0)
            if why:
                return self._refuse(nonce, why, address)
        self.slots[player] = Slot(address, nonce, identity, now)
        self.log(f"player {player + 1} is {address[0]}:{address[1]} ({shown(identity[1])}, {shown(identity[0])})")
        return self._welcome(player, address)

    def _start(self):
        self.started = True
        lines = [f"player {i + 1}: {s.address[0]}:{s.address[1]}, {s.build}, {s.game}" for i, s in enumerate(self.slots)]
        lines.append(" ".join(f"{k}={v}" for k, v in self.settings.items()))
        self.recorder = Recorder(self.out, "\n".join(lines) + "\n", self.settings["delay"], self.log)
        self.log("both consoles have the card: the games start")

    def receive(self, data, address, now):
        if len(data) < HEADER.size:
            return []
        magic, kind, protocol, _, session = HEADER.unpack_from(data)
        body = data[HEADER.size:]
        if magic != MAGIC:
            return []
        if kind == HELLO:
            return self._hello(protocol, body, address, now)
        player = next((i for i, s in enumerate(self.slots) if s and s.address == address), None)
        if player is None or protocol != PROTOCOL or session != self.session:
            return []
        slot, other = self.slots[player], self.slots[1 - player]
        slot.heard = now
        slot.packets += 1
        if kind == CARD_REQ and body and len(body) == 1 + 4 * body[0]:
            out = []
            for piece in struct.unpack_from(f"<{body[0]}I", body, 1):
                if piece * PIECE < len(self.card):
                    out.append((packet(CARD, session, struct.pack("<I", piece) + self.card[piece * PIECE:(piece + 1) * PIECE]), address))
            return out
        if kind == DONE:
            slot.done = True
            if not (other and other.done):
                return [(packet(WAIT, session), address)]
            first = not self.started
            if first:
                self._start()
            targets = self.slots if first else [slot]
            return [(packet(GO, session), s.address) for s in targets]
        if kind in (READY, INPUT) and self.started:
            if kind == INPUT:
                self.recorder.input(player, body)
            return [(data, other.address)] if not other.left else []
        if kind == BYE:
            if not self.started:
                self.log(f"player {player + 1} left before the start")
                self.slots[player] = None
                return []
            if not slot.left:
                slot.left = True
                self.log(f"player {player + 1} left")
            out = [] if other.left else [(data, other.address)]
            if other.left:
                self.close()
            return out
        return []

    def expire(self, now):
        if not self.started:
            for i, s in enumerate(self.slots):
                if s and now - s.heard > JOINING_SILENCE:
                    self.log(f"player {i + 1} no longer answers: its place is free")
                    self.slots[i] = None
        elif all(s.left or now - s.heard > RUNNING_SILENCE for s in self.slots):
            self.log("neither console answers: the session is closed")
            self.close()


def local_addresses():
    """This machine's IPv4 addresses, the one of the default route first (nothing is sent to find it)."""
    found = []
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
            probe.connect(("192.0.2.1", 9))
            found.append(probe.getsockname()[0])
    except OSError:
        pass
    try:
        found += socket.gethostbyname_ex(socket.gethostname())[2]
    except OSError:
        pass
    return [a for i, a in enumerate(found) if not a.startswith("127.") and a not in found[:i]]


def main():
    parser = argparse.ArgumentParser(description="Host an online session for two consoles that both Join this machine.")
    parser.add_argument("--card", required=True, help="memory card image (.raw) both consoles play with; it is not modified")
    parser.add_argument("--port", type=int, default=41990, help="UDP port (default 41990; 0: any free one)")
    parser.add_argument("--delay", type=int, default=4, help="ticks (frames of the game) between a press and its effect, 1 to 10 (default 4)")
    parser.add_argument("--hz", type=int, choices=(50, 60), default=60)
    parser.add_argument("--no-wide", action="store_true", help="the game's 4:3 picture instead of Wide Screen")
    parser.add_argument("--no-audio", action="store_true")
    parser.add_argument("--split", action="store_true", help="the game's split screen instead of one player per screen")
    parser.add_argument("--out", default="gateway-sessions", help="folder of the session records")
    parser.add_argument("--plain", action="store_true", help="print the log only, without the terminal interface")
    args = parser.parse_args()
    if not 1 <= args.delay <= DELAY_MAX:
        parser.error(f"--delay: 1 to {DELAY_MAX}")
    card = pathlib.Path(args.card).read_bytes()
    if not 0 < len(card) <= CARD_MAX:
        parser.error("--card: an image of 1 byte to 16 MiB")
    settings = {"delay": args.delay, "hz": args.hz, "wide": int(not args.no_wide), "audio": int(not args.no_audio),
                "one_view": int(not args.split)}

    lines = collections.deque(maxlen=1000)
    unprinted = collections.deque(maxlen=12)  # what only the screen showed
    screen_on = False

    def log(text):
        lines.append(text)
        if screen_on:
            unprinted.append(text)
        else:
            print(f"gateway: {text}", flush=True)

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.bind(("0.0.0.0", args.port))
    sock.settimeout(0.2)
    port = sock.getsockname()[1]
    log(f"listening on UDP port {port}")
    gateway = Gateway(card, settings, args.out, log)
    stop = []
    for number in (signal.SIGINT, signal.SIGTERM):
        signal.signal(number, lambda *_: stop.append(True))

    def serve(tick):
        while not stop:
            try:
                data, address = sock.recvfrom(2048)
            except socket.timeout:
                data = None
            except ConnectionError:  # Windows reports a packet that found nobody
                data = None
            now = time.monotonic()
            if data is not None:
                for out, to in gateway.receive(data, address, now):
                    try:
                        sock.sendto(out, to)
                    except OSError as error:
                        log(f"cannot send to {to[0]}:{to[1]}: {error}")
            gateway.expire(now)
            if tick(now):
                break

    ui = None
    if not args.plain and sys.stdin.isatty() and sys.stdout.isatty():
        try:
            import gateway_ui as ui
        except ImportError:
            log("no curses here (on Windows: python -m pip install windows-curses): plain output")
    try:
        if ui:
            info = {"port": port, "addresses": local_addresses(), "card": pathlib.Path(args.card).name}
            sock.settimeout(0.05)  # the keys and the picture are looked after between packets
            screen_on = True
            ui.run(serve, gateway, info, lines)
        else:
            serve(lambda now: False)
    finally:
        screen_on = False
        gateway.close()
        for text in unprinted:  # the screen is gone: leave the end of its log in the terminal
            print(f"gateway: {text}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
