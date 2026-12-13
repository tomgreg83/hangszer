#pragma once

// What the plug-in and its on-screen panel say to each other. The panel is written once per operating system;
// only the Mac one (panel_mac.mm) exists so far.
namespace panel {

struct Owner {
	void *context;
	float (*get)(void *context, int id);                    // where a knob is, 0..1
	void (*grab)(void *context, int id);                    // the person takes hold of it
	void (*turn)(void *context, int id, float position);
	void (*release)(void *context, int id);
};

void *create(const Owner &owner);
void destroy(void *view);
void attach(void *view, void *parent_view);    // parent_view: the host's NSView on a Mac
void show(void *view, bool visible);

}
