"""Every page: the bottom line, HELP, and that it opens at all."""

import time

import pytest

from arcd import CELL, HINT_Y, PAGES, SIDE_STRIP_X


def test_every_page_opens(arc):
    for line in PAGES:
        for page in line:
            arc.go(page)
            assert arc.bottom(), page + " has nothing in its bottom line"
    assert arc.is_running()


# --- the scrolling bottom line (Joey, 2027-01-01) ---


def test_long_bottom_line_scrolls(arc):
    """Waits 5 seconds, scrolls to the end, waits 5 seconds, starts over."""
    arc.go("FILES")
    arc.press("C+B")
    arc.find_choice("RENAME")
    arc.press("B")  # a line that's only a little too long
    start = time.monotonic()
    first = arc.bottom()
    assert first.startswith("HOLD B: CHANGE") and "CANCEL" not in first
    time.sleep(4.3 - (time.monotonic() - start))
    assert arc.bottom() == first  # still waiting
    assert arc.says("UP/DOWN: CANCEL", 5)
    end = time.monotonic()
    time.sleep(4)
    assert "UP/DOWN: CANCEL" in arc.bottom()  # waiting again
    assert arc.wait_for(lambda screen: screen.at(HINT_Y) == first, 3)
    assert 4.5 < time.monotonic() - end < 6.5


def test_bottom_line_starts_over_when_it_changes(arc):
    time.sleep(6.5)
    assert not arc.bottom().startswith("HOLD B, TAP C: NEW PATTERN")  # scrolling
    arc.press("B+A")
    assert arc.says("COPIED")
    assert arc.says("HOLD B, TAP C: NEW PATTERN  B,B: CLONE", 3)


def test_short_bottom_line_stays(arc):
    with arc.holding("A"):
        arc.press("B")
        first = arc.bottom()
        assert first == "TAP B AGAIN: ALL ROWS"
        time.sleep(6)
        assert arc.bottom() == first


# --- no secret presses (Joey, 2027-01-01) ---

# Every button that does something, and where HELP has to say so.
ALL_BUTTONS = {
    "EVERY PAGE": ["D-PAD", "B", "HOLD B + D-PAD", "HOLD C + D-PAD", "START", "HOLD C, B", "X  Y  Z", "L2  R2",
                   "F (BY VOLUME)", "L1+SEL+START"],
    "SONG, PHRASE, MACRO": ["HOLD B, A", "C, C", "HOLD A, B", "HOLD A, B, B", "ONE MORE B"],
    "IN A BLOCK": ["D-PAD", "B", "HOLD B + D-PAD", "A", "C"],
    "SONG": ["B, B", "HOLD B, C", "HOLD A, START", "HOLD C, START", "B PAST THE END", "HOLD A + D-PAD"],
    "PHRASE": ["HOLD B, C", "HOLD B, C, C", "B, B ON IN", "B ON +FX", "HOLD B, C ON +", "HOLD A + D-PAD"],
    "INSTR": ["B", "HOLD A + D-PAD"],
    "MACRO": ["B", "B, B", "HOLD B, C", "A + LEFT/RIGHT", "A + UP/DOWN"],
    "NAMES": ["B + LEFT/RIGHT", "B + UP/DOWN", "HOLD B, C", "HOLD A, B", "HOLD A, B, B", "A WHEN MARKED", "C WHEN MARKED"],
    "SAMPLE": ["B ON A TOOL", "LEFT/RIGHT", "A + LEFT/RIGHT", "B", "START", "C", "HOLD A + D-PAD"],
    "WAVE": ["HOLD B + D-PAD", "HOLD B, C", "HOLD A + D-PAD"],
    "GROOVE": ["B", "B, B", "HOLD B, C"],
    "FILES": ["B", "HOLD C, B", "A + UP/DOWN"],
    "SCOPE": ["D-PAD"],
    "HELP": ["A + LEFT/RIGHT", "A + UP/DOWN", "B ON AN EFFECT"],
    "MENUS": ["UP/DOWN", "B", "A"],
    "OPTIONS > OTHER": ["UP/DOWN", "LEFT/RIGHT", "A"],
}


def read_help(arc):
    """HELP's list of buttons, from top to bottom: {heading: [buttons]}"""

    def read_page():
        """The buttons and what they do, line by line."""
        arc.settle()
        screen = arc.screen()
        rows = [y * CELL for y in range(3, 28)]
        return [(screen.at(y, 15 * CELL), screen.at(y, SIDE_STRIP_X)) for y in rows]

    lines = page = read_page()
    while True:
        arc.press("A+D")  # 16 lines further, or fewer at the end
        next_page = read_page()
        if next_page == page:
            break
        moved = next(i for i in range(1, 26) if next_page[:-i] == page[i:])
        lines = lines + next_page[-moved:]
        page = next_page

    found, heading = {}, None
    for button, whole_line in lines:
        if whole_line in ALL_BUTTONS:
            heading = whole_line
            found[heading] = []
        elif heading and button:
            found[heading].append(button)
    return found


def test_help_lists_every_button(arc):
    arc.go("HELP")
    arc.press("A+R")
    found = read_help(arc)
    for heading, buttons in ALL_BUTTONS.items():
        missing = set(buttons) - set(found.get(heading, []))
        assert not missing, f"not in HELP under {heading}"


@pytest.mark.long
def test_bottom_line_tells_every_button(arc):
    """Reads one whole round of a long bottom line: PHRASE's, on a note."""
    arc.go("PHRASE")
    whole = arc.read_bottom_line()
    for button in ["HOLD B: PITCH", "HOLD B, TAP C: CUT", "HOLD A + D-PAD: CHANNEL", "MARK A BLOCK", "HOLD B, TAP A: COPY",
                   "C,C: PASTE", "HOLD C + D-PAD: OTHER PAGES", "START: PLAY", "PLAY FROM HERE", "X: MUTE", "Y: SOLO",
                   "Z: ALL ON", "L2: UNDO", "R2: REDO", "F, BY THE VOLUME"]:
        assert button in whole, button


# --- Furnace itself ---


def test_without_our_setting_it_is_ordinary_furnace(start):
    """arcTracker off: none of our pages, and the buttons do nothing of ours."""
    arc = start(settings={"arcTracker": "false"})
    time.sleep(6)
    arc.press("C+R B")
    assert arc.is_running()
    assert not arc.shows("PHRASE", 0.5) and not arc.shows("HOLD B", 0.5)


def test_with_our_pages_off_it_is_the_normal_furnace(start):
    """The setting arcTracker, which is off unless someone turns it on."""
    arc = start(settings={"arcTracker": "false"})
    assert not arc.shows("SONG 00", 3)
    arc.press("F C+R START")
    assert not arc.shows("CLOSE FURNACE?", 0.5) and not arc.shows("PHRASE", 0.5)
    assert arc.is_running()
