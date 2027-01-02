"""A new song for each console: the right instruments, and every channel sounds."""

import pytest


def new_instruments(arc, channels):
    """One per channel. Returns what they're called, and what they sound like."""
    arc.go("PHRASE")
    kinds, heard = [], []
    for _ in range(channels):
        arc.press("R B,B")
        assert arc.title().startswith("INSTR")
        kinds.append(arc.bottom().removeprefix("NEW ").split(" INSTRUMENT")[0])
        arc.go("PHRASE")
        arc.press("L")
        heard.append(bool(arc.hear_b()))
        arc.wait_for_silence()
        arc.press("A+R")
    return kinds, heard


@pytest.mark.long
def test_genesis(arc):
    arc.new_song("GENESIS")
    kinds, heard = new_instruments(arc, 10)
    assert kinds == ["FM"] * 6 + ["PSG"] * 4
    assert all(heard), heard


def test_game_boy(arc):
    arc.new_song("GAME BOY")
    arc.go("WAVE")
    arc.press("B")
    arc.go("SONG")
    kinds, heard = new_instruments(arc, 4)
    assert kinds == ["GAME BOY"] * 4
    assert all(heard), heard


def test_nes(arc):
    """Its sample channel gets an instrument that plays notes, not 16 speeds."""
    arc.new_song("NES")
    kinds, heard = new_instruments(arc, 5)
    assert kinds[:4] == ["NES"] * 4 and kinds[4] == "SAMPLE"
    assert all(heard[:4]), heard  # without samples, the last one has nothing to play


def test_virtual_boy(arc):
    arc.new_song("VIRTUAL BOY")
    arc.go("WAVE")
    arc.press("B")
    arc.go("SONG")
    kinds, heard = new_instruments(arc, 6)
    assert kinds == ["VIRTUAL BOY"] * 6
    assert all(heard), heard


def test_game_boy_envelope(arc):
    """FADE: NONE, then 1 slowest to 7 fastest."""
    arc.new_song("GAME BOY")
    arc.go("PHRASE")
    arc.press("R B,B")
    arc.find_value("FADE")
    arc.press("B+L*9")
    assert arc.value("FADE") == "NONE"
    lengths = {}
    for speed, steps in [("1", "B+R"), ("7", "B+R*9")]:
        arc.press(steps)
        assert arc.value("FADE") == speed
        lengths[speed] = arc.hear_b(seconds=1.9).seconds
        arc.wait_for_silence()
    assert lengths["7"] < lengths["1"]
    # the volume can come from MACRO instead
    arc.find_value("VOLUME BY")
    arc.press("B+R")
    assert arc.value("VOLUME BY") == "MACRO" and not arc.shows("FADE", 0.3)
