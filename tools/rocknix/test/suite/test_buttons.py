"""The buttons that work on every page."""

import time

import pytest

from arcd import PAGES


def note_that_lasts(arc):
    """A new song with one FM note, as long as the pattern."""
    arc.new_song("GENESIS")
    arc.add_sound()


# --- playing ---


def test_start_plays_from_the_row_on_song_and_stops(arc):
    arc.press("D*5 START")
    assert arc.is_playing()
    assert arc.screen().playing_row() == 5
    arc.press("START")
    assert not arc.is_playing()


def test_play_from_here_in_a_phrase(arc):
    """C + B, from the cursor's row."""
    arc.go("PHRASE")
    arc.press("D*10 C+B")
    arc.settle()
    assert 10 <= arc.screen().playing_row() < 20
    assert arc.cursor_row() == 10  # the cursor stays, as in GENMDDJ


def test_play_is_heard(arc):
    note_that_lasts(arc)
    arc.wait_for_silence()
    assert arc.hear("START")
    arc.press("START")
    arc.wait_for_silence()


# --- mute and solo ---


def test_mute_solo_and_all_on(arc):
    arc.press("R X")
    assert arc.channel(1) == "MUT" and arc.channel(0) != "MUT"
    arc.press("X")
    assert arc.channel(1) != "MUT"
    arc.press("Y")
    assert [arc.channel(i) == "MUT" for i in range(10)] == [i != 1 for i in range(10)]
    arc.press("Z")
    assert "MUT" not in [arc.channel(i) for i in range(10)]


def test_a_muted_channel_is_silent(arc):
    note_that_lasts(arc)
    assert arc.hear("START")
    arc.press("X")
    time.sleep(0.3)
    assert not arc.hear()
    assert arc.hear("Z")


# --- undo ---


def test_undo_and_redo(arc):
    arc.go("PHRASE")
    before = arc.row(0)
    arc.press("B+R")
    after = arc.row(0)
    assert after != before
    arc.press("L2")
    assert arc.row(0) == before
    arc.press("R2")
    assert arc.row(0) == after


def test_pages_without_undo_say_so(arc):
    """There it would take back something out of sight."""
    for page in ["PROJECT", "GROOVE", "HELP", "OPTIONS", "FILES", "SCOPE", "WAVE"]:
        arc.go(page)
        arc.press("L2")
        assert arc.says("NO UNDO ON THIS PAGE"), page


# --- holding, and other programs' buttons ---


def test_a_held_dpad_repeats(arc):
    """After 16 frames, every 4 frames: about 11 more rows in a second."""
    with arc.holding("D"):
        time.sleep(1)
    assert 8 <= arc.cursor_row() <= 14


def test_key_delay(start):
    arc = start(settings={"arcKeyDelay": 60}).wait_for_start()
    with arc.holding("D"):
        time.sleep(0.7)
    assert arc.cursor_row() == 1


@pytest.mark.parametrize("button", ["SELECT", "L1"])
def test_rocknix_shortcuts_do_nothing_here(arc, button):
    """Select and L1 are for ROCKNIX: volume, closing."""
    before = arc.row(0)
    with arc.holding(button):
        arc.press("D B+R START X")
    assert arc.cursor_row() == 0 and arc.row(0) == before
    assert not arc.is_playing() and arc.channel(0) != "MUT"


# --- moving between pages ---


def test_the_map_has_edges(arc):
    for page, steps in [("PROJECT", "C+L C+U"), ("OPTIONS", "C+R C+U"), ("FILES", "C+L C+D"), ("WAVE", "C+R C+D")]:
        arc.go(page)
        arc.press(steps)
        assert arc.title().startswith(page)


def test_going_to_other_pages_never_pastes(arc):
    """C, C pastes, but not if C was held for something else."""
    arc.press("B+A D")
    before = arc.row(1)
    arc.press("C+R C+L")
    assert arc.row(1) == before and "PASTED" not in arc.bottom()
    arc.press("C,C")
    assert arc.says("PASTED")


def test_the_cursor_comes_along(arc):
    """From a pattern's number to that pattern, and from a note to its instrument."""
    arc.press("D*4")
    arc.go("PHRASE")
    arc.press("A+D")
    arc.go("SONG")
    assert arc.cursor_row() == 5
    arc.press("U*5")
    arc.go("PHRASE")
    instrument = arc.row(0).split()[1]
    arc.go("INSTR")
    assert arc.number() == instrument


def test_no_page_changes_the_song_by_looking(arc):
    for line in PAGES:
        for page in line:
            arc.go(page)
            arc.press("D R U L")
    arc.press("F")
    assert arc.shows("KEEP WORKING") and not arc.shows("SAVE AND CLOSE", 0.3)
