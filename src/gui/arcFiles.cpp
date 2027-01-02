/**
 * Furnace Tracker - multi-system chiptune tracker
 * Copyright (C) 2021-2026 tildearrow and contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to the Free Software Foundation, Inc.,
 * 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 */

// The ARC-D's FILES page (see arcTracker.cpp). It lists one kind of file:
//
//   songs     open, save, new, export; reached from the screen map
//   sounds    instruments, samples and waves; reached from OPEN on their own
//             pages, and SAMPLE's ADD (arcSoundFiles.cpp does the opening)
//   backups   what Furnace saves by itself every 30 seconds; in the songs menu

#include "arcTracker.h"
#include "../fileutils.h"
#include <algorithm>
#include <cstdlib>
#include <ctime>
#ifndef _WIN32
#include <dirent.h>
#endif

static const int fileNameLength=31;
static const size_t backupTimeLength=strlen("20261225-171440.fur"); // how a backup's name ends

struct FileAction {
  const char* label;
  const char* hint;
};
// The menu for songs, in the order of FileActions.
static const FileAction fileActions[]={
  {"OPEN","B: OPEN THIS SONG"},
  {"SAVE","B: SAVE YOUR SONG HERE"},
  {"SAVE AS","B: SAVE YOUR SONG WITH A NEW NAME"},
  {"RENAME","B: CHANGE THIS SONG'S NAME"},
  {"NEW","B: START AN EMPTY SONG"},
  {"WAV","B: EXPORT YOUR SONG TO LISTEN TO"},
  {"VGM","B: EXPORT YOUR SONG FOR REAL CHIPS"},
  {"BACKUPS","B: FIND LOST WORK"},
  {"DELETE","B: DELETE THIS SONG FROM THE CARD"},
  {"CLOSE","B: CLOSE THIS MENU"}
};
enum FileActions {
  FILE_OPEN=0,
  FILE_SAVE,
  FILE_SAVE_AS,
  FILE_RENAME,
  FILE_NEW,
  FILE_WAV,
  FILE_VGM,
  FILE_BACKUPS,
  FILE_DELETE,
  FILE_CLOSE,
  FILE_ACTION_COUNT
};

struct FileKind {
  const char* title;
  ArcPages page; // where it was opened from, and goes back to
  std::vector<String> endings;
};
// In the order of ArcFileKinds. Files with many instruments in them (banks) are
// left out: there's no list to choose one from.
static const FileKind fileKinds[ARC_FILES_KIND_COUNT]={
  {"FILES", ARC_PAGE_FILES, {".fur",".dmf"}},
  {"BACKUPS", ARC_PAGE_FILES, {".fur",".dmf"}},
  {"SAMPLES", ARC_PAGE_SAMPLE, {".wav",".aif",".aiff",".flac",".ogg",".mp3",".dmc",".brr"}},
  {"INSTR", ARC_PAGE_INSTR, {".fui",".dmp",".tfi",".vgi",".eif",".y12",".opni",".opli",".sbi",".s3i"}},
  {"WAVES", ARC_PAGE_WAVE, {".fuw",".dmw"}}
};

// Folders are listed with a slash at the end.
static bool isFolder(const String& name) {
  return arcEndsWith(name,"/");
}

// "/songs/evil.fur" -> "evil"
static String baseName(const String& path) {
  const String name=path.substr(path.rfind('/')+1); // npos+1 is 0: no slash, all of it
  return name.substr(0,name.rfind('.'));
}

// Whether a file is of a wanted kind, whatever the case of its letters.
static bool endsWithOneOf(const String& name, const std::vector<String>& endings) {
  const String upper=arcUpperCase(name);
  for (const String& i: endings) {
    if (arcEndsWith(upper,arcUpperCase(i))) return true;
  }
  return false;
}

// --- the list ---------------------------------------------------------------------

// Fills the FILES page with one kind of file.
void FurnaceGUI::arcShowFiles(ArcFileKinds kind) {
  arcFileKind=kind;
  arcListFiles();
}

// The folder on screen, always with a slash at the end. Each kind of file has its own,
// and starts in the songs folder.
String& FurnaceGUI::arcFilesFolder() {
  static String backups;
  String* folder=&arcFolder;
  switch (arcFileKind) {
    case ARC_FILES_BACKUPS:
      backups=backupPath;
      folder=&backups;
      break;
    // the ones Furnace remembers when it closes
    case ARC_FILES_SAMPLES: folder=&workingDirSample; break;
    case ARC_FILES_INSTRUMENTS: folder=&workingDirIns; break;
    case ARC_FILES_WAVES: folder=&workingDirWave; break;
    default: break;
  }
  if (folder->empty() || !dirExists(folder->c_str())) *folder=workingDirSong;
  if (!arcEndsWith(*folder,"/")) *folder+='/';
  return *folder;
}

