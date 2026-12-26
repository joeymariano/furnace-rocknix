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
//   samples   sounds to add to the song; reached from SAMPLE's LOAD
//   backups   what Furnace saves by itself every 30 seconds; in the songs menu
//
// and the menu of the F button: save and close Furnace.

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
  {"NEW","B: START AN EMPTY SONG"},
  {"WAV","B: EXPORT YOUR SONG TO LISTEN TO"},
  {"VGM","B: EXPORT YOUR SONG FOR REAL CHIPS"},
  {"BACKUPS","B: FIND LOST WORK"},
  {"CLOSE","B: CLOSE THIS MENU"}
};
enum FileActions {
  FILE_OPEN=0,
  FILE_SAVE,
  FILE_NEW,
  FILE_WAV,
  FILE_VGM,
  FILE_BACKUPS,
  FILE_CLOSE,
  FILE_ACTION_COUNT
};

static const char* const songEndings[]={".fur",".dmf"};
static const char* const sampleEndings[]={".wav",".aif",".aiff",".flac",".ogg",".mp3",".dmc",".brr"};

static bool isFolder(const String& name) {
  return arcEndsWith(name,"/");
}

// "/songs/evil.fur" -> "evil"
static String baseName(const String& path) {
  const String name=path.substr(path.rfind('/')+1); // npos+1 is 0: no slash, all of it
  return name.substr(0,name.rfind('.'));
}

template<size_t count> static bool endsWithOneOf(const String& name, const char* const (&endings)[count]) {
  const String upper=arcUpperCase(name);
  for (const char* i: endings) {
    if (arcEndsWith(upper,arcUpperCase(i))) return true;
  }
  return false;
}

// --- the list ---------------------------------------------------------------------

void FurnaceGUI::arcShowFiles(ArcFileKinds kind) {
  arcFileKind=kind;
  arcListFiles();
}

String& FurnaceGUI::arcFilesFolder() {
  static String backups;
  String* folder=&arcFolder;
  if (arcFileKind==ARC_FILES_BACKUPS) {
    backups=backupPath;
    folder=&backups;
  } else if (arcFileKind==ARC_FILES_SAMPLES) {
    folder=&workingDirSample;
  }
  if (folder->empty() || !dirExists(folder->c_str())) *folder=workingDirSong;
  if (!arcEndsWith(*folder,"/")) *folder+='/';
  return *folder;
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
      if (name[0]=='.') continue;
      const bool wanted=(arcFileKind==ARC_FILES_SAMPLES)?endsWithOneOf(name,sampleEndings):endsWithOneOf(name,songEndings);
      if (dirExists((folder+name).c_str())) {
        if (!isBackups) folders.push_back(name+"/");
      } else if (wanted && (!isBackups || name.size()>backupTimeLength)) {
        files.push_back(name);
      }
    }
    closedir(dir);
  }
#endif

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

  arcFiles.clear();
  if (folder!="/" && !isBackups) arcFiles.push_back("../");
  arcFiles.insert(arcFiles.end(),folders.begin(),folders.end());
  arcFiles.insert(arcFiles.end(),files.begin(),files.end());
  // songs: start on the one that's open, or on the new slot
  arcFileRow=(arcFileKind==ARC_FILES_SONGS)?(int)arcFiles.size():0;
  for (size_t i=0; i<arcFiles.size(); i++) {
    if (folder+arcFiles[i]==curFileName) arcFileRow=i;
  }
  arcFilesMenu=false;
  arcClearMessage();
}

bool FurnaceGUI::arcOnNewFile() {
  return arcFileRow>=(int)arcFiles.size();
}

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

String FurnaceGUI::arcFilesHint() {
  if (arcFilesMenu) return fileActions[arcFilesAction].hint;
  if (arcFiles.empty() && arcFileKind!=ARC_FILES_SONGS) return "NOTHING HERE  HOLD C, TAP B: BACK";
  if (!arcOnNewFile() && isFolder(arcFiles[arcFileRow])) return "B: OPEN FOLDER";
  switch (arcFileKind) {
    case ARC_FILES_SAMPLES: return "B: ADD IT  HOLD C, TAP B: BACK";
    case ARC_FILES_BACKUPS: return "B: OPEN IT  HOLD C, TAP B: BACK";
    default: return arcOnNewFile()?"HOLD B: NAME IT  HOLD C, TAP B: MENU":"HOLD C, TAP B: OPEN, SAVE, EXPORT...";
  }
}

