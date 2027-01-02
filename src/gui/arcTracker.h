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

// Shared by the ARC-D pages (arcTracker.cpp and the other arc*.cpp files) and
// their buttons (gamepad.cpp).

#ifndef _ARC_TRACKER_H
#define _ARC_TRACKER_H

#include "gui.h"
#include "arcFont.h"
#include <functional>

// The RG ARC-D's buttons as SDL sees them, checked by pressing each one on the
// device (ROCKNIX's own labels for A/B and X/Y are the wrong way around).
enum ArcButtons {
  ARC_A=SDL_CONTROLLER_BUTTON_A,
  ARC_B=SDL_CONTROLLER_BUTTON_B,
  ARC_C=SDL_CONTROLLER_BUTTON_RIGHTSTICK,
  ARC_X=SDL_CONTROLLER_BUTTON_X,
  ARC_Y=SDL_CONTROLLER_BUTTON_Y,
  ARC_Z=SDL_CONTROLLER_BUTTON_LEFTSTICK,
  ARC_START=SDL_CONTROLLER_BUTTON_START,
  ARC_SELECT=SDL_CONTROLLER_BUTTON_BACK,
  ARC_L1=SDL_CONTROLLER_BUTTON_LEFTSHOULDER
};

static const Uint32 arcDoubleTapTime=350; // ms
static const int arcAuditionNote=108; // C-4: what B plays on a sound's own page
static const int arcNoteCount=180; // notes are 0 to 179; above that are OFF and such

// --- drawing ------------------------------------------------------------------
//
// Everything is drawn on a grid of 40x30 characters of 8x8 dots (GENMDDJ's
// screen), scaled up by a whole number so the pixels stay sharp.

static const int gridCols=40, gridRows=30;
static const int cell=8; // dots per character
static const int fontTexCols=16, fontTexRows=6;

// The colors in use: Dracula, or one of GENMDDJ's (OPTIONS page).
struct ArcPalette {
  const char* name;
  ImU32 back, panel, shade, block, text, dim;
  ImU32 cyan, green, orange, pink, purple, red, yellow;
};
extern ArcPalette arcColors;
int arcPaletteCount();
void arcUsePalette(int which);

// Page layout, in characters
static const int listTop=4, listRows=24; // the numbered rows
static const int sideStripX=34;
static const int hintY=28;
// Between the title and the hint, pages use rows 2 to 27 and columns 1 to 32, which
// leaves the same space above and below, and left and right.
static const int pageX=1, pageWidth=32, pageBottom=hintY*cell; // the bottom is in dots

// Draws text and boxes on the grid. Positions are in dots (8 per character). Every
// function that draws gets one, always called "c".
struct ArcCanvas {
  ImDrawList* dl;
  ImTextureID font;
  ImVec2 origin, uvScale;
  float scale;

  // where a dot is on the real screen
  ImVec2 at(int x, int y) const {
    return ImVec2(origin.x+x*scale,origin.y+y*scale);
  }
  void box(int x, int y, int w, int h, ImU32 color) const {
    dl->AddRectFilled(at(x,y),at(x+w,y+h),color);
  }
  void text(int x, int y, const char* str, ImU32 color) const {
    for (; *str; str++, x+=cell) {
      const int glyph=(unsigned char)*str-ARC_FONT_FIRST;
      if (glyph<=0 || glyph>=ARC_FONT_COUNT) continue; // 0 is a space
      const float u=(float)(glyph%fontTexCols)/fontTexCols;
      const float v=(float)(glyph/fontTexCols)/fontTexRows;
      dl->AddImage(font,at(x,y),at(x+cell,y+cell),
        ImVec2(u*uvScale.x,v*uvScale.y),
        ImVec2((u+1.0f/fontTexCols)*uvScale.x,(v+1.0f/fontTexRows)*uvScale.y),color);
    }
  }
  // a value: under the cursor it's dark on a pink block
  void value(int x, int y, const char* str, ImU32 color, bool selected) const {
    if (selected && *str) box(x-1,y-1,(int)strlen(str)*cell+1,cell+1,arcColors.pink);
    text(x,y,str,selected?arcColors.back:color);
  }
  // the row that's playing
  void playhead(int x, int y) const {
    for (int i=0; i<4; i++) box(x+i,y+i,1,7-2*i,arcColors.green);
  }
};

