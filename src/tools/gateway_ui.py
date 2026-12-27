"""The gateway's terminal interface: four views over what gateway.py holds. It reads, it changes nothing.

On Windows curses is not part of Python: python -m pip install windows-curses. Without it the gateway prints its log.
"""
import collections
import curses

VIEWS = ("Status", "Pads", "Sync", "Log")
BUTTONS = ("A", "B", "X", "Y", "START", "Z", "L", "R", "Up", "Down", "Left", "Right")  # bit order of FZGX_PAD_IN_*
STICK_MAX = 32767
BOX_W, BOX_H = 9, 5
DRAW_EVERY = 0.1   # s
KEYS_EVERY = 0.02  # s: a key read at each packet would slow the relay (Windows: 25 us a read)
RATE_OVER = 3.0   # s of ticks the speed is measured on


def line(text="", style=""):
    return [(text, style)]


def header(view):
    parts = [(" F-Zero GX gateway ", "title"), ("  ", "")]
    for i, name in enumerate(VIEWS):
        parts.append((f" {i + 1} {name} ", "tab" if name == view else "dim"))
    parts.append(("   q quit", "dim"))
    return [parts, line()]


def status(gw, info, now, rate):
    s = gw.settings
    out = [line(f"Listening on UDP port {info['port']}. On both consoles: Online = Join, then this address:")]
    out.append(line("    " + ("   ".join(info["addresses"]) or "(no address found: see ipconfig)"), "good"))
    out.append(line(f"Settings: delay {s['delay']} ticks, {s['hz']} Hz, wide screen {'on' if s['wide'] else 'off'}, "
                    f"audio {'on' if s['audio'] else 'off'}, {'one player per screen' if s['one_view'] else 'split screen'}"))
    out.append(line(f"Memory card: {info['card']} ({len(gw.card)} bytes), not modified"))
    out.append(line())
    for i, slot in enumerate(gw.slots):
        if not slot:
            out.append([(f"Player {i + 1}  ", "title"), ("  waiting for a console", "dim")])
            out.append(line())
            continue
        other = gw.slots[1 - i]
        state = ("left" if slot.left else "alone (the other left)" if other and other.left else
                 "playing" if gw.started else "has the card" if slot.done else "connected")
        out.append([(f"Player {i + 1}  ", "title"), (f"  {slot.address[0]}:{slot.address[1]}  ", ""),
                    (state, "bad" if slot.left else "good"),
                    (f"   heard {max(0.0, now - slot.heard):.1f} s ago, {slot.packets} packets", "dim")])
        out.append(line(f"            {slot.build}, {slot.game}"))
    out.append(line())
    r = gw.recorder
    if r:
        seconds = int(now - r.started) if now > r.started else 0
        out.append(line(f"Session: running {seconds // 60:02d}:{seconds % 60:02d}, tick {min(r.top)}, {rate:.0f} ticks/s", "good"))
        out.append(line(f"Records: {r.dir}", "dim"))
    else:
        out.append(line("Session: the games start when both consoles have the card"))
    if gw.last:
        out += [line("The last session:", "dim"), line(f"    {gw.last}", "dim")]
    return out


def stick(x, y):
    """The box of a stick, its dot where the stick is (up is positive y)."""
    cx = round((max(-STICK_MAX, min(STICK_MAX, x)) + STICK_MAX) * (BOX_W - 1) / (2 * STICK_MAX))
    cy = round((STICK_MAX - max(-STICK_MAX, min(STICK_MAX, y))) * (BOX_H - 1) / (2 * STICK_MAX))
    rows = ["+" + "-" * BOX_W + "+"]
    for row in range(BOX_H):
        rows.append("|" + "".join("O" if (col, row) == (cx, cy) else " " for col in range(BOX_W)) + "|")
    return rows + [rows[0]]


def bar(value):
    n = round(value * 10 / 255)
    return "[" + "#" * n + "-" * (10 - n) + f"] {value:3d}"


def pads(gw):
    out = []
    for player in (0, 1):
        r = gw.recorder
        tick, pad = r.pads[player] if r else (0, (0,) * 7)
        buttons, sx, sy, cx, cy, left, right = pad
        out.append([(f"Player {player + 1}", "title"), (f"   tick {tick}" if r else "   no session", "dim")])
        row = [("  ", "")]
        for bit, name in enumerate(BUTTONS):
            row.append((f" {name} ", "hot" if buttons & 1 << bit else "dim"))
        out.append(row)
        for main, c in zip(stick(sx, sy), stick(cx, cy)):
            out.append(line(f"   {main}    {c}"))
        out.append(line(f"   stick        C stick      Triggers  L {bar(left)}   R {bar(right)}"))
        out.append(line())
    return out