// The file that's in use: the open song, or the sound last opened or saved.
String FurnaceGUI::arcFileInUse() {
  return arcFilesAreSounds()?arcSoundFile[arcFileKind]:curFileName;
}

// Folders first, then files. For songs, the row after the last one is a new,
// empty slot.
void FurnaceGUI::arcListFiles() {
  const String folder=arcFilesFolder();
  const bool isBackups=(arcFileKind==ARC_FILES_BACKUPS);
  std::vector<String> folders, files;

#ifndef _WIN32
  DIR* dir=opendir(folder.c_str());
  if (dir!=NULL) {
    while (struct dirent* next=readdir(dir)) {
      const String name=next->d_name;
      // no hidden files. Backups are one flat list, and only those with a time in their
      // name can be sorted
      if (name[0]=='.') continue;
      const bool wanted=endsWithOneOf(name,fileKinds[arcFileKind].endings);
      if (dirExists((folder+name).c_str())) {
        if (!isBackups) folders.push_back(name+"/");
      } else if (wanted && (!isBackups || name.size()>backupTimeLength)) {
        files.push_back(name);
      }
    }
    closedir(dir);
  }
#endif

  // backups end with when they were made, so the newest comes first
  const auto byName=[](const String& a, const String& b) {
    return arcUpperCase(a)<arcUpperCase(b);
  };
  const auto newestFirst=[](const String& a, const String& b) {
    return a.substr(a.size()-backupTimeLength)>b.substr(b.size()-backupTimeLength);
  };
  std::sort(folders.begin(),folders.end(),byName);
  if (isBackups) {
    std::sort(files.begin(),files.end(),newestFirst);
  } else {
    std::sort(files.begin(),files.end(),byName);
  }

  // the way up, folders, files
  arcFiles.clear();
  if (folder!="/" && !isBackups) arcFiles.push_back("../");
  arcFiles.insert(arcFiles.end(),folders.begin(),folders.end());
  arcFiles.insert(arcFiles.end(),files.begin(),files.end());
  // start on the one in use; for a song without a file, on the new slot
  arcFileRow=(arcFileKind==ARC_FILES_SONGS)?(int)arcFiles.size():0;
  const String inUse=arcFileInUse();
  for (size_t i=0; i<arcFiles.size(); i++) {
    if (folder+arcFiles[i]==inUse) arcFileRow=i;
  }
  arcFilesMenu=false;
  arcSavingAs=false;
  arcRenaming=false;
  arcClearMessage();
}

// Whether the cursor is on the empty slot below the list of songs.
bool FurnaceGUI::arcOnNewFile() {
  return arcFileRow>=(int)arcFiles.size();
}

// The name being typed under the cursor: a song's new one, or on the empty slot a new song's.
String* FurnaceGUI::arcTypedName() {
  if (arcFileKind!=ARC_FILES_SONGS) return NULL;
  if (arcRenaming) return &arcRename;
  return arcOnNewFile()?&arcNewName:NULL;
}

// All rows, with the empty slot.
int FurnaceGUI::arcFileRowCount() {
  return (int)arcFiles.size()+(arcFileKind==ARC_FILES_SONGS?1:0);
}

// Backups are shown by when they were made: "12-25 17:14 EVILWOMAN"
String FurnaceGUI::arcFileLabel(const String& name) {
  String song;
  struct tm when={};
  if (arcFileKind!=ARC_FILES_BACKUPS || !splitBackupName(name.c_str(),song,when)) return name.substr(0,fileNameLength);
  return fmt::sprintf("%.2d-%.2d %.2d:%.2d %s",when.tm_mon+1,when.tm_mday,when.tm_hour,when.tm_min,song).substr(0,fileNameLength);
}

