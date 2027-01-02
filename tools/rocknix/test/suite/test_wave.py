"""WAVE: one cycle of a sound, for chips that play waves."""

import pytest

from arcd import COLORS


@pytest.fixture
def wave(arc):
    """A Game Boy song with one wave, 32 steps and 16 levels. The cursor is on its first step."""
    arc.new_song("GAME BOY")
    arc.press("R*2")  # the channel that plays waves
    arc.go("WAVE")
    arc.press("B")
    assert arc.says("NEW WAVE 00")
    assert arc.value("LENGTH") == "32" and arc.value("HEIGHT") == "16"
    arc.press("D*2 L*12")
    return arc


def levels(arc):
    """The wave, read from the height of its bars."""
    arc.settle()
    picture = arc.screen().dots[6 * 8 :, 8 : 33 * 8]
    bars = (picture == COLORS["green"]) | (picture == COLORS["pink"])  # pink: the cursor's
    return [int(bars[: 27 * 8 - 6 * 8, step * 8].sum()) for step in range(32)]


def level(arc):
    """The number of the step under the cursor."""
    return int(arc.number())


def test_draw(wave):
    """Up and down change a step; left and right draw on at the same level."""
    assert level(wave) == 0
    wave.press("B+U*5")
    assert level(wave) == 5
    wave.press("B+R*3")
    assert level(wave) == 5
    drawn = levels(wave)[:4]
    assert len(set(drawn)) == 1
    wave.press("B+U*20")
    assert level(wave) == 15


def test_ready_made_shapes(wave):
    shapes = []
    for name in ["SINE", "TRIANGLE", "SAW", "SQUARE", "PULSE 25%", "SINE"]:
        wave.press("B+C")
        assert wave.says(name)
        shapes.append(levels(wave))
    assert shapes[0] == shapes[-1]
    assert len({tuple(shape) for shape in shapes}) == 5


def test_length_and_height(wave):
    wave.find_value("HEIGHT")
    wave.press("B+L*8")
    assert wave.value("HEIGHT") == "8"
    wave.press("B+R*8 D*2 R*31")
    assert level(wave) == 7  # cut off at the lower height
    wave.find_value("LENGTH")
    wave.press("B+D")
    assert wave.value("LENGTH") == "16"


def test_clone_and_choose(wave):
    wave.press("B+U*3")
    wave.find("CLONE")
    wave.press("B")
    assert wave.says("CLONED TO 01")
    wave.press("D B+C")  # a sine on the copy
    other = levels(wave)
    wave.press("A+L")
    assert levels(wave) != other


def test_it_is_heard(wave):
    """By itself, and from an instrument that plays it."""
    wave.find("32")
    assert wave.hear_b()
    wave.wait_for_silence()
    wave.go("PHRASE")
    wave.press("R B,B")
    assert wave.says("NEW GAME BOY INSTRUMENT")
    wave.go("PHRASE")
    wave.press("L")
    assert wave.hear_b()


def test_not_for_the_genesis(arc):
    arc.go("WAVE")
    assert "CHIPS DON'T USE IT" in arc.title()
