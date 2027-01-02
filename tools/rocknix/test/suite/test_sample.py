"""SAMPLE: recorded sounds. A tool first, then its start and end in the waveform."""

import pytest

from arcd import COLORS


def length(arc):
    """How long the sample is: END, in the line below the waveform."""
    arc.settle()
    line = next(i for i in arc.screen().lines() if "START" in i and "END" in i)
    return int(line.split("END")[1].split()[0])


def pick(arc, tool):
    """Starts a tool: it asks for its start and end next."""
    arc.go("SAMPLE")
    arc.find(tool)
    arc.press("B")


def test_back_out_at_any_point(arc):
    pick(arc, "TRIM")
    before = length(arc)
    assert arc.says("LEFT/RIGHT: START")
    arc.press("A+R*4 C")
    assert arc.says("KEEP ONLY A PART")
    arc.press("B A+R*4 B")
    assert arc.says("LEFT/RIGHT: END")
    arc.press("C")
    assert arc.says("KEEP ONLY A PART")
    assert length(arc) == before


def test_trim_keeps_the_part(arc):
    """A quarter off the start and a quarter off the end leaves half."""
    pick(arc, "TRIM")
    before = length(arc)
    arc.press("A+R*4 B A+L*4 B")
    assert arc.says("DONE")
    assert abs(length(arc) - before / 2) <= 2
    arc.press("L2")
    assert length(arc) == before


def test_trim_needs_a_part(arc):
    pick(arc, "TRIM")
    before = length(arc)
    arc.press("B B")
    assert arc.says("THAT'S ALL OF IT")
    assert length(arc) == before


def test_whole_sample_in_three_taps(arc):
    pick(arc, "REVERSE")
    arc.press("B B")
    assert arc.says("DONE")


def test_start_plays_the_part(arc):
    """Held while setting the end: half of it is over sooner than all of it."""
    arc.go("SAMPLE")
    arc.find_value("RATE")
    arc.press("B+D*24")  # slow, so that it's long enough to measure
    pick(arc, "LOUDER")
    arc.press("B")
    with arc.holding("START"):
        whole = arc.hear(seconds=0.8)
    arc.press("A+L*8")
    with arc.holding("START"):
        part = arc.hear(seconds=0.8)
    assert 0 < part.seconds < whole.seconds


# --- what every tool does ---


def waveform(arc):
    """The dots of its picture."""
    arc.settle()
    return arc.screen().dots[6 * 8 : 19 * 8]


def loudness(arc):
    """How loud the start and the end of the sample are, from its picture: how tall it is there."""
    picture = waveform(arc)
    drawn = (picture == COLORS["green"]) | (picture == COLORS["dim"])
    return {"start": int(drawn[:, 10:60].sum()), "end": int(drawn[:, 200:250].sum())}


@pytest.mark.parametrize("tool, quieter", [("FADE IN", "start"), ("FADE OUT", "end")])
def test_fade(arc, tool, quieter):
    arc.go("SAMPLE")
    before = loudness(arc)
    arc.find(tool)
    arc.press("B B B")
    assert arc.says("DONE")
    assert loudness(arc)[quieter] < before[quieter]
    arc.press("L2")
    assert loudness(arc) == before


def test_reverse_twice_is_the_same(arc):
    arc.go("SAMPLE")
    before = waveform(arc)
    arc.find("REVERSE")
    arc.press("B B B")
    assert (waveform(arc) != before).any()
    arc.press("B B B")
    assert (waveform(arc) == before).all()


# --- the sample itself ---


def test_listen(arc):
    arc.go("SAMPLE")
    assert arc.hear_b()


def test_clone_and_delete(arc):
    arc.go("SAMPLE")
    name = arc.values("SMP")[1]
    arc.find("CLONE")
    arc.press("B")
    assert arc.says("CLONED TO")
    copy = arc.value("SMP").split()[0]
    assert copy != "00" and arc.values("SMP")[1] == name
    arc.find("DELETE")
    arc.press("B")
    assert arc.says("DELETE THIS SAMPLE? B: SURE")
    assert arc.values("SMP")[0] == copy
    arc.press("B")
    assert arc.says("DELETED")
    assert arc.values("SMP")[0] != copy


def test_loop(arc):
    """Off at first. On: all of it, and then its own start and end, which can't cross."""
    arc.go("SAMPLE")
    end = length(arc)
    arc.find_value("LOOP")
    assert arc.picked() == "OFF"
    arc.press("B+R")
    assert arc.picked() == "FORWARD"
    assert arc.value("FROM") == "0" and arc.value("TO") == str(end)
    arc.find_value("FROM")
    arc.press("B+U*20")
    assert arc.value("FROM") == str(end - 1)
    arc.find_value("LOOP")
    arc.press("B+L")
    assert not arc.shows("FROM", 0.3)


def test_rate_changes_how_long_it_plays(arc):
    """Twice as fast is over sooner. The line at the bottom counts along."""

    def seconds():
        """How long the sample plays, as it says at the bottom."""
        arc.settle()
        line = next(line for line in arc.screen().lines() if " SEC " in line)
        return float(line.split()[0])

    arc.go("SAMPLE")
    before = seconds()
    arc.find_value("RATE")
    arc.press("B+U*20")
    assert int(arc.value("RATE")) == 32000 + 20 * 1000
    assert seconds() < before


def test_instrument_from_a_sample(arc):
    arc.press("R*5")
    arc.go("SAMPLE")
    arc.press("A+R")
    sample = arc.number()
    arc.find("INSTR")
    arc.press("B")
    assert arc.says("IT IS INSTRUMENT")
    arc.go("INSTR")
    assert arc.shows(f"SAMPLE  {sample} ")
    assert arc.hear_b()