// The bottom line: what B does here.
String FurnaceGUI::arcFilesHint() {
  if (arcFilesMenu) return fileActions[arcFilesAction].hint;
  if (arcSavingAs) return "HOLD B: CHANGE  HOLD C, TAP B: SAVE";
  if (arcRenaming) return "HOLD B: CHANGE  HOLD C, TAP B: DONE";
  if (arcFiles.empty() && arcFileKind!=ARC_FILES_SONGS) return "NOTHING HERE  HOLD C, TAP B: BACK";
  if (!arcOnNewFile() && isFolder(arcFiles[arcFileRow])) {
    return (arcFileKind==ARC_FILES_SONGS)?"B: OPEN FOLDER   HOLD C, TAP B: MENU":"B: OPEN FOLDER   HOLD C, TAP B: BACK";
  }
  if (arcFileKind==ARC_FILES_SONGS) {
    return arcOnNewFile()?"HOLD B: NAME IT  HOLD C, TAP B: MENU":"HOLD C, TAP B: OPEN, SAVE, EXPORT...";
  }
  if (arcFilesAreSounds() && !arcFileReplaces) return "B: ADD IT  HOLD C, TAP B: BACK";
  return "B: OPEN IT  HOLD C, TAP B: BACK";
}

// The page itself. It also notices when a WAV is done.
void FurnaceGUI::drawArcFiles(const ArcCanvas& c) {
  const String folder=arcFilesFolder();
  const String inUse=arcFileInUse();
  const String openSong=arcOpenSongName();
  if (!arcFilesAreSounds()) {
    drawArcTitle(c,fileKinds[arcFileKind].title,modified?"*":"",openSong.empty()?"NOT SAVED YET":openSong);
  } else {
    // which one the file will replace
    int over=curSample;
    if (arcFileKind==ARC_FILES_INSTRUMENTS) over=curIns;
    if (arcFileKind==ARC_FILES_WAVES) over=curWave;
    drawArcTitle(c,fileKinds[arcFileKind].title,"",arcFileReplaces?("OPEN OVER "+arcHexOr(over,"")):"ADD ONE");
  }
  // the end of a long path says more than its start
  c.text(cell,2*cell,folder.size()>32?folder.substr(folder.size()-32).c_str():folder.c_str(),arcColors.dim);

  // the list
  const int firstRow=arcFirstRowShown(arcFileRow,arcFileRowCount());
  for (int line=0; line<listRows && firstRow+line<arcFileRowCount(); line++) {
    const int row=firstRow+line, y=(listTop+line)*cell;
    const bool selected=(row==arcFileRow);
    const bool isRename=(selected && arcRenaming);
    if (row<(int)arcFiles.size() && !isRename) {
      const String& name=arcFiles[row];
      ImU32 color=arcColors.text;
      if (folder+name==inUse) color=arcColors.green; // the one that's open
      if (isFolder(name)) color=arcColors.purple;
      c.value(2*cell,y,arcFileLabel(name).c_str(),color,selected);
      continue;
    }
    // a name that's typed letter by letter
    drawArcName(c,2*cell,y,isRename?arcRename:arcNewName,isRename?"":"(NEW FILE)",arcColors.yellow,selected);
  }

  // on top of the list
  if (arcFilesMenu) drawArcFilesMenu(c);
  // the WAV just finished
  if (arcExported!="" && !e->isExporting()) {
    e->finishAudioFile();
    const bool whole=(curProgress>0.95f); // the last progress seen, or where Abort was pressed
    arcSay(whole?(arcExported+" IS IN THIS FOLDER"):"STOPPED EARLY: THE WAV IS NOT WHOLE");
    arcExported="";
  }
  arcSetHint(arcFilesHint());
}

// The menu that C + B opens on a song.
void FurnaceGUI::drawArcFilesMenu(const ArcCanvas& c) {
  const int x=24*cell, y=8*cell;
  arcDrawBox(c,x,y,9*cell,FILE_ACTION_COUNT*2*cell);
  for (int i=0; i<FILE_ACTION_COUNT; i++) {
    c.value(x+4,y+4+i*2*cell,fileActions[i].label,arcColors.text,i==arcFilesAction);
  }
}

// --- buttons ----------------------------------------------------------------------

// Up and down, in the menu if it's open. Leaving a name for SAVE AS or RENAME drops it.
void FurnaceGUI::arcMoveFiles(int y) {
  if (arcFilesMenu) {
    arcFilesAction=arcClamp(arcFilesAction+y,FILE_ACTION_COUNT-1);
    return;
  }
  arcFileRow=arcClamp(arcFileRow+y,arcFileRowCount()-1);
  arcLetter=0;
  if (arcSavingAs && y!=0) {
    arcSavingAs=false;
    arcNewName="";
    arcSay("NOT SAVED");
  }
  if (arcRenaming && y!=0) {
    arcRenaming=false;
    arcSay("NAME NOT CHANGED");
  }
}

