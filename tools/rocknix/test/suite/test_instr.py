"""INSTR: what every instrument has, and the pages for FM, samples and drum kits."""

import pytest

# Every setting of an FM instrument, and its highest number. They all start at 00.
SHARED = {"ALG": "07", "FB": "07", "FMS": "07", "AMS": "03"}
OPERATORS = {
    "TL": "7F", "MUL": "0F", "DT": "06", "AR": "1F", "DR": "1F", "SL": "0F", "D2R": "1F", "RR": "0F", "RS": "03", "AM": "01",
}


def new_fm(arc):
    """An FM instrument with everything at its starting value, on INSTR."""
    arc.go("PHRASE")
    arc.press("R B,B")
    assert arc.says("NEW FM INSTRUMENT")


# --- all of them ---


def test_new_clone_and_choose(arc):
    arc.go("INSTR")
    first, name = arc.number(), arc.values("INST")[1]
    arc.find("CLONE")
    arc.press("B")
    assert arc.says("CLONED TO")
    assert arc.number() != first and arc.values("INST")[1] == name
    arc.press("L B")
    assert arc.says("NEW FM INSTRUMENT")
    # back and forth; at the ends it stays
    last = arc.number()
    arc.press("A+R")
    assert arc.number() == last
    arc.press("A+L*30")
    assert arc.number() == "00"
    arc.press("A+R A+D")
    assert arc.number() == "02"


def test_type(arc):
    """Any that the song's chips can play. Going back loses nothing."""
    new_fm(arc)
    arc.find("FM")
    before = arc.values("MUL")
    assert "F1 F2 F3" in arc.bottom()
    seen = []
    arc.press("B+L*5")  # the first one
    while arc.picked() not in seen:
        seen.append(arc.picked())
        arc.press("B+R")
    assert {"FM", "PSG", "SAMPLE"} <= set(seen)
    arc.press("B+L*5")
    for _ in range(seen.index("FM")):
        arc.press("B+R")
    assert arc.picked() == "FM" and arc.values("MUL") == before


def test_one_undo_step_each_time_b_is_held(arc):
    arc.go("INSTR")
    arc.find_value("FB")
    before = arc.value("FB")
    with arc.holding("B"):
        arc.press("L*3")
    assert arc.value("FB") != before
    arc.press("L2")
    assert arc.value("FB") == before
    arc.press("R2")
    assert arc.value("FB") != before


@pytest.mark.parametrize("steps, left", [("B+C", 1), ("A+B R*2 A", 3), ("A+B,B A", 99)])
def test_delete_letters_in_a_name(arc, steps, left):
    """One, a marked part, or all of it."""
    arc.go("INSTR")
    name = arc.title().split(maxsplit=2)[2].replace("STOP", "").strip()
    arc.press("R")
    arc.press(steps)
    after = arc.title().split(maxsplit=2)[2].replace("STOP", "").strip() if left < 99 else ""
    assert after == name[left:].strip() if left < 99 else name not in arc.title()


def test_tapping_on_empties_a_name(arc):
    """Past the end, B + C takes the last letter."""
    new_fm(arc)
    arc.press("R B+C*20")
    assert arc.values("INST")[1].startswith("--------")
    assert arc.is_running()


# --- FM ---


@pytest.mark.parametrize("labels", [["ALG", "FB", "FMS", "AMS"], ["TL", "MUL", "DT"], ["AR", "DR", "SL", "D2R"], ["RR", "RS", "AM"]])
def test_every_fm_setting_counts_from_00_up(arc, labels):
    new_fm(arc)
    highest = {**SHARED, **OPERATORS}
    for label in labels:
        arc.find_value(label)
        with arc.holding("B"):
            arc.press("U*9")
        assert arc.picked() == highest[label], label
        with arc.holding("B"):
            arc.press("D*9")
        assert arc.picked() == "00", label


def test_ssg_is_off_or_one_of_eight(arc):
    new_fm(arc)
    arc.find_value("SSG")
    assert arc.picked() == "--"
    arc.press("B+R")
    assert arc.picked() == "08"
    arc.press("B+U*3")
    assert arc.picked() == "0F"
    arc.press("B+D*3")
    assert arc.picked() == "--"


def test_every_operator_is_its_own(arc):
    """The chip keeps them in another order: 1, 3, 2, 4."""
    new_fm(arc)
    arc.find_value("MUL")
    for i in range(4):
        before = arc.values("MUL")
        arc.press("B+R")
        after = arc.values("MUL")
        assert [a != b for a, b in zip(before, after)] == [j == i for j in range(4)]
        arc.press("R")


def test_level_00_is_silent(arc):
    """TL: more is louder, although the chip counts the other way."""
    new_fm(arc)
    assert arc.hear_b()
    arc.wait_for_silence()
    arc.find_value("TL")
    assert arc.says("LEVEL: 00 IS SILENT, 7F LOUDEST")
    for _ in range(4):
        arc.press("B+D*9 R")
    assert arc.values("TL") == ["00"] * 4
    assert not arc.hear_b()


# --- samples and drum kits ---


def to_type(arc, name):
    """Changes the type of the current instrument."""
    arc.press("D L*9 B+L*5")
    for _ in range(5):
        if arc.picked() == name:
            return
        arc.press("B+R")
    raise AssertionError(f"no {name}")


def test_sample_instrument(arc):
    """It plays the first one right away, and then any other."""
    arc.press("R*5")  # F6, where the Genesis plays samples
    new_fm(arc)
    to_type(arc, "SAMPLE")
    assert arc.shows("SAMPLE  00 ")
    assert arc.hear_b()
    arc.find_value("SAMPLE MAP")
    arc.press("D B+R")
    assert arc.shows("SAMPLE  01 ")


def test_drum_kit(arc):
    """SAMPLE's KIT: one on each note, from C-4 up."""
    arc.press("R*5")
    arc.go("SAMPLE")
    names = []
    for _ in range(3):
        names.append(arc.title().split(maxsplit=2)[2].replace("STOP", "").strip())
        arc.press("A+R")
    arc.find("KIT")
    arc.press("B")
    assert arc.says("DRUM KIT IS INSTRUMENT")
    arc.go("INSTR")
    assert arc.value("SAMPLE MAP") == "ON"
    for note, name in zip(["C-4", "C#4", "D-4"], names):
        assert name in arc.line_behind(note), note
        assert arc.line_behind(note).endswith("C-4")  # at its own speed
    arc.find_value("C#4")
    assert arc.hear_b()
    arc.find_value("OCTAVE")
    arc.press("B+R")
    assert arc.shows("C-5") and arc.is_running()
