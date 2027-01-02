"""FILES: saving, renaming and deleting. All in a folder of copies."""

import os

MENU = ["OPEN", "SAVE", "SAVE AS", "RENAME", "NEW", "WAV", "VGM", "BACKUPS", "DELETE", "CLOSE"]
SONG = "holoDoppelganger.fur"


def choose(arc, entry):
    """Opens the menu and moves to one of its lines. B then does it."""
    arc.press("C+B")
    assert arc.shows("BACKUPS")
    arc.find_choice(entry)


def test_menu_has_everything(arc):
    arc.go("FILES")
    arc.press("C+B")
    for entry in MENU:
        assert arc.shows(entry), entry


def test_rename(arc):
    """Changes the file's name; the open song goes on being saved to it."""
    arc.go("FILES")
    choose(arc, "RENAME")
    arc.press("B")
    assert arc.says("TAP B: DONE")
    arc.press("B+C*4 C+B")  # without its first four letters
    assert arc.says("RENAMED")
    assert arc.songs() == ["Doppelganger.fur"]
    assert "DOPPELGANGER" in arc.title()
    choose(arc, "SAVE")
    arc.press("B")
    assert arc.says("SAVED")
    assert arc.songs() == ["Doppelganger.fur"]


def test_rename_never_replaces_another_song(arc):
    other = arc.songs_folder + "/oloDoppelganger.fur"
    open(other, "w").write("another song")
    arc.go("FILES")
    choose(arc, "RENAME")
    arc.press("B B+C C+B")
    assert arc.says("THAT NAME IS TAKEN")
    assert open(other).read() == "another song"


def test_rename_can_be_cancelled(arc):
    arc.go("FILES")
    choose(arc, "RENAME")
    arc.press("B B+C D")
    assert arc.says("NAME NOT CHANGED")
    assert arc.songs() == [SONG]


def test_save_as_keeps_the_old_one(arc):
    arc.go("FILES")
    choose(arc, "SAVE AS")
    arc.press("B C+B")
    assert arc.says("SAVED")
    assert arc.songs() == ["holoDoppelganger-2.fur", SONG]


def test_delete_asks_first(arc):
    arc.go("FILES")
    choose(arc, "DELETE")
    arc.press("B")
    assert arc.says("DELETE THE SONG YOU HAVE OPEN? B: SURE")
    arc.press("D U")  # moving away is a no
    arc.press("B")
    assert arc.songs() == [SONG]
    arc.press("B")
    assert arc.says("DELETED. IT'S STILL OPEN, NOT SAVED")
    assert arc.songs() == []


def test_saving_unchanged_keeps_every_byte(arc):
    """After saving once, saving again makes the same file."""
    path = arc.songs_folder + "/" + SONG
    arc.go("FILES")
    choose(arc, "SAVE")
    arc.press("B")
    assert arc.says("SAVED")
    first = open(path, "rb").read()
    os.remove(path)
    choose(arc, "SAVE")
    arc.press("B")
    assert arc.says("SAVED")
    assert open(path, "rb").read() == first