// B + D-pad on a name that's being typed.
void FurnaceGUI::arcChangeFileName(int small, int big) {
  String* name=arcTypedName();
  if (!arcFilesMenu && name!=NULL) arcChangeText(*name,small,big);
}

// C + B: the menu for songs, or back to where the other lists were opened from.
// While typing a name for SAVE AS or RENAME, the name is done.
void FurnaceGUI::arcOpenFilesMenu() {
  if (arcSavingAs) {
    arcFinishSaveAs();
    return;
  }
  if (arcRenaming) {
    arcFinishRename();
    return;
  }
  if (arcFileKind==ARC_FILES_BACKUPS) {
    arcShowFiles(ARC_FILES_SONGS);
    return;
  }
  if (arcFilesAreSounds()) {
    arcPage=fileKinds[arcFileKind].page;
    return;
  }
  arcFilesMenu=!arcFilesMenu;
  arcClearMessage();
  // what's most likely wanted here; never something that loses work
  arcFilesAction=arcOnNewFile()?FILE_SAVE:FILE_OPEN;
}

// What would be lost by going on, or nothing.
String FurnaceGUI::arcFileQuestion() {
  if (arcFileKind==ARC_FILES_SONGS) {
    switch (arcFilesAction) {
      case FILE_SAVE: {
        // saving over its own file is what saving is for
        const bool ownFile=!arcOnNewFile() && arcFilePath()==curFileName;
        return (fileExists(arcFilePath().c_str())==1 && !ownFile)?"REPLACE THAT SONG? B: SURE":"";
      }
      case FILE_WAV:
        return fileExists(arcExportPath(".wav").c_str())==1?"REPLACE THE LAST WAV? B: SURE":"";
      case FILE_VGM:
        return fileExists(arcExportPath(".vgm").c_str())==1?"REPLACE THE LAST VGM? B: SURE":"";
      case FILE_DELETE:
        if (arcOnNewFile()) return ""; // there's nothing to delete here
        return arcFilePath()==curFileName?"DELETE THE SONG YOU HAVE OPEN? B: SURE":"DELETE THAT SONG? B: SURE";
      // these lose nothing
      case FILE_SAVE_AS:
      case FILE_RENAME:
      case FILE_BACKUPS:
      case FILE_CLOSE:
        return "";
    }
  }
  // everything else brings another song in its place
  return modified?"LOSE UNSAVED CHANGES? B: SURE":"";
}

// Whether to go on. If something would be lost, only on the second B.
bool FurnaceGUI::arcFileSure() {
  const String question=arcFileQuestion();
  return question=="" || arcAskTwice(question);
}

// B: does what's chosen in the menu, or opens what the cursor is on.
void FurnaceGUI::arcTapFiles() {
  const bool onFolder=!arcOnNewFile() && isFolder(arcFiles[arcFileRow]);
  // the list
  if (!arcFilesMenu) {
    if (arcTypedName()!=NULL) return; // B is held to change letters
    if (onFolder) {
      arcOpenFolder(arcFiles[arcFileRow]);
    } else if (arcFilesAreSounds()) {
      if (!arcOnNewFile()) arcOpenSound(arcFilePath());
    } else if (arcFileKind==ARC_FILES_BACKUPS && arcFileSure()) {
      arcOpenBackup();
    }
    return;
  }

  // the menu: these need a song under the cursor
  const bool needsSong=(arcFilesAction==FILE_OPEN || arcFilesAction==FILE_SAVE ||
    arcFilesAction==FILE_RENAME || arcFilesAction==FILE_DELETE);
  if (onFolder && needsSong) {
    arcSay("THAT'S A FOLDER");
    return;
  }
  if (!arcFileSure()) return;
  arcFilesMenu=false;

  switch (arcFilesAction) {
    case FILE_OPEN: arcOpenSong(); break;
    case FILE_SAVE: arcSaveSong(); break;
    case FILE_SAVE_AS: arcStartSaveAs(); break;
    case FILE_RENAME: arcStartRename(); break;
    case FILE_NEW: arcOpenChipMenu(ARC_CHIPS_NEW_SONG); break; // which console?
    case FILE_WAV: arcExportWav(); break;
    case FILE_VGM: arcExportVGM(); break;
    case FILE_BACKUPS: arcShowFiles(ARC_FILES_BACKUPS); break;
    case FILE_DELETE: arcDeleteSong(); break;
  }
}

