// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
// GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
#pragma once

// What the plug-in and its on-screen panel say to each other. What the panel looks like and does is the same everywhere
// (panel_view.h); each system has one file of its own that opens a window for it: panel_mac.mm, panel_win.cpp,
// panel_x11.cpp.
namespace panel {

struct Owner {
	void *context;
	float (*get)(void *context, int id);                    // where a knob is, 0..1
	void (*grab)(void *context, int id);                    // the person takes hold of it
	void (*turn)(void *context, int id, float position);
	void (*release)(void *context, int id);
	int (*preset)(void *context);                           // the preset last picked (-1: not known)
	void (*pick)(void *context, int index);                 // the person picks one
};

void *create(const Owner &owner);
void destroy(void *view);
// parent: the host's NSView on a Mac, HWND on Windows, X11 window number on Linux. `scale`: pixels per point there
// (a Mac looks after it itself).
void attach(void *view, void *parent, double scale);
void show(void *view, bool visible);
// Linux only: called many times a second on the host's timer, to read the mouse and draw.
void idle(void *view);

}
