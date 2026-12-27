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

// OPEN and SAVE on the ARC-D's INSTR, SAMPLE and WAVE pages. The list of files is
// the FILES page (arcFiles.cpp).
//
// OPEN puts a file over the current sound: its number stays, so everything that
// plays it gets the new one. The list starts on the file opened or saved last, so
// opening it again takes back unwanted changes.
//
// SAVE writes to a folder of its own beside the songs, where the copy to the second
// card also finds it. Files opened from elsewhere are never written to.

#include "arcTracker.h"
#include "../fileutils.h"

struct SoundFolder {
  const char* folder; // beside the songs
  const char* ending;
};

// Where SAVE puts each kind of sound, and as what kind of file.
static SoundFolder soundFolder(ArcFileKinds kind) {
  switch (kind) {
    case ARC_FILES_INSTRUMENTS: return {"instruments/",".fui"};
    case ARC_FILES_WAVES: return {"waves/",".fuw"};
    default: return {"samples/",".wav"};
  }
}

// So that a file's name can go right behind it.
static String withSlash(const String& folder) {
  return arcEndsWith(folder,"/")?folder:(folder+"/");
}

// Without what other computers don't allow in a file's name.
static String safeFileName(String name) {
  for (char& i: name) {
    if ((unsigned char)i<32 || strchr("/\\:*?\"<>|",i)!=NULL) i='-';
  }
  if (!name.empty() && name[0]=='.') name[0]='-'; // it would be hidden
  return name;
}

// Whether FILES shows sounds, not songs or backups.
bool FurnaceGUI::arcFilesAreSounds() {
  return arcFileKind==ARC_FILES_SAMPLES || arcFileKind==ARC_FILES_INSTRUMENTS || arcFileKind==ARC_FILES_WAVES;
}

// --- opening ----------------------------------------------------------------------

// Goes to the list. It starts where the last file was, or in our own folder.
void FurnaceGUI::arcShowSoundFiles(ArcFileKinds kind, bool replace) {
  arcFileKind=kind;
  arcFileReplaces=replace;
  String& folder=arcFilesFolder();
  const String& last=arcSoundFile[kind];
  const String own=withSlash(workingDirSong)+soundFolder(kind).folder;
  if (fileExists(last.c_str())==1) {
    folder=last.substr(0,last.rfind('/')+1);
  } else if (folder==withSlash(workingDirSong) && dirExists(own.c_str())) {
    folder=own; // the first time
  }
  arcListFiles();
  arcPage=ARC_PAGE_FILES;
}

// The sound under the cursor in the list: goes back to its page, and plays it for as
// long as B is held.
void FurnaceGUI::arcOpenSound(const String& path) {
  // ADD: one more. Only samples come here for that
  if (!arcFileReplaces) {
    if (arcAddSample(path)) arcSoundFile[arcFileKind]=path;
    return;
  }
  // OPEN: over the current one. If that does not work, the list stays
  switch (arcFileKind) {
    case ARC_FILES_INSTRUMENTS:
      if (!arcOpenInstrument(path)) return;
      arcPage=ARC_PAGE_INSTR;
      if (arcListen) arcPlayNote(curIns,arcAuditionNote);
      arcSay("OPENED   L2: UNDO");
      break;
    case ARC_FILES_WAVES:
      if (!arcOpenWave(path)) return;
      arcPage=ARC_PAGE_WAVE;
      if (arcListen) arcPlayWave();
      arcSay("OPENED");
      break;
    default:
      if (!arcOpenSample(path)) return;
      arcPage=ARC_PAGE_SAMPLE;
      if (arcListen) arcPlaySample();
      arcSay("OPENED   L2: UNDO");
      break;
  }
  arcSoundFile[arcFileKind]=path;
  MARK_MODIFIED
}

// An instrument file can carry its samples and waves, which are added to the song.
// For the ones from "before" on: which earlier one is the same. Empty if there are
// none, or if any of them is really new.
template<typename T, typename Same>
static std::vector<int> alreadyInSong(const std::vector<T*>& all, int before, const Same& same) {
  std::vector<int> found;
  for (int i=before; i<(int)all.size(); i++) {
    int match=0;
    while (match<before && !same(all[match],all[i])) match++;
    if (match==before) return {};
    found.push_back(match);
  }
  return found;
}

// The same sound, played the same way. Its name doesn't matter.
static bool sameSample(DivSample* a, DivSample* b) {
  if (a->depth!=b->depth || a->samples!=b->samples || a->centerRate!=b->centerRate || a->loop!=b->loop) return false;
  if (a->loop && (a->loopStart!=b->loopStart || a->loopEnd!=b->loopEnd || a->loopMode!=b->loopMode)) return false;
  if (a->getCurBuf()==NULL || b->getCurBuf()==NULL || a->getCurBufLen()!=b->getCurBufLen()) return false;
  return memcmp(a->getCurBuf(),b->getCurBuf(),a->getCurBufLen())==0;
}