// Into a folder, or with ../ back out of it.
void FurnaceGUI::arcOpenFolder(const String& name) {
  String& folder=arcFilesFolder();
  if (name=="../") {
    folder=folder.substr(0,folder.rfind('/',folder.size()-2)+1);
  } else {
    folder+=name;
  }
  arcListFiles();
}

// --- songs ------------------------------------------------------------------------

// Empty for a song without a file of its own. A backup doesn't count as one.
String FurnaceGUI::arcOpenSongName() {
  return (curFileName.find(backupPath)==0)?"":baseName(curFileName);
}

// Such as SONG-1226-214503.
static String nameFromTime() {
  char now[32];
  const time_t seconds=time(NULL);
  strftime(now,sizeof(now),"SONG-%m%d-%H%M%S",localtime(&seconds));
  return now;
}

// Without a name, a new song gets the date and time, so nothing is ever
// replaced.
String FurnaceGUI::arcNewFilePath() {
  return arcFilesFolder()+(arcNewName.empty()?nameFromTime():arcNewName)+".fur";
}

// The song under the cursor, or the new one being named.
String FurnaceGUI::arcFilePath() {
  return arcOnNewFile()?arcNewFilePath():(arcFilesFolder()+arcFiles[arcFileRow]);
}

// The song under the cursor. arcFileSure() has already asked about unsaved changes.
void FurnaceGUI::arcOpenSong() {
  if (arcOnNewFile()) {
    arcSay("PICK A SONG FIRST");
    return;
  }
  if (load(arcFilePath())>0) {
    arcSay("COULD NOT OPEN IT");
    return;
  }
  arcSongRow=0;
  arcSay("OPENED");
}

// Furnace.sh sets this command. It only starts the copy to the second card, so
// saving doesn't wait for it.
void arcRunAfterSave() {
  const char* command=getenv("FURNACE_AFTER_SAVE");
  if (command==NULL) return;
  if (system(command)!=0) logW("could not run %s",command);
}

// Saves the song, and starts the copy to the second card.
bool FurnaceGUI::arcSaveTo(const String& path) {
  if (save(path,0)!=0) {
    arcSay("COULD NOT SAVE!");
    return false;
  }
  arcRunAfterSave();
  return true;
}

// Over the song under the cursor, or as a new one.
void FurnaceGUI::arcSaveSong() {
  const String path=arcFilePath();
  if (!arcEndsWith(path,".fur")) {
    arcSay("SAVE THIS ONE AS A NEW FILE");
    return;
  }
  if (!arcSaveTo(path)) return;
  arcNewName="";
  arcLetter=0;
  arcListFiles();
  arcSay("SAVED");
}

// RENAME: puts the song's name where its letters can be changed. C + B finishes it.
void FurnaceGUI::arcStartRename() {
  if (arcOnNewFile()) {
    arcSay("PICK A SONG FIRST");
    return;
  }
  arcRename=baseName(arcFiles[arcFileRow]);
  arcLetter=0;
  arcRenaming=true;
}

// Renames the file, unless the name is empty or taken. The song's own name, on PROJECT, is
// something else and stays.
void FurnaceGUI::arcFinishRename() {
  // it keeps its ending, such as .fur
  const String oldPath=arcFilePath();
  const String newName=arcRename+oldPath.substr(oldPath.rfind('.'));
  const String newPath=arcFilesFolder()+newName;
  const bool isSame=(newPath==oldPath);
  if (arcRename.empty()) {
    arcSay("IT NEEDS A NAME");
    return;
  }
  if (!isSame) {
    if (fileExists(newPath.c_str())!=0) {
      arcSay("THAT NAME IS TAKEN");
      return;
    }
    if (rename(oldPath.c_str(),newPath.c_str())!=0) {
      arcSay("COULD NOT RENAME IT");
      return;
    }
    // the open song goes on being saved to the same file
    if (curFileName==oldPath) curFileName=newPath;
    arcRunAfterSave();
  }
  // the list is sorted anew: put the cursor back on it
  arcListFiles();
  for (size_t i=0; i<arcFiles.size(); i++) {
    if (arcFiles[i]==newName) arcFileRow=i;
  }
  arcSay(isSame?"NAME NOT CHANGED":"RENAMED");
}