void FurnaceGUI::drawArcFiles(const ArcCanvas& c) {
  static const char* const titles[]={"FILES","SAMPLES","BACKUPS"};
  const String folder=arcFilesFolder();
  const String openSong=arcOpenSongName();
  drawArcTitle(c,titles[arcFileKind],modified?"*":"",openSong.empty()?"NOT SAVED YET":openSong);
  c.text(cell,2*cell,folder.size()>32?folder.substr(folder.size()-32).c_str():folder.c_str(),arcColors.dim);

  const int firstRow=arcFirstRowShown(arcFileRow,arcFileRowCount());
  for (int line=0; line<listRows && firstRow+line<arcFileRowCount(); line++) {
    const int row=firstRow+line, y=(listTop+line)*cell;
    const bool selected=(row==arcFileRow);
    if (row<(int)arcFiles.size()) {
      const String& name=arcFiles[row];
      const bool isOpen=(folder+name==curFileName);
      c.value(2*cell,y,arcFileLabel(name).c_str(),
        isFolder(name)?arcColors.purple:(isOpen?arcColors.green:arcColors.text),selected);
      continue;
    }
    // the new slot: its name is typed letter by letter
    c.text(2*cell,y,arcNewName.empty()?"(NEW FILE)":arcNewName.c_str(),arcNewName.empty()?arcColors.dim:arcColors.yellow);
    if (selected) {
      const String letter=(arcLetter<(int)arcNewName.size())?arcNewName.substr(arcLetter,1):(arcNewName.empty()?"(":" ");
      c.value((2+arcLetter)*cell,y,letter.c_str(),arcColors.yellow,true);
    }
  }

  if (arcFilesMenu) drawArcFilesMenu(c);
  if (arcExported!="" && !e->isExporting()) {
    const bool whole=(curProgress>0.95f); // the last progress seen, or where Abort was pressed
    arcSay(whole?(arcExported+" IS IN THIS FOLDER"):"STOPPED EARLY: THE WAV IS NOT WHOLE");
    arcExported="";
  }
  drawArcHint(c,arcFilesHint());
}

// Around lines of text that start at x, y; width in characters.
static void drawMenuBox(const ArcCanvas& c, int x, int y, int columns, int lines) {
  const int width=columns*cell, height=lines*2*cell+4;
  c.box(x-4,y-4,width,height,arcColors.purple);
  c.box(x-3,y-3,width-2,height-2,arcColors.panel);
}

void FurnaceGUI::drawArcFilesMenu(const ArcCanvas& c) {
  const int x=24*cell, y=8*cell;
  drawMenuBox(c,x,y,9,FILE_ACTION_COUNT);
  for (int i=0; i<FILE_ACTION_COUNT; i++) {
    c.value(x+4,y+4+i*2*cell,fileActions[i].label,arcColors.text,i==arcFilesAction);
  }
}

// --- buttons ----------------------------------------------------------------------

void FurnaceGUI::arcMoveFiles(int y) {
  if (arcFilesMenu) {
    arcFilesAction=arcClamp(arcFilesAction+y,FILE_ACTION_COUNT-1);
    return;
  }
  arcFileRow=arcClamp(arcFileRow+y,arcFileRowCount()-1);
  arcLetter=0;
}

void FurnaceGUI::arcChangeFileName(int small, int big) {
  if (!arcFilesMenu && arcFileKind==ARC_FILES_SONGS && arcOnNewFile()) arcChangeText(arcNewName,small,big);
}

// C + B: the menu for songs, or back to where the other lists were opened from
void FurnaceGUI::arcOpenFilesMenu() {
  if (arcFileKind==ARC_FILES_BACKUPS) {
    arcShowFiles(ARC_FILES_SONGS);
    return;
  }
  if (arcFileKind==ARC_FILES_SAMPLES) {
    arcPage=ARC_PAGE_SAMPLE;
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
        const bool ownFile=!arcOnNewFile() && arcFilePath()==curFileName;
        return (fileExists(arcFilePath().c_str())==1 && !ownFile)?"REPLACE THAT SONG? B: SURE":"";
      }
      case FILE_WAV:
        return fileExists(arcExportPath(".wav").c_str())==1?"REPLACE THE LAST WAV? B: SURE":"";
      case FILE_VGM:
        return fileExists(arcExportPath(".vgm").c_str())==1?"REPLACE THE LAST VGM? B: SURE":"";
      case FILE_BACKUPS:
      case FILE_CLOSE:
        return "";
    }
  }
  return modified?"LOSE UNSAVED CHANGES? B: SURE":"";
}