def sync(gw):
    r = gw.recorder
    if not r:
        if not gw.last:
            return [line("No session yet: nothing to compare.")]
        return [line("The last session:"), line(f"    {gw.last}")]
    out = [line(f"Checksums compared {r.compared}, differing {r.differing}", "bad" if r.differing else "good"),
           line(f"Checksums received: player 1 {len(r.sums[0])}, player 2 {len(r.sums[1])}"),
           line(f"Controllers recorded up to tick: player 1 {r.top[0]}, player 2 {r.top[1]} "
                f"(player 1 ahead by {r.top[0] - r.top[1]})"),
           line()]
    if not r.recent:
        return out + [line("Every compared tick is the same on both consoles.", "dim")]
    out.append(line("Last differing ticks:      player 1     player 2"))
    out += [line(f"  tick {tick:<16d}  0x{a:08x}   0x{b:08x}", "bad") for tick, a, b in r.recent]
    return out


def log_view(log, scroll, rows):
    entries = list(log)
    end = max(min(rows, len(entries)), len(entries) - scroll)
    return [line(entry) for entry in entries[max(0, end - rows):end]]


def render(view, gw, info, log, now, rate, scroll, height=40):
    """The whole screen as lines of (text, style) parts."""
    out = header(view)
    if view == "Status":
        return out + status(gw, info, now, rate)
    if view == "Pads":
        return out + pads(gw)
    if view == "Sync":
        return out + sync(gw)
    return out + log_view(log, scroll, max(1, height - len(out)))


def styles():
    base = {"": curses.A_NORMAL, "title": curses.A_BOLD, "tab": curses.A_REVERSE | curses.A_BOLD, "dim": curses.A_DIM,
            "hot": curses.A_REVERSE | curses.A_BOLD, "good": curses.A_BOLD, "bad": curses.A_BOLD}
    try:
        curses.start_color()
        curses.use_default_colors()
        curses.init_pair(1, curses.COLOR_GREEN, -1)
        curses.init_pair(2, curses.COLOR_RED, -1)
        base["good"] |= curses.color_pair(1)
        base["bad"] |= curses.color_pair(2)
    except curses.error:
        pass  # a terminal without colors keeps bold
    return base


class Screen:
    def __init__(self, win, gw, info, log):
        self.win, self.gw, self.info, self.log = win, gw, info, log
        self.view, self.scroll, self.drawn, self.asked, self.polled = 0, 0, 0.0, -10.0, 0.0
        self.ticks = collections.deque()
        self.recorder = None
        self.styles = styles()
        win.nodelay(True)
        win.keypad(True)
        try:
            curses.curs_set(0)
        except curses.error:
            pass

    def rate(self, now):
        r = self.gw.recorder
        if r is not self.recorder:
            self.recorder = r
            self.ticks.clear()
        if not r:
            return 0.0
        self.ticks.append((now, min(r.top)))
        while now - self.ticks[0][0] > RATE_OVER:
            self.ticks.popleft()
        (t0, k0), (t1, k1) = self.ticks[0], self.ticks[-1]
        return (k1 - k0) / (t1 - t0) if t1 > t0 else 0.0

    def key(self, key, now):
        """True: stop the gateway."""
        view = self.view
        if key in (ord("q"), ord("Q"), 3):
            if not self.gw.started or now - self.asked < 3.0:
                return True
            self.asked = now  # a running session: q once more
        elif ord("1") <= key < ord("1") + len(VIEWS):
            view = key - ord("1")
        elif key in (ord("\t"), curses.KEY_RIGHT):
            view = (view + 1) % len(VIEWS)
        elif key == curses.KEY_LEFT:
            view = (view - 1) % len(VIEWS)
        elif key == curses.KEY_UP:
            self.scroll = min(self.scroll + 1, max(0, len(self.log) - 1))
        elif key == curses.KEY_DOWN:
            self.scroll = max(0, self.scroll - 1)
        if view != self.view or key == curses.KEY_RESIZE:
            self.view, self.scroll = view, 0
            if key == curses.KEY_RESIZE and hasattr(curses, "resize_term"):
                curses.resize_term(0, 0)
            self.win.clear()
        self.drawn = 0.0  # show the key's effect now
        return False

    def draw(self, now):
        height, width = self.win.getmaxyx()
        lines = render(VIEWS[self.view], self.gw, self.info, self.log, now, self.rate(now), self.scroll, height)
        if now - self.asked < 3.0:
            lines[1:2] = [line(" A session is running: q again to stop the gateway. ", "hot")]
        self.win.erase()
        for y, parts in enumerate(lines[:height]):
            x = 0
            for text, style in parts:
                if x >= width - 1:
                    break
                try:
                    self.win.addnstr(y, x, text, width - 1 - x, self.styles[style])
                except curses.error:
                    pass
                x += len(text)
        self.win.refresh()

    def tick(self, now):
        """Called by the gateway's loop between packets; True: stop."""
        if now - self.polled >= KEYS_EVERY:
            self.polled = now
            while (key := self.win.getch()) != -1:
                if self.key(key, now):
                    return True
        if now - self.drawn >= DRAW_EVERY:
            self.drawn = now
            self.draw(now)
        return False


def run(serve, gw, info, log):
    """The gateway's loop under the screen; the terminal is restored on the way out, faults included."""
    curses.wrapper(lambda win: serve(Screen(win, gw, info, log).tick))
