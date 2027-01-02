"""F closes Furnace, without losing anything. And starting it, for the first time and again."""

import os

from arcd import SOURCE

SONG = "holoDoppelganger.fur"


def song_bytes(arc):
    """The demo song's file, to see whether it changed."""
    return open(f"{arc.songs_folder}/{SONG}", "rb").read()


def test_f_asks_first(arc):
    arc.press("F")
    assert arc.shows("CLOSE FURNACE?") and arc.shows("KEEP WORKING")
    assert not arc.shows("SAVE AND CLOSE", 0.3)  # nothing changed
    arc.press("F")
    assert not arc.shows("CLOSE FURNACE?", 0.3)
    arc.press("F A")
    assert not arc.shows("CLOSE FURNACE?", 0.3)
    arc.press("F")
    arc.choose("KEEP WORKING")
    assert arc.is_running()
    arc.press("D")
    assert arc.cursor_row() == 1  # the buttons are the page's again


def test_close(arc):
    arc.press("F")
    arc.choose("CLOSE")
    assert arc.has_closed()


def test_save_and_close(arc):
    arc.press("B+R")
    changed = arc.row(0)
    arc.press("F")
    arc.choose("SAVE AND CLOSE")
    assert arc.has_closed()
    arc.run(f"{arc.songs_folder}/{SONG}").wait_for_start()
    assert arc.row(0) == changed


def test_close_without_saving(arc):
    before = song_bytes(arc)
    arc.press("B+R F")
    arc.choose("CLOSE, DON'T SAVE")
    assert arc.has_closed()
    assert song_bytes(arc) == before


def test_closing_saves_a_new_song_as_a_new_file(arc):
    before = song_bytes(arc)
    arc.new_song("GENESIS")
    arc.press("B+C F")
    arc.choose("SAVE AND CLOSE")
    assert arc.has_closed()
    assert len(arc.songs()) == 2
    assert song_bytes(arc) == before


def test_it_stays_open_if_saving_fails(arc):
    """A full or broken card. Here a folder is in the way of the song's file."""
    os.remove(f"{arc.songs_folder}/{SONG}")
    os.mkdir(f"{arc.songs_folder}/{SONG}")
    arc.press("B+R")
    changed = arc.row(0)
    arc.press("F")
    arc.choose("SAVE AND CLOSE")
    assert arc.says("COULD NOT SAVE!")
    assert not arc.has_closed(1)
    assert arc.shows("SAVE AND CLOSE")  # the menu stays, to choose something else
    arc.press("F")
    assert arc.row(0) == changed
    arc.press("F")
    assert arc.shows("SAVE AND CLOSE")  # it still counts as not saved


def test_f_gets_out_of_everything(arc):
    """A block, a menu, a sample tool: the question comes first, and then they're gone."""
    arc.press("A+B F A D")
    assert arc.cursor_row() == 1 and arc.row(1)
    arc.go("SAMPLE")
    arc.find("TRIM")
    arc.press("B F A")
    assert not arc.says("LEFT/RIGHT: START", 0.3)


def test_options_are_remembered(arc):
    arc.go("OPTIONS")
    arc.find_value("KEY REPEAT")
    arc.press("B+R")
    assert arc.value("KEY REPEAT") == "5"
    arc.go("SONG")
    assert arc.setting("arcKeyRepeat") == "5"
    arc.press("F")
    arc.choose("CLOSE")
    assert arc.has_closed()
    arc.run(f"{arc.songs_folder}/{SONG}").wait_for_start()
    arc.go("OPTIONS")
    assert arc.value("KEY REPEAT") == "5"


def test_the_very_first_start(arc):
    """With only the settings that Furnace.sh writes: our page, and no menu bar over it."""
    arc.press("F")
    arc.choose("CLOSE")
    assert arc.has_closed()
    script = open(SOURCE + "/tools/rocknix/Furnace.sh").read()
    settings = script.split("<<SETTINGS\n")[1].split("SETTINGS\n")[0]
    os.remove(arc.settings_file)
    with open(arc.settings_file, "w") as file:
        file.write(settings.replace("$SONGS", arc.songs_folder))
        # the pretend screen has nothing that makes the window fit, as Sway does on ROCKNIX
        file.write("lastWindowWidth=640\nlastWindowHeight=480\nlastWindowX=0\nlastWindowY=0\n")
    arc.run().wait_for_start()
    assert "HOLD B, TAP C: NEW PATTERN" in arc.bottom()
