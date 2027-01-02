"""SCOPE: what every channel sounds like."""

from arcd import COLORS


def test_choose_a_channel(arc):
    arc.go("SCOPE")
    assert "FM 1" in arc.title()
    arc.press("L U")  # the first one: no farther
    assert "FM 1" in arc.title()
    arc.press("R D")
    assert "FM 4" in arc.title()
    arc.press("D*9 R*9")
    assert "NOISE" in arc.title()
    arc.go("SONG")
    assert arc.screen().cursors() and arc.channel(9) != "MUT"


def test_mute_is_red(arc):
    arc.go("SCOPE")
    arc.press("R X")
    arc.settle()
    assert arc.screen().color_of("F2") == "red"
    assert arc.screen().color_of("F1") == "cyan"
    arc.press("Z")
    arc.settle()
    assert arc.screen().color_of("F2") == "cyan"


def height(screen):
    """How tall the wave in the first box is, in dots."""
    return (screen.dots[18:60, 10:120] == COLORS["green"]).any(axis=1).sum()


def test_waves_move_while_playing(arc):
    """A flat line in every box, until there's sound."""
    arc.go("SCOPE")
    arc.settle()
    quiet = height(arc.screen())
    arc.press("START")
    assert arc.wait_for(lambda screen: height(screen) > quiet + 3)