// Whether to go on. If something would be lost, only on the second B.
bool FurnaceGUI::arcFileSure() {
  const String question=arcFileQuestion();
  return question=="" || arcAskTwice(question);
}

void FurnaceGUI::arcTapFiles() {
  const bool onFolder=!arcOnNewFile() && isFolder(arcFiles[arcFileRow]);
  if (!arcFilesMenu) {
    if (arcOnNewFile()) return;
    if (onFolder) {
      arcOpenFolder(arcFiles[arcFileRow]);
    } else if (arcFileKind==ARC_FILES_SAMPLES) {
      arcLoadSample();
    } else if (arcFileKind==ARC_FILES_BACKUPS && arcFileSure()) {
      arcOpenBackup();
    }
    return;
  }

  if (onFolder && (arcFilesAction==FILE_OPEN || arcFilesAction==FILE_SAVE)) {
    arcSay("THAT'S A FOLDER");
    return;
  }
  if (!arcFileSure()) return;
  arcFilesMenu=false;

  switch (arcFilesAction) {
    case FILE_OPEN: arcOpenSong(); break;
    case FILE_SAVE: arcSaveSong(); break;
    case FILE_NEW: arcNewSong(); break;
    case FILE_WAV: arcExportWav(); break;
    case FILE_VGM: arcExportVGM(); break;
    case FILE_BACKUPS: arcShowFiles(ARC_FILES_BACKUPS); break;
  }
}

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

// Furnace.sh sets this command: it copies the songs to the second card. It runs
// in the background, so saving doesn't wait for it.
static void runAfterSave() {
#ifndef _WIN32
  const char* command=getenv("FURNACE_AFTER_SAVE");
  if (command==NULL) return;
  if (system((String(command)+" &").c_str())!=0) logW("could not run %s",command);
#endif
}

bool FurnaceGUI::arcSaveTo(const String& path) {
  if (save(path,0)!=0) {
    arcSay("COULD NOT SAVE!");
    return false;
  }
  runAfterSave();
  return true;
}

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

void FurnaceGUI::arcNewSong() {
  e->createNewFromDefaults();
  load(""); // without a file, this only resets the editor
  warnQuit=false; // it also repeats the last song's warning
  arcSongRow=0;
  arcListFiles();
  arcSay("NEW SONG");
}

void FurnaceGUI::arcOpenBackup() {
  if (load(arcFilePath())>0) {
    arcSay("COULD NOT OPEN IT");
    return;
  }
  arcSongRow=0;
  arcShowFiles(ARC_FILES_SONGS); // on the new slot, to save it as a song
}

// --- closing Furnace ------------------------------------------------------------------

static const int closeMenuX=8, closeMenuY=10; // in characters

// What can be done now, from top to bottom.
std::vector<ArcField> FurnaceGUI::arcCloseChoices() {
  std::vector<ArcField> choices;
  const auto add=[&](const char* label, const char* hint, const std::function<void()>& press) {
    const int y=closeMenuY+2*((int)choices.size()+1); // the first line is the question
    choices.push_back(arcButtonField(label,closeMenuX+1,y,hint,press));
  };
  const auto close=[this]() {
    quit=true;
  };
  if (modified) {
    add("SAVE AND CLOSE",arcSavesAsNewFile()?"B: SAVE AS A NEW FILE, THEN CLOSE":"B: SAVE THIS SONG, THEN CLOSE",[this]() {
      arcSaveAndClose();
    });
    add("CLOSE, DON'T SAVE","B: CLOSE WITHOUT YOUR LAST CHANGES",close);
  } else {
    add("CLOSE","B: CLOSE FURNACE",close);
  }
  add("KEEP WORKING","B: BACK TO YOUR SONG",[this]() {
    arcCloseMenu=false;
  });
  return choices;
}

