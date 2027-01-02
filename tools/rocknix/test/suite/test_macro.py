"""MACRO: steps, loops, and how PSG sounds are played while editing."""

NOISE = 9  # the channel


def new_instrument(arc, channel):
    """Makes one for a channel and goes to MACRO. The cursor is on VOL."""
    arc.press(f"R*{channel} B+C")
    arc.add_sound()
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


def column(arc, number, rows=16):
    """The steps of a macro, as they're shown."""
    arc.settle()
    return [step for step in (arc.row(i).split()[number] for i in range(rows)) if step != "--"]


def test_loop_from_here_and_off(arc):
    new_instrument(arc, 6)
    arc.press("D*5 B U*3 B,B")
    assert arc.says("LOOPS FROM 02 TO 05")
    arc.press("B,B")
    assert arc.says("NO LOOP")


def test_end_before_this_step(arc):
    new_instrument(arc, 6)
    arc.press("D*5 B U*2 B+C")
    assert len(column(arc, 0)) == 3


def test_steps_stay_in_range(arc):
    """15 is the loudest a PSG sound can be. ARP goes ten octaves, both ways."""
    new_instrument(arc, 6)
    arc.press("B")
    assert arc.picked() == "15"
    arc.press("B+R")
    assert arc.picked() == "15"
    arc.press("B+D*5")
    assert arc.picked() == "0"
    arc.press("R B B+D*12")
    assert arc.picked() == "-120"


def test_undo(arc):
    new_instrument(arc, 6)
    arc.press("B B+L")
    assert arc.picked() == "14"
    arc.press("L2")
    assert arc.picked() == "15"


def slope(arc):
    """A volume macro: 15 14 13 12. The cursor is on the last one."""
    arc.press("D*3 B B+L*3 U B+L*2 U B+L D*2")
    assert column(arc, 0) == ["15", "14", "13", "12"]


def test_copy_into_another_column(arc):
    new_instrument(arc, 6)
    slope(arc)
    arc.press("A+B,B B")
    assert arc.says("COPIED")
    arc.press("U*9 R C,C")
    assert arc.says("PASTED   L2: UNDO")
    assert column(arc, 1) == ["15", "14", "13", "12"]


def test_copy_into_another_instrument(arc):
    """With its loop."""
    new_instrument(arc, 6)
    slope(arc)
    arc.press("U*2 B,B A+B,B B")
    arc.go("PHRASE")
    arc.press("R B,B")
    arc.go("MACRO")
    assert column(arc, 0) == []
    arc.press("U*9 C,C")
    assert column(arc, 0) == ["15", "14", "13", "12"]
    arc.press("D B,B")
    assert arc.says("NO LOOP")  # it was there already


def test_cut_takes_steps_out(arc):
    """The ones below move up: a macro can't have gaps."""
    new_instrument(arc, 6)
    slope(arc)
    arc.press("U*2 A+B D A")
    assert arc.says("CUT   L2: UNDO")
    assert column(arc, 0) == ["15", "12"]
    arc.press("L2")
    assert column(arc, 0) == ["15", "14", "13", "12"]


def test_nothing_to_copy(arc):
    new_instrument(arc, 6)
    arc.press("A+B B")  # a block: B + A would put in a step first
    assert arc.says("NO STEPS HERE")
    arc.press("C,C")
    assert arc.says("COPY FIRST: HOLD B, TAP A")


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
    number = arc.number()
    arc.go("INSTR")
    with arc.holding("B"):
        on_noise = arc.hear(seconds=0.4)
    arc.go("SONG")
    arc.press("L*9")
    arc.press("B+C")
    arc.go("INSTR")
    while arc.number() != number:
        arc.press("A+R")
    with arc.holding("B"):
        on_f1 = arc.hear(seconds=0.4)
    assert abs(on_f1.bright - on_noise.bright) <= 50, (on_noise, on_f1)


def test_pit_says_how_big_its_steps_are(arc):
    new_instrument(arc, 6)
    arc.press("R*2")
    assert arc.says("128 IS ONE SEMITONE")
