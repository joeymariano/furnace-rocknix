"""SAMPLE: a tool first, then its start and end in the waveform."""


def length(arc):
    """How long the sample is: END, in the line below the waveform."""
    arc.settle()
    line = next(i for i in arc.screen().lines() if "START" in i and "END" in i)
    return int(line.split("END")[1].split()[0])


def pick(arc, tool):
    arc.go("SAMPLE")
    arc.find(tool)
    arc.press("B")


def test_back_out_at_any_point(arc):
    before = (pick(arc, "TRIM"), length(arc))[1]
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
    pick(arc, "LOUDER")
    arc.press("B")
    with arc.holding("START"):
        whole = arc.hear(seconds=0.5)
    arc.press("A+L*8")
    with arc.holding("START"):
        part = arc.hear(seconds=0.5)
    assert 0 < part.seconds < whole.seconds
