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
    arc.find_value("SPEED")      the same for the value behind a label
    arc.value("SPEED")           what that value is now
    arc.files("SAVE")            go to FILES and do that in its menu
    arc.channel(0)               what the strip on the right says about the first channel
    with arc.holding("B"): ...   keep a button down
    arc.hear("L")                press something and listen: .loud, .seconds, .bright
    arc.hear_b()                 hold B and listen
    arc.number()                 the number in the title: of the pattern, instrument, sample...
    arc.new_song("NES")          an empty song for that console
    arc.add_sound()              a new instrument for the channel, and a note that plays it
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
BUTTONS = {
    "A": 0, "B": 1, "X": 2, "Y": 3, "SELECT": 4, "START": 6, "Z": 7, "C": 8, "L1": 9,
    "U": 11, "D": 12, "L": 13, "R": 14,
}
TRIGGERS = {"L2": 4, "R2": 5}
KEYS = {"F": 0x4000003A}  # the button by the volume: for programs, it's F1 on a keyboard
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
FRAME = 0.02  # seconds; a little more than one screen update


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
_ALL_ON = numpy.uint64(2**64 - 1)  # 8x8 dots of one color: no character looks like that


class Screen:
    """The words on one picture of the screen."""

    def __init__(self, dots):
        self.dots = dots
        self.cells = {}  # (y, x): character
        self.colors = {}  # (y, x): the name of its color
        self.on_cursor = {}  # like cells, for what's under the cursor
        for name, color in COLORS.items():
            for y, x, letter in self._find(dots, color):
                self.cells[y, x] = letter
                self.colors[y, x] = name
                # the cursor is a pink block with dark letters, one dot larger than they are
                if color == COLORS["back"]:
                    block = dots[max(0, y - 1) : y + CELL, max(0, x - 1) : x + CELL]
                    edge = numpy.concatenate((block[0], block[:, 0]))
                    if (edge == COLORS["pink"]).all() and len(numpy.unique(block)) == 2:
                        self.on_cursor[y, x] = letter

    @staticmethod
    def _find(dots, color):
        """Every spot where the dots of one color are exactly a character."""
        is_on = (dots == color).astype(numpy.uint8)
        if not is_on.any():
            return
        # 8 dots to the right as one byte, then 8 of those below each other as one number
        line = sum(is_on[:, i : WIDTH - 7 + i] << (7 - i) for i in range(8)).astype(numpy.uint8)
        below = numpy.stack([line[i : HEIGHT - 7 + i] for i in range(8)], axis=-1)
        whole = below.view(">u8")[..., 0].astype(numpy.uint64)
        # most spots are empty or full: leaving those out first is a lot faster
        ys, xs = numpy.nonzero((whole != 0) & (whole != _ALL_ON))
        spots = whole[ys, xs]
        is_known = numpy.isin(spots, _KNOWN)
        for y, x, spot in zip(ys[is_known], xs[is_known], spots[is_known]):
            yield int(y), int(x), FONT[int(spot)]

    @staticmethod
    def _join(cells):
        """Characters as lines of text. What's printed together is 8 dots apart."""
        lines = {}
        for (y, x), letter in cells.items():
            line = lines.setdefault((y, x % CELL), [" "] * (WIDTH // CELL))
            line[x // CELL] = letter
        return {where: "".join(line).rstrip() for where, line in sorted(lines.items())}

    def lines(self):
        """Every line with something on it, from top to bottom."""
        return [text for text in self._join(self.cells).values() if text.strip()]

    def at(self, y, right=WIDTH, left=0):
        """The text on a line, or a part of it. Pieces that are a few dots apart are joined."""
        found = sorted((x, letter) for (cell_y, x), letter in self.cells.items() if cell_y == y and left <= x < right)
        text, end = "", 0
        for x, letter in found:
            text += " " * max(0, round((x - end) / CELL)) + letter
            end = x + CELL
        return text.strip()

    def place_of(self, text):
        """Where a word starts: (y, x) in dots. A whole word if there is one, or else a part."""
        for pattern in (r"(?<!\S)" + re.escape(text) + r"(?!\S)", re.escape(text)):
            for (y, x), line in self._join(self.cells).items():
                found = re.search(pattern, line)
                if found:
                    return y, x + found.start() * CELL
        raise AssertionError(f"{text} isn't on the screen")

    def place_behind(self, label):
        """Where the value behind a label starts."""
        y, x = self.place_of(label)
        end = x + len(label) * CELL
        return y, min(x for cell_y, x in self.cells if cell_y == y and x >= end)

    def color_of(self, text):
        """The name of a word's color."""
        return self.colors[self.place_of(text)]

    def playing_row(self):
        """The line with the small green arrow on SONG and PHRASE, from 0. None without one."""
        green = self.dots[:, :SIDE_STRIP_X] == COLORS["green"]
        for number in range((HINT_Y - LIST_TOP * CELL) // CELL):
            y = (LIST_TOP + number) * CELL
            # it points to the right: 7 dots high, then 5
            whole = green[y : y + 7].all(axis=0)
            if (whole[:-1] & ~green[y, 1:] & green[y + 1, 1:]).any():
                return number
        return None

    def cursors(self):
        """What the cursor is on. With a menu over the page, both have one. So has the page map
        in the corner: that doesn't count."""
        return [text.strip() for text in self._join(self._cursor_on_page()).values()]

    def _cursor_on_page(self):
        """What's under the cursor, without the page map in the corner."""
        return {(y, x): letter for (y, x), letter in self.on_cursor.items() if x < SIDE_STRIP_X}

    def cursor_place(self):
        """Where the cursor is: (y, x) in dots."""
        return min(self._cursor_on_page())

    def picked(self):
        """What the cursor is on, as one text."""
        return " ".join(self.cursors())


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
        """Whether there was any sound."""
        return self.seconds > 0

    def __repr__(self):
        return f"Sound(loud {self.loud:.3f}, {self.seconds:.2f} s, bright {self.bright:.0f})"


# --- the ARC-D ------------------------------------------------------------------------


class Arc:
    """One running Furnace, with a home folder of its own. Nothing in it is anyone's."""

    def __init__(self, folder, screen, open_song=None, settings=(), environment=()):
        self.folder = str(folder)
        self.songs_folder = self.folder + "/songs"
        os.makedirs(self.songs_folder, exist_ok=True)
        self.screen_number, self.framebuffer = screen
        self.settings_file = self.folder + "/.config/furnace/furnace.cfg"
        self._pipe = self.folder + "/pad"
        self._sound_file = self.folder + "/sound.raw"
        self._environment = dict(
            os.environ, HOME=self.folder, DISPLAY=self.screen_number, LIBGL_ALWAYS_SOFTWARE="1",
            LD_PRELOAD=PAD_LIBRARY, PRETEND_PAD=self._pipe,
            SDL_AUDIODRIVER="disk", SDL_DISKAUDIOFILE=self._sound_file,
        )
        self._environment.update(environment)
        self._write_settings(settings)
        os.mkfifo(self._pipe)
        self.run(open_song)

    def run(self, open_song=None):
        """Starts Furnace, also for a second time, with the settings it left behind."""
        self._last_tap = (None, 0.0)
        self._sent = 0
        # what pretend_pad.c counts: presses, frames at the last press, frames
        self._progress = numpy.memmap(self._pipe + ".progress", dtype=numpy.int32, mode="w+", shape=3)
        command = [PROGRAM] + ([open_song] if open_song else [])
        self._log = open(self.folder + "/log", "w")
        self._program = subprocess.Popen(command, env=self._environment, stdout=self._log, stderr=self._log)
        self._pad = open(self._pipe, "w")
        return self

    def wait_for_start(self):
        """Until SONG is on the screen."""
        assert self.wait_for(lambda screen: screen.at(TITLE_Y).startswith("SONG"), 20), "Furnace didn't start"
        return self

    def _write_settings(self, extra):
        """What the ARC-D has in its furnace.cfg, as far as the tests need it."""
        settings = dict(
            arcTracker="true", tutIntroPlayed="true", tutProtoWelcome2="true", alwaysPlayIntro=0,
            lastWindowWidth=640, lastWindowHeight=480, lastWindowX=0, lastWindowY=0,
            audioEngine=0, audioRate=48000, audioBufSize=1024,
            lastDir=self.songs_folder, lastDirSong=self.songs_folder,
        )
        settings.update(extra)
        os.makedirs(os.path.dirname(self.settings_file), exist_ok=True)
        with open(self.settings_file, "w") as file:
            file.writelines(f"{name}={value}\n" for name, value in settings.items())

    def setting(self, name):
        """As it is in furnace.cfg now, or None."""
        lines = open(self.settings_file).read().splitlines()
        return next((line.split("=", 1)[1] for line in lines if line.startswith(name + "=")), None)

    def close(self):
        """Pulls the plug."""
        with contextlib.suppress(BrokenPipeError):
            self._pad.close()
        self._program.kill()
        self._program.wait()
        self._log.close()
        if os.path.exists(self._sound_file):
            os.remove(self._sound_file)  # large

    def is_running(self):
        """Whether Furnace is still there."""
        return self._program.poll() is None

    def has_closed(self, seconds=5):
        """Whether Furnace closed by itself, without crashing."""
        try:
            return self._program.wait(seconds) == 0
        except subprocess.TimeoutExpired:
            return False

    # --- buttons ---

    def _send(self, name, is_down):
        """Presses a button or lets it go, and waits until Furnace has seen it."""
        if name in TRIGGERS:
            line = f"a {TRIGGERS[name]} {32767 if is_down else 0}\n"
        elif name in KEYS:
            line = f"k {KEYS[name]} {int(is_down)}\n"
        else:
            line = f"{'d' if is_down else 'u'} {BUTTONS[name]}\n"
        with contextlib.suppress(BrokenPipeError):  # this press just closed Furnace
            self._pad.write(line)
            self._pad.flush()
        self._sent += 1
        self._wait_for_frames(2)  # the first one may have begun before the press

    def _wait_for_frames(self, count, seconds=1.0):
        """Until that many were drawn since the last press. On a busy computer that takes longer."""
        end = time.monotonic() + seconds
        while time.monotonic() < end and self.is_running():
            presses, press_frame, frames = (int(number) for number in self._progress)
            if presses >= self._sent and frames >= press_frame + count:
                return
            time.sleep(0.002)

    def _tap(self, name):
        """Presses a button and lets it go."""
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
                first = held[0] if held else taps.split(",")[0]
                if last == first and last in "BC":
                    time.sleep(max(0.0, DOUBLE_TAP - (time.monotonic() - when)))
                for name in held:
                    self._send(name, True)
                for name in taps.split(","):
                    self._tap(name)
                for name in reversed(held):
                    self._send(name, False)

    @contextlib.contextmanager
    def holding(self, name):
        """Keeps a button down for everything inside the with."""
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
        self._wait_for_frames(4)

    def says(self, text, seconds=2.0):
        """Whether the bottom line says this, or will soon."""
        return self.wait_for(lambda screen: text in screen.at(HINT_Y), seconds)

    def shows(self, text, seconds=2.0):
        """Whether this is anywhere on the screen, or will be soon."""
        return self.wait_for(lambda screen: any(text in line for line in screen.lines()), seconds)

    def bottom(self):
        """The bottom line."""
        self.settle()
        return self.screen().at(HINT_Y)

    def title(self):
        """The top line."""
        self.settle()
        return self.screen().at(TITLE_Y)

    def number(self):
        """The one in the title: of the pattern, instrument or sample, or the level on WAVE."""
        return self.title().split()[1]

    def row(self, number):
        """What's in a numbered row, without its number. Only for lists that don't scroll."""
        self.settle()
        return self.screen().at((LIST_TOP + number) * CELL, SIDE_STRIP_X)[2:].strip()

    def picked(self):
        """What the cursor is on."""
        self.settle()
        return self.screen().picked()

    def cursor_row(self):
        """The number in front of the cursor's row, on pages that have them."""
        self.settle()
        screen = self.screen()
        return int(screen.at(screen.cursor_place()[0], 3 * CELL), 16)

    def value(self, label):
        """What's behind a label, up to the next gap."""
        return re.split(r"\s{2,}", self.line_behind(label))[0]

    def values(self, label):
        """All of them, for a row with one per operator."""
        return self.line_behind(label).split()

    def line_behind(self, label):
        """Everything to the right of a label."""
        self.settle()
        screen = self.screen()
        y, x = screen.place_behind(label)
        return screen.at(y, SIDE_STRIP_X, left=x)

    def channel(self, number):
        """The note that plays there, --- or MUT, in the strip on the right."""
        self.settle()
        return self.screen().at((LIST_TOP + number) * CELL, left=SIDE_STRIP_X + 21)

    def is_playing(self):
        """Whether the song plays, from the top line."""
        return "PLAY" in self.title()

    def find(self, text):
        """Moves the cursor to a word on a page made of fields: first to its line, then along it."""
        self._move_to(text, lambda screen: screen.place_of(text))

    def find_value(self, label):
        """Moves the cursor to the value behind a label."""
        self._move_to(label, lambda screen: screen.place_behind(label))

    def _move_to(self, name, place):
        """Presses the D-pad until the cursor is at a place on the screen."""
        for _ in range(40):
            self.settle()
            screen = self.screen()
            if not screen.cursors():
                self.press("U")  # on a bar of WAVE, which isn't text
                continue
            to_y, to_x = place(screen)
            y, x = screen.cursor_place()
            if (y, x) == (to_y, to_x):
                return
            if y != to_y:
                self.press("D" if to_y > y else "U")
            else:
                self.press("R" if to_x > x else "L")
        raise AssertionError(f"couldn't get to {name}")

    def find_choice(self, text):
        """The same in a menu: down to its end, then back up."""
        for direction in "DU":
            before = None
            while True:
                self.settle()
                now = self.screen().cursors()
                if text in now:
                    return
                if now == before:
                    break  # the end
                before = now
                self.press(direction)
        raise AssertionError(f"couldn't get to {text}")

    def choose(self, *choices):
        """Presses B on a line of a menu. With more, on one of the next menu too, and so on."""
        for choice in choices:
            self.find_choice(choice)
            self.press("B")

    def files(self, *choices):
        """FILES, and then that in its menu."""
        if not self.title().startswith("FILES"):
            self.go("FILES")
        self.press("C+B")
        self.choose(*choices)

    def new_song(self, console):
        """An empty song for a console, on SONG."""
        self.files("NEW", console)
        assert self.says(f"NEW SONG: {console}")
        self.go("SONG")

    def add_sound(self):
        """In an empty pattern. Ends on PHRASE, on the note."""
        self.go("PHRASE")
        self.press("R B,B")  # makes the instrument, and goes there
        self.go("PHRASE")
        self.press("L B")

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
        frame = 8  # bytes: left and right
        start = os.path.getsize(self._sound_file) // frame * frame
        self.press(steps)
        time.sleep(seconds)
        with open(self._sound_file, "rb") as file:
            file.seek(start)
            raw = file.read()
        samples = numpy.frombuffer(raw[: len(raw) // frame * frame], dtype="<f4")
        return Sound(samples[::2])

    def hear_b(self, seconds=0.4):
        """Listens while B is down: that plays what the cursor is on."""
        with self.holding("B"):
            return self.hear(seconds=seconds)

    def wait_for_silence(self):
        """FM sounds can ring on for seconds after B is let go."""
        for _ in range(20):
            if not self.hear(seconds=0.25):
                return
        raise AssertionError("something keeps sounding")

    # --- files ---

    def songs(self):
        """The names of the songs in the folder."""
        return sorted(name for name in os.listdir(self.songs_folder) if name.endswith(".fur"))
