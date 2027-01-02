"""FILES: opening, saving, renaming, deleting and exporting. All in a folder of copies."""

import os
import shutil
import wave

import numpy
import pytest

MENU = ["OPEN", "SAVE", "SAVE AS", "RENAME", "NEW", "WAV", "VGM", "BACKUPS", "DELETE", "CLOSE"]
SONG = "holoDoppelganger.fur"


def test_menu_has_everything(arc):
    arc.go("FILES")
    arc.press("C+B")
    for entry in MENU:
        assert arc.shows(entry), entry


def test_rename(arc):
    """Changes the file's name; the open song goes on being saved to it."""
    arc.files("RENAME")
    assert arc.says("TAP B: DONE")
    arc.press("B+C*4 C+B")  # without its first four letters
    assert arc.says("RENAMED")
    assert arc.songs() == ["Doppelganger.fur"]
    assert "DOPPELGANGER" in arc.title()
    arc.files("SAVE")
    assert arc.says("SAVED")
    assert arc.songs() == ["Doppelganger.fur"]


def test_rename_never_replaces_another_song(arc):
    other = arc.songs_folder + "/oloDoppelganger.fur"
    open(other, "w").write("another song")
    arc.files("RENAME")
    arc.press("B+C C+B")
    assert arc.says("THAT NAME IS TAKEN")
    assert open(other).read() == "another song"


def test_rename_can_be_cancelled(arc):
    arc.files("RENAME")
    arc.press("B+C D")
    assert arc.says("NAME NOT CHANGED")
    assert arc.songs() == [SONG]


def test_save_as_keeps_the_old_one(arc):
    arc.files("SAVE AS")
    arc.press("C+B")
    assert arc.says("SAVED")
    assert arc.songs() == ["holoDoppelganger-2.fur", SONG]


def test_delete_asks_first(arc):
    arc.files("DELETE")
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
    arc.files("SAVE")
    assert arc.says("SAVED")
    first = open(path, "rb").read()
    os.remove(path)
    arc.files("SAVE")
    assert arc.says("SAVED")
    assert open(path, "rb").read() == first


# --- opening ---


def test_open_asks_about_unsaved_changes(arc):
    shutil.copy(f"{arc.songs_folder}/{SONG}", f"{arc.songs_folder}/another.fur")
    arc.press("B+R")
    arc.go("FILES")
    arc.press("U")
    assert arc.picked() == "ANOTHER.FUR"
    arc.files("OPEN")
    assert arc.says("LOSE UNSAVED CHANGES? B: SURE")
    assert "HOLODOPPELGANGER" in arc.title()
    arc.press("B A")  # A: Furnace has something to say about the demo song's age
    assert "ANOTHER" in arc.title()


def test_a_broken_song(arc):
    """Says so, and the song that was open still is."""
    open(f"{arc.songs_folder}/broken.fur", "w").write("this isn't a song")
    before = arc.row(0xD)
    arc.go("FILES")
    arc.press("U")
    arc.files("OPEN")
    assert arc.says("COULD NOT OPEN IT")
    arc.go("SONG")
    assert arc.row(0xD) == before


def test_folders(arc):
    os.mkdir(f"{arc.songs_folder}/drafts")
    shutil.copy(f"{arc.songs_folder}/{SONG}", f"{arc.songs_folder}/drafts/inside.fur")
    arc.go("FILES")
    arc.press("U")
    assert arc.picked() == "DRAFTS/"
    arc.press("B")
    assert arc.shows("INSIDE.FUR") and not arc.shows("HOLODOPPELGANGER.FUR", 0.3)
    arc.find_choice("../")
    arc.press("B")
    assert arc.shows("HOLODOPPELGANGER.FUR")


def test_new_asks_about_unsaved_changes(arc):
    arc.press("B+R")
    arc.files("NEW")
    assert arc.says("LOSE UNSAVED CHANGES? B: SURE")
    arc.press("B")
    arc.choose("BACK")
    assert "HOLODOPPELGANGER" in arc.title()  # nothing happened yet


