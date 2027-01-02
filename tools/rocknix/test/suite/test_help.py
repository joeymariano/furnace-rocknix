"""HELP: the effects of the channel you came from. Its list of buttons is in test_screen.py."""


def effects_shown(arc):
    """The numbers of those in the list."""
    arc.settle()
    screen = arc.screen()
    return [screen.at((3 + line) * 8 - 4, right=5 * 8) for line in range(18)]


def test_only_effects_that_work_here(arc):
    arc.go("HELP")
    assert "EFFECTS ON F1" in arc.title()
    fm = effects_shown(arc)
    assert "11XX" in fm  # feedback: only FM has that
    arc.go("SONG")
    arc.press("A+R*9")
    arc.go("HELP")
    assert "EFFECTS ON NO" in arc.title()
    assert "11XX" not in effects_shown(arc) and effects_shown(arc) != fm


def test_put_one_in_a_phrase(arc):
    """The cursor ends up on its value, to set it right away."""
    arc.press("B+C")  # an empty pattern
    arc.go("PHRASE")
    arc.go("HELP")
    arc.press("D*2")
    effect = arc.picked()[:2]
    arc.press("B")
    assert arc.title().startswith("PHRASE")
    assert arc.row(0).split()[3].startswith(effect + "00")
    arc.press("B+R")
    assert arc.row(0).split()[3].startswith(effect + "01")


def test_opens_on_the_effect_under_the_cursor(arc):
    arc.go("PHRASE")
    arc.press("R*3")
    effect = arc.picked()
    arc.go("HELP")
    assert arc.picked().startswith(effect)


def test_the_whole_text_is_below(arc):
    """The list cuts off long ones."""
    arc.go("HELP")
    assert arc.shows("SEMITONES)")
