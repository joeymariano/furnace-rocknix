"""arcd.py - a pretend RG ARC-D for the tests: presses buttons in Furnace, reads the words on
its screen and listens to its sound.

    arc.go("MACRO")              go to a page
    arc.press("C+B D*3 B")       hold C and tap B, tap down three times, tap B
    arc.press("B,B")             a double tap
    arc.says("SAVED")            the bottom line says this (waits a moment for it)
    arc.shows("OPEN")            it's anywhere on the screen
    arc.row(0)                   the text of numbered row 00
    arc.picked()                 what the cursor is on
    arc.find("TRIM")             move the cursor to it, on a page with values and buttons
    with arc.holding("B"): ...   keep a button down
    arc.hear("L")                press something and listen: .loud, .seconds, .bright
"""

import contextlib
import os
import re
import subprocess
import time

import numpy

SOURCE = os.environ.get("ARC_SOURCE", "/src")
PROGRAM = os.environ.get("ARC_PROGRAM", "/src/build-rocknix/furnace")
PAD_LIBRARY = "/tests/pretend_pad.so"

# SDL's numbers for the ARC-D's buttons, as in arcTracker.h. C and Z are the stick clicks.
BUTTONS = {"A": 0, "B": 1, "X": 2, "Y": 3, "START": 6, "Z": 7, "C": 8, "U": 11, "D": 12, "L": 13, "R": 14}
TRIGGERS = {"L2": 4, "R2": 5}
PAGES = [
    ["PROJECT", "GROOVE", "HELP", "OPTIONS"],
    ["SONG", "PHRASE", "INSTR", "MACRO"],
    ["FILES", "SCOPE", "SAMPLE", "WAVE"],
]

WIDTH, HEIGHT = 320, 240  # dots; each is 2x2 pixels on the ARC-D's screen
CELL = 8  # dots per character
TITLE_Y, HINT_Y = 2, 28 * CELL + 6
LIST_TOP = 4  # the first numbered row, in characters
SIDE_STRIP_X = 34 * CELL  # right of this is the strip with the channels
DOUBLE_TAP = 0.4  # seconds; a little more than Furnace's own
FRAME = 0.03  # a little more than one screen update


# --- reading the screen ---------------------------------------------------------------


