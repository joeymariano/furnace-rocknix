"""MACRO and INSTR: values, loops, and how PSG sounds are played while editing."""

import pytest

NOISE = 9  # the channel


def new_instrument(arc, channel):
    """Makes one for a channel and goes to MACRO. The cursor is on VOL."""
    arc.press(f"R*{channel} B+C")
    arc.go("PHRASE")
    arc.press("R B,B")
    arc.go("PHRASE")
    arc.press("L B")  # a note to play it with
    arc.go("MACRO")


def short_volume(arc):
    """A volume macro that's over quickly: 15, and after six steps 0."""
    arc.press("B D*6 B B+D*4 U*3")
    arc.wait_for_silence()


def test_loop_all(arc):
    new_instrument(arc, 6)
    arc.press("D*3 B B,B")
    assert arc.says("LOOPS FROM 00 TO 03")


def test_change_a_block_of_steps(arc):
    new_instrument(arc, 6)
    arc.press("D*3 B A+B,B B+L")
    assert [arc.row(i).split()[0] for i in range(4)] == ["14"] * 4


# --- the PSG (Joey, 2027-01-01) ---


def test_new_noise_instrument_says_which_noise(arc):
    """Without that, it had the noise of whatever sounded before it."""
    new_instrument(arc, NOISE)
    assert arc.row(0).split()[-1] == "3"
    arc.press("R*3")
    assert arc.says("3: NOISE, EVERY PITCH")


def test_noise_does_not_change_by_itself(arc):
    new_instrument(arc, NOISE)
    with arc.holding("B"):
        first = arc.hear(seconds=0.4)
    # another instrument, with another noise
    arc.go("PHRASE")
    arc.press("D R B,B")
    arc.go("MACRO")
    arc.press("R*3 B+L*2")  # from 3 to 1
    with arc.holding("B"):
        other = arc.hear(seconds=0.4)
    # and back
    arc.press("A+L")
    with arc.holding("B"):
        again = arc.hear(seconds=0.4)
    assert abs(other.bright - first.bright) > 50, (first, other)
    assert abs(again.bright - first.bright) <= 50, (first, again)


def test_noise_has_every_pitch(arc):
    """From a rumble to a hiss, octave by octave."""
    new_instrument(arc, NOISE)
    arc.go("PHRASE")
    brightness = []
    for _ in range(4):
        arc.press("B+U")
        with arc.holding("B"):
            brightness.append(arc.hear(seconds=0.3).bright)
    assert brightness == sorted(brightness) and brightness[-1] > 4 * brightness[0], brightness


def test_every_change_is_heard(arc):
    """B held on a short sound: it's over, so a change has to play it again."""
    new_instrument(arc, 6)
    short_volume(arc)
    with arc.holding("B"):
        assert arc.hear(seconds=0.4)
        assert arc.hear("L")
        assert arc.hear("L")


def test_listen_off_stays_off(start):
    arc = start(settings={"arcListen": "false"})
    assert arc.wait_for(lambda screen: screen.at(2).startswith("SONG"), 20)
    new_instrument(arc, 6)
    short_volume(arc)
    with arc.holding("B"):
        arc.hear(seconds=0.4)
        assert not arc.hear("L")


def test_noise_is_heard_as_noise_from_any_channel(arc):
    """The cursor was on F1: the noise instrument played as a beep."""
    new_instrument(arc, NOISE)
    number = arc.title().split()[1]
    arc.go("INSTR")
    with arc.holding("B"):
        on_noise = arc.hear(seconds=0.4)
    arc.go("SONG")
    arc.press("L*9")
    arc.press("B+C")
    arc.go("INSTR")
    while arc.title().split()[1] != number:
        arc.press("A+R")
    with arc.holding("B"):
        on_f1 = arc.hear(seconds=0.4)
    assert abs(on_f1.bright - on_noise.bright) <= 50, (on_noise, on_f1)


def test_pit_says_how_big_its_steps_are(arc):
    new_instrument(arc, 6)
    arc.press("R*2")
    assert arc.says("128 IS ONE SEMITONE")


# --- INSTR ---


def test_level_counts_up(arc):
    """TL: more is louder, although the chip counts the other way."""
    arc.go("PHRASE")
    arc.press("R B,B")
    assert arc.says("NEW FM INSTRUMENT")
    for _ in range(20):
        if "LEVEL: 00 IS SILENT" in arc.bottom():
            break
        arc.press("D")
    before = int(arc.picked(), 16)
    arc.press("B+D*8")
    assert arc.picked() == "00" and before > 0


@pytest.mark.parametrize("steps, left", [("B+C", 1), ("A+B R*2 A", 3), ("A+B,B A", 99)])
def test_delete_letters_in_a_name(arc, steps, left):
    """One, a marked part, or all of it."""
    arc.go("INSTR")
    name = arc.title().split(maxsplit=2)[2].replace("STOP", "").strip()
    arc.press("R")
    arc.press(steps)
    after = arc.title().split(maxsplit=2)[2].replace("STOP", "").strip() if left < 99 else ""
    assert after == name[left:].strip() if left < 99 else name not in arc.title()
