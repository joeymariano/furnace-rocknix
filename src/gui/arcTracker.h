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

// Shared by the ARC-D pages (arcTracker.cpp, arcPages.cpp) and their buttons
// (gamepad.cpp).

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

// --- drawing ------------------------------------------------------------------
//
// Everything is drawn on a grid of 40x30 characters of 8x8 dots (GENMDDJ's
// screen), scaled up by a whole number so the pixels stay sharp.

static const int gridCols=40, gridRows=30;
static const int cell=8; // dots per character
static const int fontTexCols=16, fontTexRows=6;

// Dracula colors
static const ImU32 colorBack=IM_COL32(0x28,0x2a,0x36,255);
static const ImU32 colorPanel=IM_COL32(0x21,0x22,0x2c,255);
static const ImU32 colorShade=IM_COL32(0x34,0x37,0x46,255);
static const ImU32 colorBlock=IM_COL32(0x54,0x49,0x72,255); // marked for copying
static const ImU32 colorText=IM_COL32(0xf8,0xf8,0xf2,255);
static const ImU32 colorDim=IM_COL32(0x62,0x72,0xa4,255);
static const ImU32 colorCyan=IM_COL32(0x8b,0xe9,0xfd,255);
static const ImU32 colorGreen=IM_COL32(0x50,0xfa,0x7b,255);
static const ImU32 colorOrange=IM_COL32(0xff,0xb8,0x6c,255);
static const ImU32 colorPink=IM_COL32(0xff,0x79,0xc6,255);
static const ImU32 colorPurple=IM_COL32(0xbd,0x93,0xf9,255);
static const ImU32 colorRed=IM_COL32(0xff,0x55,0x55,255);
static const ImU32 colorYellow=IM_COL32(0xf1,0xfa,0x8c,255);

// Page layout, in characters
static const int listTop=4, listRows=24; // the numbered rows
static const int sideStripX=34;
static const int hintY=28;
// Draws text and boxes on the grid. Positions are in dots (8 per character).
struct ArcCanvas {
  ImDrawList* dl;
  ImTextureID font;
  ImVec2 origin, uvScale;
  float scale;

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
  // a value; under the cursor it's dark on a pink block
  void value(int x, int y, const char* str, ImU32 color, bool selected) const {
    if (selected) box(x-1,y-1,(int)strlen(str)*cell+1,cell+1,colorPink);
    text(x,y,str,selected?colorBack:color);
  }
  // the row that's playing
  void playhead(int x, int y) const {
    for (int i=0; i<4; i++) box(x+i,y+i,1,7-2*i,colorGreen);
  }
};

// One value on a page made of fields (INSTR, PROJECT). Pages only list their
// fields; drawing, moving and changing them is shared.
struct ArcField {
  int labelX, x, y; // in characters
  String label, shown, hint;
  ImU32 color=colorText;
  int value=0, min=0, max=0, bigStep=16;
  std::function<void(int)> set; // B + D-pad
  std::function<void()> press; // B
  String* text=NULL; // a name: B + left/right picks a letter, up/down changes it
};

String arcHexOr(int value, const char* empty);
int arcClamp(int value, int last);
int arcFirstRowShown(int cursorRow, int rowCount);
void arcDrawRowNumber(const ArcCanvas& c, int line, int row, int rowsPerBeat);

#endif