def _read_font():
    """The font, straight from the source code: {the dots of a character: the character}"""
    text = open(SOURCE + "/src/gui/arcFont.h").read()
    table = text[text.index("arcFont["):]
    table = table[table.index("=") :]
    values = [int(i, 16) for i in re.findall(r"0x[0-9a-fA-F]{1,2}", table)]
    font = {}
    for i in range(1, len(values) // 8):  # 0 is a space
        dots = int.from_bytes(bytes(values[i * 8 : i * 8 + 8]), "big")
        font.setdefault(dots, chr(32 + i))
    return font


def _read_colors():
    """Dracula's colors, from the source code: {name: number}"""
    text = open(SOURCE + "/src/gui/arcTracker.cpp").read()
    table = text[text.index("ArcPalette dracula={") :]
    table = table[: table.index("};")]
    found = re.findall(r"IM_COL32\(0x(..),0x(..),0x(..),255\),? *// (\w+)", table)
    return {name: int(r + g + b, 16) for r, g, b, name in found}


FONT = _read_font()
COLORS = _read_colors()
_KNOWN = numpy.array(sorted(FONT), dtype=numpy.uint64)


class Screen:
    """The words on one picture of the screen."""

    def __init__(self, dots):
        self.cells = {}  # (y, x): character
        self.on_cursor = {}  # the same, for what's under the cursor
        for color in COLORS.values():
            for y, x, letter in self._find(dots, color):
                self.cells[y, x] = letter
                # the cursor is a pink block with dark letters, one dot larger than they are
                if color == COLORS["back"]:
                    block = dots[max(0, y - 1) : y + CELL, max(0, x - 1) : x + CELL]
                    edge = numpy.concatenate((block[0], block[:, 0]))
                    if (edge == COLORS["pink"]).all() and len(numpy.unique(block)) == 2:
                        self.on_cursor[y, x] = letter

    @staticmethod
    def _find(dots, color):
        """Every spot where the dots of one color are exactly a character."""
        is_on = (dots == color).astype(numpy.uint64)
        # 8 dots to the right as one number, then 8 of those below each other
        line = sum(is_on[:, i : WIDTH - 7 + i] << numpy.uint64(7 - i) for i in range(8))
        whole = sum(line[i : HEIGHT - 7 + i] << numpy.uint64(8 * (7 - i)) for i in range(8))
        for y, x in zip(*numpy.nonzero(numpy.isin(whole, _KNOWN))):
            yield int(y), int(x), FONT[int(whole[y, x])]

    @staticmethod
    def _join(cells):
        """Characters as lines of text. What's printed together is 8 dots apart."""
        lines = {}
        for (y, x), letter in cells.items():
            line = lines.setdefault((y, x % CELL), [" "] * (WIDTH // CELL))
            line[x // CELL] = letter
        return {where: "".join(line).rstrip() for where, line in sorted(lines.items())}

    def lines(self):
        return [text for text in self._join(self.cells).values() if text.strip()]

    def at(self, y, width=WIDTH):
        """The text on a line, from the left. Parts that are a few dots apart are joined."""
        found = sorted((x, letter) for (cell_y, x), letter in self.cells.items() if cell_y == y and x < width)
        text, end = "", 0
        for x, letter in found:
            text += " " * max(0, round((x - end) / CELL)) + letter
            end = x + CELL
        return text.strip()

    def place_of(self, text):
        """Where a word starts: (y, x) in dots."""
        for (y, x), line in self._join(self.cells).items():
            if text in line:
                return y, x + line.index(text) * CELL
        raise AssertionError(f"{text} isn't on the screen")

    def picked(self):
        """What the cursor is on. The page map in the corner has one too: that doesn't count."""
        on_page = {(y, x): letter for (y, x), letter in self.on_cursor.items() if x < SIDE_STRIP_X}
        return " ".join(text.strip() for text in self._join(on_page).values())


# --- listening ------------------------------------------------------------------------


class Sound:
    """What was heard: how loud, for how long, and how high or hissing it was."""

    RATE, PIECE = 48000, 960  # 20 ms
    SILENCE = 0.003

    def __init__(self, samples):
        pieces = samples[: len(samples) // self.PIECE * self.PIECE].reshape(-1, self.PIECE)
        pieces = pieces - pieces.mean(axis=1, keepdims=True)
        volume = numpy.sqrt((pieces**2).mean(axis=1))
        heard = pieces[volume > self.SILENCE]
        self.loud = float(volume.max()) if len(volume) else 0.0
        self.seconds = len(heard) * self.PIECE / self.RATE
        # how often the wave goes up and down, per second
        crossings = (numpy.diff(numpy.signbit(heard), axis=1) != 0).sum(axis=1)
        self.bright = float(numpy.median(crossings)) * self.RATE / self.PIECE / 2 if len(heard) else 0.0

    def __bool__(self):
        return self.seconds > 0

    def __repr__(self):
        return f"Sound(loud {self.loud:.3f}, {self.seconds:.2f} s, bright {self.bright:.0f})"


# --- the ARC-D ------------------------------------------------------------------------


class Arc:
    """One running Furnace, with a home folder of its own. Nothing in it is anyone's."""

    def __init__(self, folder, screen, open_song=None, settings=()):
        self.folder = str(folder)
        self.songs_folder = self.folder + "/songs"
        os.makedirs(self.songs_folder, exist_ok=True)
        self.screen_number, self.framebuffer = screen
        self._last_tap = (None, 0.0)
        self._write_settings(settings)

        pad = self.folder + "/pad"
        os.mkfifo(pad)
        self._sound_file = self.folder + "/sound.raw"
        environment = dict(
            os.environ, HOME=self.folder, DISPLAY=self.screen_number, LIBGL_ALWAYS_SOFTWARE="1",
            LD_PRELOAD=PAD_LIBRARY, PRETEND_PAD=pad,
            SDL_AUDIODRIVER="disk", SDL_DISKAUDIOFILE=self._sound_file,
        )
        command = [PROGRAM] + ([open_song] if open_song else [])
        self._log = open(self.folder + "/log", "w")
        self._program = subprocess.Popen(command, env=environment, stdout=self._log, stderr=self._log)
        self._pad = open(pad, "w")

    def _write_settings(self, extra):
        settings = dict(
            arcTracker="true", tutIntroPlayed="true", tutProtoWelcome2="true", alwaysPlayIntro=0,
            lastWindowWidth=640, lastWindowHeight=480, lastWindowX=0, lastWindowY=0,
            audioEngine=0, audioRate=48000, audioBufSize=1024, lastDirSong=self.songs_folder,
        )
        settings.update(extra)
        os.makedirs(self.folder + "/.config/furnace", exist_ok=True)
        with open(self.folder + "/.config/furnace/furnace.cfg", "w") as file:
            file.writelines(f"{name}={value}\n" for name, value in settings.items())

    def close(self):
        self._pad.close()
        self._program.kill()
        self._program.wait()
        self._log.close()
        if os.path.exists(self._sound_file):
            os.remove(self._sound_file)  # large

    def is_running(self):
        return self._program.poll() is None

    # --- buttons ---

    def _send(self, name, is_down):
        if name in TRIGGERS:
            self._pad.write(f"a {TRIGGERS[name]} {32767 if is_down else 0}\n")
        else:
            self._pad.write(f"{'d' if is_down else 'u'} {BUTTONS[name]}\n")
        self._pad.flush()
        time.sleep(FRAME)

    def _tap(self, name):
        self._send(name, True)
        self._send(name, False)
        self._last_tap = (name, time.monotonic())

    def press(self, steps):
        """See the top of this file. Separate steps are never a double tap by accident."""
        for step in steps.split():
            step, _, times = step.partition("*")
            *held, taps = step.split("+")
            for _ in range(int(times or 1)):
                last, when = self._last_tap
                if last == taps.split(",")[0] and last in "BC":
                    time.sleep(max(0.0, DOUBLE_TAP - (time.monotonic() - when)))
                for name in held:
                    self._send(name, True)
                for name in taps.split(","):
                    self._tap(name)
                for name in reversed(held):
                    self._send(name, False)

    @contextlib.contextmanager
    def holding(self, name):
        self._send(name, True)
        yield
        self._send(name, False)
        self._last_tap = (name, time.monotonic())

    # --- the screen ---

    def screen(self):
        """What's on it right now."""
        raw = open(self.framebuffer, "rb").read()
        header = numpy.frombuffer(raw[:100], dtype=">u4")  # an XWD file
        start = int(header[0]) + int(header[19]) * 12
        pixels = numpy.frombuffer(raw, dtype="<u4", offset=start, count=640 * 480).reshape(480, 640)
        return Screen(pixels[::2, ::2] & 0xFFFFFF)

    def wait_for(self, check, seconds=2.0):
        """Looks again and again, until it's true or the time is up."""
        end = time.monotonic() + seconds
        while True:
            if check(self.screen()):
                return True
            if time.monotonic() > end:
                return False
            time.sleep(FRAME)

    def settle(self):
        """Time for the last press to reach the screen."""
        time.sleep(4 * FRAME)

    def says(self, text, seconds=2.0):
        return self.wait_for(lambda screen: text in screen.at(HINT_Y), seconds)

    def shows(self, text, seconds=2.0):
        return self.wait_for(lambda screen: any(text in line for line in screen.lines()), seconds)

    def bottom(self):
        self.settle()
        return self.screen().at(HINT_Y)

    def title(self):
        self.settle()
        return self.screen().at(TITLE_Y)

    def row(self, number):
        """What's in a numbered row, without its number. Only for lists that don't scroll."""
        self.settle()
        return self.screen().at((LIST_TOP + number) * CELL, SIDE_STRIP_X)[2:].strip()

    def picked(self):
        self.settle()
        return self.screen().picked()

    def find(self, text):
        """Moves the cursor to a word on a page made of fields: first to its line, then along it."""
        for _ in range(40):
            self.settle()
            screen = self.screen()
            to_y, to_x = screen.place_of(text)
            y, x = min(screen.on_cursor)
            if (y, x) == (to_y, to_x):
                return
            if y != to_y:
                self.press("D" if to_y > y else "U")
            else:
                self.press("R" if to_x > x else "L")
        raise AssertionError(f"couldn't get to {text}")

    def find_choice(self, text):
        """The same in a menu, where only up and down move."""
        for _ in range(20):
            self.settle()
            screen = self.screen()
            to_y, to_x = screen.place_of(text)
            # the list below the menu has a cursor too: only look at the menu's own column
            y = next(y for y, x in screen.on_cursor if x == to_x)
            if y == to_y:
                return
            self.press("D" if to_y > y else "U")
        raise AssertionError(f"couldn't get to {text}")

    def read_bottom_line(self, seconds=60):
        """All of it, while it scrolls by: every look adds what's new at the end."""
        whole = self.bottom()
        end = time.monotonic() + seconds
        last = whole
        while time.monotonic() < end:
            time.sleep(FRAME)
            now = self.screen().at(HINT_Y)
            if now == last or len(now) < 20:
                continue
            last = now
            if whole.startswith(now[:30]) and len(whole) > 60:
                return whole  # it started over
            # the longest end of what we have that this begins with
            overlap = next((i for i in range(len(now), 4, -1) if whole.endswith(now[:i])), 0)
            whole += now[overlap:]
        return whole

    def go(self, page):
        """To another page, over the map: first left and right, then up and down."""
        place = {name: (x, y) for y, line in enumerate(PAGES) for x, name in enumerate(line)}
        here = self.title().split()[0]
        (from_x, from_y), (to_x, to_y) = place[here], place[page]
        across, down = to_x - from_x, to_y - from_y
        if across:
            self.press(f"C+{'R' if across > 0 else 'L'}*{abs(across)}")
        if down:
            self.press(f"C+{'D' if down > 0 else 'U'}*{abs(down)}")
        assert self.wait_for(lambda screen: screen.at(TITLE_Y).startswith(page)), f"never got to {page}"

    # --- sound ---

    def hear(self, steps="", seconds=0.5):
        """Presses something and listens from just before it."""
        frame = 8  # bytes: two channels
        start = os.path.getsize(self._sound_file) // frame * frame
        self.press(steps)
        time.sleep(seconds)
        with open(self._sound_file, "rb") as file:
            file.seek(start)
            raw = file.read()
        samples = numpy.frombuffer(raw[: len(raw) // frame * frame], dtype="<f4")
        return Sound(samples[::2])

    def wait_for_silence(self):
        """FM sounds can ring on for seconds after B is let go."""
        for _ in range(20):
            if not self.hear(seconds=0.25):
                return
        raise AssertionError("something keeps sounding")

    # --- files ---

    def songs(self):
        return sorted(name for name in os.listdir(self.songs_folder) if name.endswith(".fur"))
