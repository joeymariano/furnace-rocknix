"""OPTIONS: how the ARC-D works, not the song."""

import os
import stat
import time

import pytest


def option(arc, label, steps):
    """Changes one, and returns what it is then."""
    arc.go("OPTIONS")
    arc.find_value(label)
    arc.press(steps)
    return arc.value(label)


def test_colors(arc):
    """Another palette changes the picture, and going back brings back the same one."""
    arc.go("OPTIONS")
    arc.settle()
    before = arc.screen().dots
    arc.press("B+R")
    arc.settle()
    assert (arc.screen().dots != before).mean() > 0.5
    arc.press("B+L")
    assert arc.value("COLORS") == "DRACULA"


def test_listen(arc):
    """Off: putting in a note is silent. INSTR still plays: there, that's what B is for."""
    arc.go("PHRASE")
    assert arc.hear_b()
    arc.wait_for_silence()
    assert option(arc, "LISTEN", "B+L") == "OFF"
    arc.go("PHRASE")
    assert not arc.hear_b()
    arc.go("INSTR")
    assert arc.hear_b()


def test_both_fm_chips_sound(arc):
    names = set()
    for steps in ["B+R", "B+L"]:
        names.add(option(arc, "FM CHIP", steps))
        arc.go("INSTR")
        assert arc.hear_b()
        arc.wait_for_silence()
    assert names == {"YMFM", "NUKED"}


def test_sound_log(arc):
    """A line every second while something happens, and none when it's off."""
    log = os.path.dirname(arc.settings_file) + "/watch.csv"
    arc.press("START")
    time.sleep(2.5)
    lines = open(log).read().splitlines()
    assert lines[0].startswith("time,page,buttons") and ",SONG," in lines[-1]
    assert option(arc, "SOUND LOG", "B+L") == "OFF"
    time.sleep(0.2)
    length = os.path.getsize(log)
    time.sleep(1.5)
    assert os.path.getsize(log) == length


def test_panic(arc):
    arc.go("OPTIONS")
    arc.find("PANIC")
    arc.press("B")
    assert arc.says("ALL QUIET")


# --- where the sound goes: sound-output.sh does it, here a pretend one ---

PRETEND_OUTPUT = """#!/bin/sh
cd "$(dirname "$0")"
echo "$*" >> asked
case "$1" in
  use) [ "$2" != off ] && echo "$2" > output ;;
  quality) echo "$2" > quality ;;
  outputs)
    for i in speaker buds off; do printf '%s\\t%s\\t%d\\n' $i $i $([ "$(cat output)" = $i ] && echo 1 || echo 0); done ;;
  qualities)
    [ "$(cat output)" = buds ] || exit 0
    for i in sbc aac; do printf '%s\\t%s\\t%d\\n' $i $i $([ "$(cat quality)" = $i ] && echo 1 || echo 0); done ;;
esac
"""


@pytest.fixture
def arc_with_earbuds(start, tmp_path):
    """An ARC-D with a speaker, earbuds, and another pair that's switched off."""
    script = tmp_path / "sound-output.sh"
    script.write_text(PRETEND_OUTPUT)
    script.chmod(script.stat().st_mode | stat.S_IXUSR)
    (tmp_path / "output").write_text("speaker\n")
    (tmp_path / "quality").write_text("sbc\n")
    arc = start(environment={"FURNACE_SOUND_OUTPUT": str(script)}).wait_for_start()
    arc.go("OPTIONS")
    assert arc.shows("SPEAKER")
    return arc


def test_output_and_quality(arc_with_earbuds, tmp_path):
    arc = arc_with_earbuds
    assert arc.value("BT QUALITY") == "--"  # not for the speaker
    arc.find_value("OUTPUT")
    arc.press("B+R")
    assert arc.shows("BUDS") and arc.shows("SBC")
    arc.find_value("BT QUALITY")
    arc.press("B+R")
    assert arc.shows("AAC")
    assert (tmp_path / "output").read_text() == "buds\n"
    assert (tmp_path / "quality").read_text() == "aac\n"


def test_earbuds_that_are_off(arc_with_earbuds):
    arc = arc_with_earbuds
    arc.find_value("OUTPUT")
    arc.press("B+R")
    assert arc.shows("BUDS")
    arc.press("B+R")
    assert arc.says("COULD NOT CONNECT: ARE THEY ON?", 4)
    assert arc.value("OUTPUT") == "BUDS"


def test_no_outputs_to_choose_elsewhere(arc):
    """Without the script, as on a computer."""
    arc.go("OPTIONS")
    assert not arc.shows("OUTPUT", 0.5)


# --- OTHER ---


@pytest.mark.parametrize("view, words", [
    ("LEVELS", ["F1", "NO"]), ("REGISTERS", ["000"]), ("MEMORY", ["SAMPLES"]),
    ("STATS", ["BUFFER", "INSTRUMENTS", "SONG ROWS"]), ("MESSAGES", []),
])
def test_other(arc, view, words):
    """Each opens, plays with Start, scrolls, and A goes back: to the list, then to OPTIONS."""
    arc.go("OPTIONS")
    arc.find("OTHER")
    arc.press("B")
    arc.choose(view)
    assert arc.title().startswith(view)
    for word in words:
        assert arc.shows(word), word
    arc.press("START D R U L")
    assert arc.is_playing()
    arc.press("START A")
    assert arc.title().startswith("OPTIONS") and arc.shows("BACK")
    arc.press("A")
    assert arc.says("LEVELS, REGISTERS, STATS")


def test_messages_has_some(arc):
    arc.go("OPTIONS")
    arc.find("OTHER")
    arc.press("B")
    arc.choose("MESSAGES")
    arc.settle()
    assert len(arc.screen().lines()) > 5
