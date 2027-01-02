"""SONG: rows, patterns and blocks."""


def rows(arc, count=4):
    return [arc.row(i) for i in range(count)]


def test_delete_row(arc):
    """A + Start takes the row out of every channel (Joey, 2027-01-01)."""
    before = rows(arc, 6)
    arc.press("D*2 A+START")
    assert arc.says("ROW DELETED")
    assert rows(arc, 5) == before[:2] + before[3:]
    arc.press("L2")
    assert rows(arc, 6) == before


def test_delete_marked_part_only(arc):
    """With a block marked, the other channels stay."""
    arc.press("A+D R*9")  # a row where the numbers differ
    arc.press("A+U L*9 A+B R")
    before = rows(arc, 3)
    arc.press("A+START")
    assert arc.says("TAKEN OUT")
    after = rows(arc, 2)
    assert after[0].split()[:2] == before[1].split()[:2]  # moved up
    assert after[0].split()[2:] == before[0].split()[2:]  # stayed


def test_last_row_stays(arc):
    """A song can't be empty."""
    arc.press("A+B,B D")  # the first two rows of everything would be fine...
    arc.press("C")
    arc.press("A+B,B,B A+START")  # ...but not all of it
    assert arc.says("AT LEAST ONE ROW")


def test_insert_what_was_copied(arc):
    before = rows(arc, 3)
    arc.press("B+A C+START")
    assert arc.says("INSERTED")
    after = rows(arc, 3)
    assert after[0].split()[0] == after[1].split()[0] == before[0].split()[0]


def test_new_pattern_and_clone(arc):
    first = rows(arc, 1)[0].split()[0]
    arc.press("B+C")
    empty = rows(arc, 1)[0].split()[0]
    assert empty != first
    arc.press("B,B")
    assert rows(arc, 1)[0].split()[0] not in (first, empty)


def test_change_a_block(arc):
    """B held in a block changes every number, and then letting go doesn't copy."""
    numbers = [int(row.split()[0], 16) for row in rows(arc, 3)]
    arc.press("A+B D*2 B+R")
    assert [int(row.split()[0], 16) for row in rows(arc, 3)] == [i + 1 for i in numbers]
    assert "COPIED" not in arc.bottom()


def test_block_copies_when_b_is_let_go(arc):
    arc.press("A+B D B")
    assert arc.says("COPIED")
