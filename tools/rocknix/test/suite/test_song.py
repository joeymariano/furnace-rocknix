"""SONG: rows, patterns and blocks."""


def rows(arc, count=4):
    """The first rows of the song."""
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


# --- moving and changing ---


def test_sixteen_rows_and_the_next_channel(arc):
    arc.press("A+D")
    assert arc.cursor_row() == 16
    arc.press("A+U A+R D*13 L")
    assert arc.cursor_row() == 13
    arc.press("A+L*20 A+U*20")
    assert arc.cursor_row() == 0


def test_change_a_pattern_number(arc):
    """Left and right by 1, up and down by 16, and never past 00 or FF."""
    arc.press("B+R*3")
    assert arc.picked() == "03"
    arc.press("B+U*2")
    assert arc.picked() == "23"
    arc.press("B+D*9")
    assert arc.picked() == "00"
    arc.press("B+U*20")
    assert arc.picked() == "FF"


def test_copy_and_paste(arc):
    arc.press("D*4 B+A")
    number = arc.picked()
    arc.press("U*3")
    assert arc.picked() != number
    arc.press("C,C")
    assert arc.picked() == number
    arc.press("L2")
    assert arc.picked() != number


def test_copy_and_paste_a_block(arc):
    arc.press("D*4 A+B R*2 D B")
    block = [arc.row(i).split()[:3] for i in (4, 5)]
    arc.press("U*5 L*2 R C,C")
    assert [arc.row(i).split()[1:4] for i in (0, 1)] == block


def test_cancel_a_block(arc):
    before = rows(arc, 2)
    arc.press("A+B D C")
    arc.press("B+R")  # only changes the one under the cursor now
    after = rows(arc, 2)
    assert after[0] == before[0] and after[1] != before[1]


def test_a_block_moves_together_or_not_at_all(arc):
    """The distances between the numbers stay."""
    before = rows(arc, 2)
    arc.press("A+B D B+L")  # 00 can't go lower
    assert arc.says("ONE OF THEM CAN'T GO THAT FAR")
    assert rows(arc, 2) == before


# --- a longer song ---


def test_make_the_song_longer(arc):
    """B past the end: a row like the last one. B again: an empty pattern of its own."""
    arc.new_song("GENESIS")
    arc.press("D")
    assert arc.says("B: MAKE THE SONG LONGER")
    arc.press("B")
    assert arc.row(1) == arc.row(0)
    arc.press("B,B")
    assert arc.says("CLONED TO PATTERN")
    arc.press("D B,B")
    assert arc.says("EMPTY PATTERN")
    assert arc.row(2).split()[0] not in (arc.row(0).split()[0], arc.row(1).split()[0])


def test_a_clone_sounds_the_same_and_is_its_own(arc):
    def phrase():
        """What's in the pattern under the cursor."""
        arc.go("PHRASE")
        lines = [arc.row(i) for i in range(20)]
        arc.go("SONG")
        return lines

    original = phrase()
    arc.press("B,B")
    assert phrase() == original
    arc.go("PHRASE")
    arc.press("B+R")
    arc.go("SONG")
    arc.press("D*2")  # the first pattern again
    assert phrase() == original


def test_not_while_it_plays(arc):
    """Rows that come and go would pull the song from under the player."""
    before = rows(arc)
    arc.press("B+A START A+START")
    assert arc.says("STOP FIRST")
    arc.press("C+START")
    assert arc.says("STOP FIRST")
    arc.press("START")
    assert rows(arc) == before


def test_paste_past_the_end(arc):
    arc.new_song("GENESIS")
    arc.press("B+A D C,C")
    assert arc.says("NO ROW HERE YET. B: ADD ONE")


def test_insert_needs_a_copy(arc):
    arc.press("C+START")
    assert arc.says("COPY FIRST: HOLD B, TAP A")
