"""GROOVE: rows that aren't all the same length."""


def column(arc, number, rows=16):
    """A groove's ticks. Column 0 is the song's own speed."""
    arc.settle()
    screen = arc.screen()
    left = (4 + 6 * number) * 8
    values = [screen.at((4 + row) * 8, left=left, right=left + 5 * 8) for row in range(rows)]
    return [int(value) for value in values if value.isdigit()]


def new_groove(arc):
    """Goes to the first empty column and makes one."""
    arc.go("GROOVE")
    arc.press("R*9 B")


def test_new_groove_starts_as_the_song(arc):
    new_groove(arc)
    assert column(arc, 1) == column(arc, 0) != []


def test_change_add_rows_and_end(arc):
    new_groove(arc)
    first, last = column(arc, 1)[0], column(arc, 1)[-1]
    arc.press("B+R B+U")
    assert column(arc, 1)[0] == first + 5
    arc.press("D*5 B")  # up to here, like the last one
    assert column(arc, 1)[1:] == [last] * 5
    arc.press("U*2 B+C")
    assert len(column(arc, 1)) == 3


def test_use_it_for_the_song(arc):
    new_groove(arc)
    arc.press("B+R*3 B,B")
    assert arc.says("THE SONG USES THIS GROOVE NOW")
    assert column(arc, 0) == column(arc, 1)


def test_a_row_lasts_at_least_one_tick(arc):
    new_groove(arc)
    arc.press("B+L*9")
    assert column(arc, 1)[0] == 1


def test_only_the_last_groove_can_go(arc):
    """Effect 09 in the song counts on the others' numbers."""
    new_groove(arc)
    new_groove(arc)
    arc.press("L B+C")
    assert arc.says("ONE ROW HAS TO STAY")
    arc.press("R B+C")
    assert column(arc, 2) == [] and column(arc, 1) != []