// Takes the song under the cursor off the card. arcFileSure() has already asked, because
// nothing here can bring it back. Its copy on the second card stays: backup-songs.sh never
// deletes.
void FurnaceGUI::arcDeleteSong() {
  if (arcOnNewFile()) {
    arcSay("PICK A SONG FIRST");
    return;
  }
  const String path=arcFilePath();
  if (!deleteFile(path.c_str())) {
    arcSay("COULD NOT DELETE IT");
    return;
  }
  // the open song stays open, but it has no file anymore: closing has to ask about it
  const bool wasOpen=(path==curFileName);
  if (wasOpen) {
    curFileName="";
    MARK_MODIFIED
  }
  // the cursor stays here, which is on the next one now
  const int row=arcFileRow;
  arcListFiles();
  arcFileRow=arcClamp(row,arcFileRowCount()-1);
  arcSay(wasOpen?"DELETED. IT'S STILL OPEN, NOT SAVED":"DELETED");
}

// The first free one of "evil-2", "evil-3"...
static String nextName(const String& folder, const String& name) {
  int number=2;
  const auto numbered=[&]() {
    return name+fmt::sprintf("-%d",number);
  };
  while (fileExists((folder+numbered()+".fur").c_str())==1) number++;
  return numbered();
}

// SAVE AS: goes to the empty slot, with a name to start from. C + B saves it.
void FurnaceGUI::arcStartSaveAs() {
  const String name=arcOpenSongName();
  if (!name.empty()) arcNewName=nextName(arcFilesFolder(),name);
  arcFileRow=(int)arcFiles.size();
  arcLetter=0;
  arcSavingAs=true;
}

// Never over another song. From here on, this is the file that SAVE writes to; the one it
// came from stays as it was.
void FurnaceGUI::arcFinishSaveAs() {
  if (fileExists(arcNewFilePath().c_str())!=0) {
    arcSay("THAT NAME IS TAKEN");
    return;
  }
  arcSaveSong();
}

// An empty song for the console chosen in the menu (arcProject.cpp).
void FurnaceGUI::arcNewSong(const FurnaceGUISysDef& console) {
  arcOpenChipMenu(ARC_CHIPS_NONE);
  arcBeforeChipChange();
  e->createNew(console.definition.c_str(),"",false);
  load(""); // without a file, this only resets the editor
  warnQuit=false; // it also repeats the last song's warning
  arcSongRow=0;
  arcListFiles();
  arcSay("NEW SONG: "+console.name);
}

// The song it came from isn't touched: saving asks for a new name.
void FurnaceGUI::arcOpenBackup() {
  if (load(arcFilePath())>0) {
    arcSay("COULD NOT OPEN IT");
    return;
  }
  arcSongRow=0;
  arcShowFiles(ARC_FILES_SONGS); // on the new slot, to save it as a song
}

// --- exporting ------------------------------------------------------------------------

// Your song's name, in the folder on screen.
String FurnaceGUI::arcExportPath(const char* extension) {
  String name=arcOpenSongName();
  if (name.empty()) name=arcNewName.empty()?"UNTITLED":arcNewName;
  return arcFilesFolder()+name+extension;
}

// A menu shows the progress (arcMenus.cpp); drawArcFiles says when it's done.
void FurnaceGUI::arcExportWav() {
  const String path=arcExportPath(".wav");
  audioExportOptions.mode=DIV_EXPORT_MODE_ONE;
  audioExportOptions.format=DIV_EXPORT_FORMAT_WAV;
  exportAudio(path,DIV_EXPORT_MODE_ONE);
  displayExporting=false; // Furnace's own progress window
  arcExported=baseName(path)+".WAV";
}

// A recording of everything the chips are told, for real hardware and players.
void FurnaceGUI::arcExportVGM() {
  const String path=arcExportPath(".vgm");
  SafeWriter* vgm=e->saveVGM(); // every chip, with the usual options
  if (vgm==NULL) {
    arcSay("COULD NOT MAKE A VGM");
    return;
  }
  // it only counts as written if closing the file worked too: a full card shows up there
  FILE* f=ps_fopen(path.c_str(),"wb");
  bool written=false;
  if (f!=NULL) {
    written=(fwrite(vgm->getFinalBuf(),1,vgm->size(),f)==vgm->size());
    written=(fclose(f)==0) && written;
  }
  vgm->finish();
  delete vgm;
  if (written) {
    arcSay(baseName(path)+".VGM IS IN THIS FOLDER");
  } else {
    arcSay("COULD NOT WRITE THE VGM!");
  }
}
