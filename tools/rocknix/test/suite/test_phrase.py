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
    psg = arc.number()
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
    """The FX columns, from the line above the rows."""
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


def test_the_first_effect_column_stays(arc):
    go_to_channel(arc, 9)
    arc.press("R*5 B+C")
    assert arc.says("THE FIRST ONE STAYS")
    assert "FX1" in effect_headings(arc)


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


# --- moving ---


def test_around_the_end_and_the_next_channel(arc):
    arc.go("PHRASE")
    arc.press("U")
    last = arc.cursor_row()
    assert last > 30
    arc.press("D")
    assert arc.cursor_row() == 0
    arc.press("D*6 A+R")
    assert "FM 2" in arc.title() and arc.cursor_row() == 6
    arc.press("A+L*3")
    assert "FM 1" in arc.title()


def test_the_next_pattern_of_the_song(arc):
    arc.go("PHRASE")
    first = arc.number()
    arc.press("A+D")
    assert arc.number() != first
    arc.press("A+U")
    assert arc.number() == first


# --- putting in and changing ---


def test_b_repeats_the_last_value(arc):
    go_to_channel(arc, 0)
    arc.press("B B+R*2 B+U")  # D-5
    arc.press("D*3 B")
    assert arc.row(3).split()[:2] == arc.row(0).split()[:2]
    assert arc.row(3).startswith("D-5")


def test_notes_stop_at_the_highest_octave(arc):
    """One more would end up on another note."""
    go_to_channel(arc, 0)
    arc.press("B B+R*5 B+U*9")
    assert arc.row(0)[:2] == "F-"
    highest = arc.row(0)
    arc.press("B+U")
    assert arc.row(0) == highest


@pytest.mark.parametrize("channel, loudest", [(0, "7F"), (9, "0F")])
def test_volume_starts_full_and_stays_in_range(arc, channel, loudest):
    go_to_channel(arc, channel)
    arc.press("R*2 B")
    assert arc.row(0).split()[2] == loudest
    arc.press("B+R")
    assert arc.row(0).split()[2] == loudest
    arc.press("B+L")
    assert int(arc.row(0).split()[2], 16) == int(loudest, 16) - 1
    arc.press("B+D*9")
    assert arc.row(0).split()[2] == "00"


@pytest.mark.parametrize("channel", [0, 9])
def test_effects_that_do_nothing_are_skipped(arc, channel):
    go_to_channel(arc, channel)
    arc.press("R*3 B")
    numbers = []
    for _ in range(4):
        for steps in ["B+R"] * 3 + ["B+U"]:
            arc.press(steps)
            numbers.append(arc.picked())
            assert "INVALID" not in arc.bottom(), numbers[-1]
    assert numbers == sorted(set(numbers))


def test_only_instruments_for_this_channel(arc):
    """There are FM and PSG ones in the song. On NO, B + D-pad only goes to PSG ones."""
    go_to_channel(arc, 9)
    arc.press("R B")
    arc.press("B+L*9")
    assert arc.says("NO MORE THAT FIT THIS CHANNEL")
    for _ in range(6):
        arc.go("INSTR")
        assert not arc.shows("OP1", 0.1)  # only FM has operators
        arc.go("PHRASE")
        arc.press("B+R")


def test_note_is_heard_until_b_is_let_go(arc):
    go_to_channel(arc, 6)
    with arc.holding("B"):
        assert arc.hear(seconds=0.4)
    arc.wait_for_silence()


# --- copying and blocks ---


def test_copy_and_paste_one(arc):
    arc.go("PHRASE")
    note = arc.picked()
    arc.press("B+A D*2 C,C")
    assert arc.says("PASTED")
    assert arc.picked() == note
    assert arc.cursor_row() == 2


def test_copy_and_paste_rows(arc):
    """Into another channel too."""
    arc.go("PHRASE")
    arc.press("A+B,B B")  # all notes
    assert arc.says("COPIED")
    notes = [arc.row(i).split()[0] for i in range(20)]
    arc.go("SONG")
    arc.press("A+R B+C")
    arc.go("PHRASE")
    arc.press("C,C")
    assert [arc.row(i).split()[0] for i in range(20)] == notes


def test_cut_a_block_and_undo(arc):
    arc.go("PHRASE")
    before = [arc.row(i) for i in range(8)]
    arc.press("A+B R*2 D*6 A")
    assert arc.says("CUT")
    for i in range(7):
        assert arc.row(i).split()[:3] == ["---", "--", "--"]
        assert arc.row(i).split()[3:] == before[i].split()[3:]  # the effects weren't marked
    arc.press("L2")
    assert [arc.row(i) for i in range(8)] == before


def test_off_stays_off_when_transposing(arc):
    arc.go("PHRASE")
    notes = [arc.row(i).split()[0] for i in range(20)]
    assert "OFF" in notes
    arc.press("A+B,B B+R")
    after = [arc.row(i).split()[0] for i in range(20)]
    for old, new in zip(notes, after):
        assert (new == old) == (old in ("OFF", "---")), (old, new)


def test_a_block_without_numbers(arc):
    go_to_channel(arc, 0)
    arc.press("A+B D B+R")
    assert arc.says("NOTHING TO CHANGE IN THIS COLUMN")