// The same steps and height.
static bool sameWave(const DivWavetable* a, const DivWavetable* b) {
  return a->len==b->len && a->max==b->max && memcmp(a->data,b->data,a->len*sizeof(int))==0;
}

// Opening the same drum kit again would add all its samples again. When the song
// already has every one of them, the instrument uses those and the copies go.
void FurnaceGUI::arcDropCopies(DivInstrument& ins, int firstSample, int firstWave) {
  // for each new one, the number of the same one in the song; empty if any is really new
  const std::vector<int> samples=alreadyInSong(e->song.sample,firstSample,sameSample);
  const std::vector<int> waves=alreadyInSong(e->song.wave,firstWave,sameWave);

  if (samples.empty() && waves.empty()) return;

  // from the copy's number to that of the one that stays
  const auto useSample=[&](short& which) {
    const int added=which-firstSample;
    if (added>=0 && added<(int)samples.size()) which=samples[added];
  };
  const auto useWave=[&](int& which) {
    const int added=which-firstWave;
    if (added>=0 && added<(int)waves.size()) which=waves[added];
  };
  // everywhere an instrument can name a sample or a wave
  useSample(ins.amiga.initSample);
  for (DivInstrumentAmiga::SampleMap& i: ins.amiga.noteMap) useSample(i.map);
  useWave(ins.ws.wave1);
  useWave(ins.ws.wave2);
  useWave(ins.n163.wave);
  for (int i=0; i<ins.std.waveMacro.len; i++) useWave(ins.std.waveMacro.val[i]);

  // the copies are the last ones, so no other numbers change
  e->lockEngine([&]() {
    for (size_t i=0; i<samples.size(); i++) e->delSampleUnsafe((int)e->song.sample.size()-1,false);
    for (size_t i=0; i<waves.size(); i++) e->delWaveUnsafe((int)e->song.wave.size()-1);
  });
}

// Over the current one, with everything that comes with it.
bool FurnaceGUI::arcOpenInstrument(const String& path) {
  DivInstrument* ins=arcInstrument();
  if (ins==NULL) return false;
  const int samplesBefore=(int)e->song.sample.size(), wavesBefore=(int)e->song.wave.size();
  std::vector<DivInstrument*> loaded=e->instrumentFromFile(path.c_str());
  if (loaded.empty()) {
    arcSay("COULD NOT OPEN IT");
    return false;
  }
  arcDropCopies(*loaded[0],samplesBefore,wavesBefore);

  DivInstrument before;
  before=*ins;
  e->lockEngine([ins,&loaded]() {
    *ins=*loaded[0];
  });
  for (DivInstrument* i: loaded) delete i;
  memset(ins->temp.vZoom,-1,sizeof(ins->temp.vZoom)); // as Furnace does: its macro editor starts afresh

  // one undo step, recorded here because Furnace only looks for changes while its
  // instrument editor is open
  ins->recordUndoStepIfChanged(e->processTime,&before);
  cachedCurInsPtr=NULL; // what Furnace compares with, now out of date
  insEditMayBeDirty=false;
  arcInsChanged=false;

  if ((int)e->song.sample.size()!=samplesBefore) {
    e->renderSamplesP();
    e->notifyPitchTable();
  }
  if ((int)e->song.wave.size()!=wavesBefore) notifyWaveChange=true;
  e->notifyInsChange(curIns);
  return true;
}

// Undo leaves a sample's name alone. After an OPEN that would be the wrong one, so
// this remembers both names, and at which undo step they change.
static struct {
  DivSample* sample=NULL;
  size_t stepsBefore=0;
  String oldName, newName;
} openedOver;

// SAMPLE calls this every frame, because undo itself doesn't tell us.
void arcMatchSampleName(DivSample* sample) {
  if (sample!=openedOver.sample) return;
  const bool undone=(sample->undoHist.size()<=openedOver.stepsBefore);
  const String& right=undone?openedOver.oldName:openedOver.newName;
  const String& wrong=undone?openedOver.newName:openedOver.oldName;
  if (sample->name==wrong) sample->name=right; // not if it was renamed since
}