void FurnaceGUI::drawArcCloseMenu(const ArcCanvas& c) {
  const std::vector<ArcField> choices=arcCloseChoices();
  arcCloseChoice=arcClamp(arcCloseChoice,(int)choices.size()-1);
  drawMenuBox(c,closeMenuX*cell,closeMenuY*cell,20,(int)choices.size()+1);
  c.text((closeMenuX+1)*cell,closeMenuY*cell+4,"CLOSE FURNACE?",arcColors.yellow);
  for (size_t i=0; i<choices.size(); i++) {
    c.value(choices[i].x*cell,choices[i].y*cell+4,choices[i].shown.c_str(),choices[i].color,(int)i==arcCloseChoice);
  }
  drawArcHint(c,choices[arcCloseChoice].hint);
}

// F opens it, and closes it again. Also from Furnace's normal screens: those
// stay behind.
void FurnaceGUI::arcToggleCloseMenu() {
  if (dialogIsOpen() || newFilePicker->isOpened()) return; // answer that first
  arcCloseMenu=!arcCloseMenu;
  arcCloseChoice=0;
  arcFilesMenu=false;
  arcTrackerHidden=false;
  arcBlock=false;
  arcClearMessage();
  releaseGamepad();
}

// A new song or a backup has no file of its own yet; other formats can't be
// written back.
bool FurnaceGUI::arcSavesAsNewFile() {
  return arcOpenSongName().empty() || !arcEndsWith(curFileName,".fur");
}

void FurnaceGUI::arcSaveAndClose() {
  String path=curFileName;
  if (arcSavesAsNewFile()) {
    arcFileKind=ARC_FILES_SONGS;
    path=arcNewFilePath();
    // that name is taken: use the date and time instead of replacing a song
    if (fileExists(path.c_str())==1) {
      arcNewName="";
      path=arcNewFilePath();
    }
  }
  if (arcSaveTo(path)) quit=true;
}

void FurnaceGUI::arcMoveCloseMenu(int y) {
  arcClearMessage();
  arcCloseChoice=arcClamp(arcCloseChoice+y,(int)arcCloseChoices().size()-1);
}

// B chooses, A goes back.
void FurnaceGUI::arcPressInCloseMenu(int button) {
  switch (button) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP: arcMoveCloseMenu(-1); break;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: arcMoveCloseMenu(1); break;
    case ARC_A: arcCloseMenu=false; break;
    case ARC_B: {
      const std::vector<ArcField> choices=arcCloseChoices();
      choices[arcClamp(arcCloseChoice,(int)choices.size()-1)].press();
      break;
    }
  }
}

// --- samples ------------------------------------------------------------------------

void FurnaceGUI::arcLoadSample() {
  std::vector<DivSample*> loaded=e->sampleFromFile(arcFilePath().c_str());
  if (loaded.empty()) {
    arcSay("COULD NOT LOAD IT");
    return;
  }
  int added=-1;
  for (DivSample* i: loaded) added=e->addSamplePtr(i);
  if (added<0) {
    arcSay("TOO MANY SAMPLES");
    return;
  }
  MARK_MODIFIED
  e->notifyPitchTable();
  arcSelectSample(added);
  arcPage=ARC_PAGE_SAMPLE;
  arcFieldAt[ARC_PAGE_SAMPLE]=0; // on its number, where B plays it
  arcSay("ADDED   B: LISTEN");
}

// --- exporting ------------------------------------------------------------------------

// Your song's name, in the folder on screen.
String FurnaceGUI::arcExportPath(const char* extension) {
  String name=arcOpenSongName();
  if (name.empty()) name=arcNewName.empty()?"UNTITLED":arcNewName;
  return arcFilesFolder()+name+extension;
}

// Furnace shows the progress; drawArcFiles says when it's done.
void FurnaceGUI::arcExportWav() {
  const String path=arcExportPath(".wav");
  audioExportOptions.mode=DIV_EXPORT_MODE_ONE;
  audioExportOptions.format=DIV_EXPORT_FORMAT_WAV;
  exportAudio(path,DIV_EXPORT_MODE_ONE);
  arcExported=baseName(path)+".WAV";
}

void FurnaceGUI::arcExportVGM() {
  const String path=arcExportPath(".vgm");
  SafeWriter* vgm=e->saveVGM(); // every chip, with the usual options
  if (vgm==NULL) {
    arcSay("COULD NOT MAKE A VGM");
    return;
  }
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
