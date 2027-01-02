"""PROJECT: the song's name, speed and chips."""

import pytest


def tempo(arc):
    """Beats per minute, at the top of the strip on the right."""
    arc.settle()
    return int(arc.screen().at(2 * 8, left=34 * 8)[1:])


def channels(arc):
    """The short names of all of them, from the strip on the right."""
    arc.settle()
    screen = arc.screen()
    names = [screen.at((4 + i) * 8, left=34 * 8 + 2, right=34 * 8 + 18) for i in range(18)]
    return [name for name in names if name.isalnum()]


GENESIS = ["F1", "F2", "F3", "F4", "F5", "F6", "S1", "S2", "S3", "NO"]


# --- the song ---


def test_name(arc):
    """Letter by letter. It's on SONG too."""
    arc.new_song("GENESIS")
    arc.go("PROJECT")
    arc.find_value("SONG")
    arc.press("B+U B+R B+U*2 B+R B+D")
    assert arc.value("SONG") == "AB_"
    arc.go("SONG")
    assert "AB_" in arc.title()


def test_speed_lower_is_faster(arc):
    arc.go("PROJECT")
    before, fast = int(arc.value("SPEED")), tempo(arc)
    arc.find_value("SPEED")
    arc.press("B+R")
    assert int(arc.value("SPEED")) == before + 1
    assert tempo(arc) < fast
    arc.press("B+L*9")
    assert arc.value("SPEED") == "1"  # not 0: that would stand still


def test_swing(arc):
    """A second speed for every other row, which starts out even."""
    arc.go("PROJECT")
    assert len(arc.values("SPEED")[:2]) == 2
    arc.find_value("SWING")
    arc.press("B+L")
    assert arc.value("SWING") == "OFF" and arc.values("SPEED")[1] == "SWING"
    first = arc.value("SPEED")
    assert arc.picked() == "OFF"  # the cursor stays (it used to go to TEMPO N)
    arc.press("B+R")
    assert arc.values("SPEED")[:2] == [first, first]


@pytest.mark.parametrize("label, steps, change", [
    ("TEMPO N", "B+R", 1), ("TEMPO N", "B+D", -10), ("TEMPO D", "B+U", 10), ("BEAT", "B+L", -1), ("ROWS", "B+D", -16),
])
def test_numbers(arc, label, steps, change):
    arc.go("PROJECT")
    before = int(arc.value(label))
    arc.find_value(label)
    arc.press(steps)
    assert int(arc.value(label)) == before + change


def test_rows_is_how_long_patterns_are(arc):
    arc.go("PROJECT")
    arc.find_value("ROWS")
    arc.press("B+D B+D")
    rows = int(arc.value("ROWS"))
    arc.go("PHRASE")
    arc.press("U")  # around to the last one
    assert arc.cursor_row() == rows - 1


# --- its chips ---


def chip_menu(arc, chip, *choices):
    """Opens the menu of a chip, or of ADD or REMOVE, and chooses in it."""
    arc.go("PROJECT")
    arc.find(chip)
    arc.press("B")
    arc.choose(*choices)


def test_add_a_console(arc):
    """Behind the others, so every channel stays where it is."""
    before = [arc.row(i) for i in range(4)]
    chip_menu(arc, "ADD", "GAME BOY")
    assert arc.says("ADDED: GAME BOY")
    assert channels(arc) == GENESIS + ["S1", "S2", "WA", "NO"]
    arc.go("SONG")
    assert [arc.row(i) for i in range(4)] == before


def test_remove_a_chip_asks_first(arc):
    chip_menu(arc, "REMOVE", "GENESIS PSG")
    assert arc.says("LOSE IT AND ITS NOTES? B: SURE")
    assert channels(arc) == GENESIS
    arc.press("B")
    assert arc.says("REMOVED: GENESIS PSG")
    assert channels(arc) == GENESIS[:6]


def test_moving_on_is_a_no(arc):
    chip_menu(arc, "REMOVE", "GENESIS PSG")
    arc.press("U D B")
    assert arc.says("LOSE IT AND ITS NOTES? B: SURE")  # asks again
    arc.press("A")
    assert channels(arc) == GENESIS


def test_the_last_chip_stays(arc):
    arc.new_song("GAME BOY")
    chip_menu(arc, "REMOVE")
    assert arc.says("A SONG NEEDS AT LEAST ONE CHIP")


def test_move_a_chip(arc):
    """Its patterns go with it."""
    before = arc.row(0xD).split()
    chip_menu(arc, "GENESIS PSG", "MOVE UP")
    assert arc.says("MOVED")
    assert channels(arc) == GENESIS[6:] + GENESIS[:6]
    arc.go("SONG")
    assert arc.row(0xD).split() == before[6:] + before[:6]


def test_change_a_chip(arc):
    """As many channels: the patterns stay. Fewer: asks first."""
    before = arc.row(0xD)
    chip_menu(arc, "GENESIS PSG", "CHANGE", "GAME BOY")
    assert arc.says("NOW IT'S GAME BOY")
    arc.go("SONG")
    assert arc.row(0xD) == before
    chip_menu(arc, "GENESIS FM", "CHANGE", "GENESIS PSG")
    assert arc.says("LOSE ITS LAST 2 CHANNELS? B: SURE")
    assert len(channels(arc)) == 10


def test_chip_volume_and_panning(arc):
    """The test listens on the left side only."""
    arc.go("PHRASE")
    arc.go("INSTR")
    full = arc.hear_b()
    assert full
    arc.wait_for_silence()
    # all the way to the right
    arc.go("PROJECT")
    arc.find("MIDDLE")
    arc.press("B+L")
    assert arc.shows("L5")
    arc.press("B+U*3")
    assert arc.shows("R100")
    arc.go("INSTR")
    assert not arc.hear_b()
    # back, but without any volume
    arc.go("PROJECT")
    arc.press("B+D*2 L B+D*20")
    assert arc.shows("0%") and arc.shows("MIDDLE")
    arc.go("INSTR")
    assert not arc.hear_b()