// The new sound is copied into the current sample instead of taking its place, which
// keeps its undo steps.
bool FurnaceGUI::arcOpenSample(const String& path) {
  DivSample* sample=arcSample();
  if (sample==NULL) return false;
  std::vector<DivSample*> loaded=e->sampleFromFile(path.c_str());
  bool opened=false;
  if (!loaded.empty() && loaded[0]->samples>0 && loaded[0]->getCurBuf()!=NULL) {
    // a file can have several samples: this uses the first
    DivSample* from=loaded[0];
    // so that undo can bring back the old name too
    openedOver.sample=sample;
    openedOver.stepsBefore=sample->undoHist.size();
    openedOver.oldName=sample->name;
    openedOver.newName=from->name;
    sample->prepareUndo(true);
    e->lockEngine([this,sample,from,&opened]() {
      // the sound itself, then everything about it
      sample->depth=from->depth;
      opened=sample->init(from->samples);
      if (!opened) {
        sample->undo();
        return;
      }
      memcpy(sample->getCurBuf(),from->getCurBuf(),MIN(sample->getCurBufLen(),from->getCurBufLen()));
      sample->name=from->name;
      sample->centerRate=from->centerRate;
      sample->loop=from->loop;
      sample->loopMode=from->loopMode;
      sample->loopStart=from->loopStart;
      sample->loopEnd=from->loopEnd;
      sample->brrEmphasis=from->brrEmphasis;
      sample->brrNoFilter=from->brrNoFilter;
      sample->dither=from->dither;
      e->renderSamples();
    });
  }
  // they were only read to copy from
  for (DivSample* i: loaded) delete i;
  if (!opened) {
    arcSay("COULD NOT OPEN IT");
    return false;
  }
  e->notifyPitchTable();
  arcSelectSample(curSample); // no part marked
  notifySampleChange=true;
  return true;
}

// Waves have no undo, so this asks first.
bool FurnaceGUI::arcOpenWave(const String& path) {
  DivWavetable* wave=arcWave();
  if (wave==NULL || !arcAskTwice("REPLACE YOUR WAVE? B: SURE")) return false;
  DivWavetable* loaded=e->waveFromFile(path.c_str());
  if (loaded==NULL) {
    arcSay("COULD NOT OPEN IT");
    return false;
  }
  e->lockEngine([wave,loaded]() {
    *wave=*loaded;
  });
  delete loaded;
  notifyWaveChange=true;
  return true;
}

// SAMPLE's ADD: one more sample.
bool FurnaceGUI::arcAddSample(const String& path) {
  std::vector<DivSample*> loaded=e->sampleFromFile(path.c_str());
  if (loaded.empty()) {
    arcSay("COULD NOT LOAD IT");
    return false;
  }
  // a file can have several: the last one is shown
  int added=-1;
  for (DivSample* i: loaded) added=e->addSamplePtr(i);
  if (added<0) {
    arcSay("TOO MANY SAMPLES");
    return false;
  }
  MARK_MODIFIED
  e->notifyPitchTable();
  arcSelectSample(added);
  arcPage=ARC_PAGE_SAMPLE;
  arcFieldAt[ARC_PAGE_SAMPLE]=0; // on its number, where B plays it
  arcSay("ADDED   B: LISTEN");
  return true;
}

// --- saving -----------------------------------------------------------------------

// What the file will be called, without its ending.
String FurnaceGUI::arcSoundFileName(ArcFileKinds kind, const String& folder) {
  switch (kind) {
    case ARC_FILES_INSTRUMENTS: {
      // without a name, its number
      const String& name=arcInstrument()->name;
      return name.empty()?("INSTR-"+arcHexOr(curIns,"")):safeFileName(name);
    }
    case ARC_FILES_WAVES: {
      // they have no names: the next free number
      int number=0;
      while (fileExists((folder+fmt::sprintf("WAVE-%.3d.fuw",number)).c_str())==1) number++;
      return fmt::sprintf("WAVE-%.3d",number);
    }
    default: {
      const String& name=arcSample()->name;
      return name.empty()?("SAMPLE-"+arcHexOr(curSample,"")):safeFileName(name);
    }
  }
}

// Asks before replacing a file. The folder is made when it's first needed.
void FurnaceGUI::arcSaveSound(ArcFileKinds kind) {
  const String folder=withSlash(workingDirSong)+soundFolder(kind).folder;
  const String name=arcSoundFileName(kind,folder);
  const String path=folder+name+soundFolder(kind).ending;
  if (fileExists(path.c_str())==1 && !arcAskTwice("REPLACE "+name.substr(0,18)+"? B: SURE")) return;

  // the folder first, then the file
  bool saved=dirExists(folder.c_str()) || makeDir(folder.c_str());
  if (saved) {
    switch (kind) {
      case ARC_FILES_INSTRUMENTS: saved=arcInstrument()->save(path.c_str(),&e->song); break;
      case ARC_FILES_WAVES: saved=arcWave()->save(path.c_str()); break;
      default: saved=arcSample()->save(path.c_str()); break;
    }
  }
  if (!saved) {
    arcSay("COULD NOT SAVE IT!");
    return;
  }
  arcSoundFile[kind]=path;
  // a copy on the second card, as for songs
  arcRunAfterSave();
  arcSay("SAVED: "+name);
}