// One value on a page made of fields (INSTR, PROJECT, SAMPLE...). Pages only list their
// fields; drawing, moving and changing them is shared.
struct ArcField {
  int labelX, x, y; // in characters
  String label, shown, hint;
  ImU32 color=arcColors.text;
  int value=0, min=0, max=0, step=1, bigStep=16;
  std::function<void(int)> set; // B + D-pad
  std::function<void()> press; // B
  String* text=NULL; // a name: B + left/right picks a letter, up/down changes it
  bool inSong=true; // changing it changes the song
};

// Where a field goes, in characters: its label, and its value on the same row.
struct ArcPlace {
  int labelX, x, y;
};

// What a number is now, the lowest and highest it can be, and how far B + up/down goes.
struct ArcRange {
  int value, min, max, bigStep;
};

// Gets the new value when a number changes.
typedef std::function<void(int)> ArcSetter;

// The hint on everything that can be both chosen and heard.
static const char* const chooseHint="HOLD B: CHOOSE   B: LISTEN";

// What's said when a marked block can't be changed.
static const char* const arcTooFar="ONE OF THEM CAN'T GO THAT FAR";
static const char* const arcNothingToChange="NOTHING TO CHANGE IN THIS COLUMN";

// The three kinds of fields. A number: "shown" is how it looks on screen, "set" gets
// the new value. A button: B runs "press". A name: changed letter by letter.
ArcField arcNumberField(const char* label, const ArcPlace& at, const String& shown,
  const ArcRange& range, const char* hint, const ArcSetter& set);
ArcField arcButtonField(const char* label, int x, int y, const char* hint, const std::function<void()>& press);
ArcField arcNameField(const char* label, const ArcPlace& at, String& text);

// A menu over a page (arcMenus.cpp): some text, then choices.
struct ArcMenu {
  std::vector<String> text;
  std::vector<ArcField> choices;
  int goBack=-1; // the choice A stands for
  float progress=-1.0f; // 0 to 1; below 0: no bar

  void add(const String& label, const char* hint, const std::function<void()>& press) {
    choices.push_back(arcButtonField(label.c_str(),0,0,hint,press));
  }
  void addGoBack(const String& label, const char* hint, const std::function<void()>& press) {
    goBack=choices.size();
    add(label,hint,press);
  }
};

// One page: where it is on the screen map, and what draws it.
struct ArcPageSpec {
  ArcPages page;
  int column, row;
  const char* letter;
  FurnaceGUIWindows window; // whose undo and note keys work here
  bool hasUndo; // Furnace can undo what this page changes
  void (FurnaceGUI::*draw)(const ArcCanvas&);
  const char* buttons; // what they do here, for the bottom line
};

// One line of OPTIONS > OTHER (arcOther.cpp).
struct OtherView {
  const char* title;
  const char* hint; // in the list
  void (FurnaceGUI::*draw)(const ArcCanvas&);
};

// Small helpers; each is explained where it's written.
String arcHexOr(int value, const char* empty);
int arcClamp(int value, int last);
int arcFirstRowShown(int cursorRow, int rowCount, int rowsShown=listRows);
String arcUpperCase(String text);
bool arcEndsWith(const String& text, const String& end);
void arcRunAfterSave();
void arcMatchSampleName(DivSample* sample);
std::vector<String> arcWrapText(const String& text, size_t width);
void arcDrawSampleShape(const ArcCanvas& c, const DivSample* sample, int top, int start, int end);
void arcDrawBox(const ArcCanvas& c, int x, int y, int width, int height);
void arcDrawRowNumber(const ArcCanvas& c, int line, int row, int rowsPerBeat);

#endif