@pytest.mark.parametrize("action", ["OPEN", "RENAME", "DELETE"])
def test_these_need_a_song(arc, action):
    """Not the empty slot for a new one, and not a folder."""
    arc.go("FILES")
    arc.press("D*9")
    assert arc.picked().startswith("(")
    arc.files(action)
    assert arc.says("PICK A SONG FIRST")
    arc.find_choice("../")
    arc.files(action)
    assert arc.says("THAT'S A FOLDER")
    assert arc.songs() == [SONG]


# --- saving ---


def test_other_trackers_files_stay_as_they_are(arc):
    """Saving over one would put a Furnace song in a file with the wrong ending."""
    other = f"{arc.songs_folder}/another.dmf"
    open(other, "w").write("made with DefleMask")
    arc.go("FILES")
    arc.press("U")
    assert arc.picked() == "ANOTHER.DMF"
    arc.files("SAVE")
    arc.press("B B")
    assert arc.says("SAVE THIS ONE AS A NEW FILE")
    assert open(other).read() == "made with DefleMask"


def test_a_song_needs_a_name(arc):
    arc.files("RENAME")
    arc.press("A+B,B A C+B")
    assert arc.says("IT NEEDS A NAME")
    assert arc.songs() == [SONG]


def test_save_a_new_song_with_a_name(arc):
    arc.new_song("GENESIS")
    arc.go("FILES")
    assert arc.picked().startswith("(")  # the empty slot
    arc.press("B+U B+R B+U*2")
    arc.files("SAVE")
    assert arc.says("SAVED")
    assert arc.songs() == ["AB.fur", SONG]


def test_save_without_a_name_uses_the_time(arc):
    arc.new_song("GENESIS")
    arc.files("SAVE")
    assert arc.says("SAVED")
    assert any(name.startswith("SONG-") for name in arc.songs())


def test_save_over_another_song_asks(arc):
    other = f"{arc.songs_folder}/another.fur"
    open(other, "w").write("another song")
    arc.go("FILES")
    arc.press("U")
    arc.files("SAVE")
    assert arc.says("REPLACE THAT SONG? B: SURE")
    assert open(other).read() == "another song"


def test_the_second_card_gets_a_copy_after_saving(start, tmp_path):
    """Furnace.sh sets what runs after every save: backup-songs.sh."""
    arc = start(environment={"FURNACE_AFTER_SAVE": f"echo saved >> {tmp_path}/log"}).wait_for_start()
    arc.files("SAVE")
    assert arc.says("SAVED")
    assert (tmp_path / "log").read_text() == "saved\n"
    arc.files("RENAME")
    arc.press("B+C C+B")
    assert arc.says("RENAMED")
    assert (tmp_path / "log").read_text() == "saved\n" * 2


# --- exporting ---


def short_song(arc):
    """One pattern with one note."""
    arc.new_song("GENESIS")
    arc.add_sound()


def test_wav(arc):
    short_song(arc)
    arc.files("WAV")
    path = f"{arc.songs_folder}/UNTITLED.wav"
    assert arc.says("WAV", 40) and os.path.exists(path)
    assert arc.wait_for(lambda screen: "WRITING" not in " ".join(screen.lines()), 40)
    with wave.open(path) as file:
        seconds = file.getnframes() / file.getframerate()
        sound = numpy.frombuffer(file.readframes(file.getnframes()), dtype="<i2")
    assert seconds > 5 and abs(sound.astype(int)).max() > 500
    arc.files("WAV")
    assert arc.says("REPLACE THE LAST WAV? B: SURE")


def test_stop_a_wav(arc):
    arc.files("WAV")
    assert arc.shows("WRITING THE WAV")
    arc.choose("STOP")
    assert arc.says("STOPPED EARLY: THE WAV IS NOT WHOLE", 5)
    arc.go("SONG")
    arc.press("START")
    assert arc.is_playing() and arc.hear()  # the sound is back


def test_vgm(arc):
    short_song(arc)
    arc.files("VGM")
    assert arc.says(".VGM IS IN THIS FOLDER", 10)
    assert open(f"{arc.songs_folder}/UNTITLED.vgm", "rb").read(4) == b"Vgm "
    arc.files("VGM")
    assert arc.says("REPLACE THE LAST VGM? B: SURE")
