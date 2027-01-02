"""PHRASE: notes, instruments and effects."""

import pytest


def go_to_channel(arc, number):
    """F1 is 0, S1 is 6, NO is 9. The cursor goes to an empty pattern there."""
    arc.press(f"R*{number}" if number else "")
    arc.press("B+C")
    arc.go("PHRASE")


def test_note_cut_and_off(arc):
    go_to_channel(arc, 0)
    arc.press("B")
    assert arc.row(0).startswith("C-4")
    arc.press("B+R")
    assert arc.row(0).startswith("C#4")
    arc.press("B+C")
    assert arc.row(0).startswith("---")
    arc.press("B B+C,C")
    assert arc.row(0).startswith("OFF")


@pytest.mark.parametrize("channel, kind", [(0, "FM"), (6, "PSG"), (9, "PSG")])
def test_new_instrument_fits_the_channel(arc, channel, kind):
    go_to_channel(arc, channel)
    arc.press("R B,B")
    assert arc.says(f"NEW {kind} INSTRUMENT")
    assert arc.title().startswith("INSTR")


def test_b_puts_in_an_instrument_that_fits(arc):
    """An FM instrument was the last one used: a PSG channel still gets a PSG one."""
    go_to_channel(arc, 6)
    arc.press("R B,B")  # there is a PSG instrument
    psg = arc.title().split()[1]
    arc.go("PHRASE")
    arc.press("A+L*6 B")  # pick up the FM one on F1
    fm = arc.row(0).split()[1]
    arc.press("A+R*6 L D*2 B")
    assert arc.row(2).split()[1] == psg != fm


def test_transposing_a_phrase_leaves_the_rest(arc):
    go_to_channel(arc, 0)
    arc.press("B R*2 B L*2")
    volume = arc.row(0).split()[2]
    arc.press("A+B,B,B B+U")
    note, _, volume_after, *_ = arc.row(0).split()
    assert (note, volume_after) == ("C-5", volume)


# --- more effects (Joey, 2027-01-01) ---


def effect_headings(arc):
    arc.settle()
    return [word for word in arc.screen().at(2 * 8).split() if "FX" in word]


# In the demo song, F1 has four and NO has one.


@pytest.mark.parametrize("channel, count", [(9, 1), (0, 4)])
def test_add_effect_columns(arc, channel, count):
    go_to_channel(arc, channel)
    assert effect_headings(arc)[:count] == [f"FX{i + 1}" for i in range(count)]
    arc.press(f"R*{3 + 2 * count}")
    assert arc.says("B: ADD AN FX COLUMN")
    assert "+FX" in effect_headings(arc)
    arc.press("B")
    assert arc.says(f"FX{count + 1} ADDED")
    assert f"FX{count + 1}" in effect_headings(arc)


def test_at_most_eight_effects(arc):
    go_to_channel(arc, 0)
    for _ in range(9):
        arc.press("R*3 B")
    arc.press("R*5")
    assert "FX8" in effect_headings(arc) and "+FX" not in effect_headings(arc)
    assert arc.is_running()


def test_remove_an_effect_column(arc):
    go_to_channel(arc, 9)
    count = 1
    arc.press(f"R*{3 + 2 * count} B")
    # empty: right away
    arc.press("R*2 B+C")
    assert arc.says(f"FX{count + 1} REMOVED")
    # with an effect in it: asks first, and B brings it back
    arc.press("R B B R*2 B+C")
    assert arc.says("THERE ARE EFFECTS IN IT")
    assert f"FX{count + 1}" in effect_headings(arc)
    arc.press("B+C")
    assert arc.says(f"FX{count + 1} REMOVED")
    before = arc.row(0)
    arc.press("R B")
    assert len(arc.row(0)) >= len(before)
    assert f"FX{count + 1}" in effect_headings(arc)
