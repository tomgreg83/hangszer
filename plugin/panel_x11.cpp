// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
// GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
// The Linux (X11) window for the panel. What is drawn and what the mouse does is in panel_view.h.
// X11 does not call us: the plug-in calls idle() from the host's timer, and the mouse is read there.
#include <cstdint>
#include <cstdlib>
#include <memory>

#include "panel_view.h"

#include <X11/Xlib.h>    // last: it defines many short words of its own
#include <X11/Xutil.h>

namespace {

struct Panel {
	panel::Owner owner;
	std::unique_ptr<panel::View> view;    // made once we know how sharp the screen is
	Display *display = nullptr;
	::Window window = 0;
	GC gc = nullptr;
	Visual *visual = nullptr;
	int depth = 24;
	float scale = 1.0f;
	Time pressed_at = 0;
	int pressed_x = 0, pressed_y = 0;
};

void show_picture(Panel *self) {
	const paint::Picture &picture = self->view->picture();
	XImage *image = XCreateImage(self->display, self->visual, self->depth, ZPixmap, 0,
			reinterpret_cast<char *>(const_cast<uint32_t *>(picture.pixels.data())), picture.w, picture.h, 32, 0);
	if (!image) {
		return;
	}
	XPutImage(self->display, self->window, self->gc, image, 0, 0, 0, 0, picture.w, picture.h);
	image->data = nullptr;    // the pixels are the view's: X must not free them
	XDestroyImage(image);
}

}

namespace panel {

void *create(const Owner &owner) {
	Panel *self = new Panel();
	self->owner = owner;
	return self;
}

void destroy(void *handle) {
	Panel *self = static_cast<Panel *>(handle);
	if (self->display) {
		if (self->window) {
			XFreeGC(self->display, self->gc);
			XDestroyWindow(self->display, self->window);
		}
		XCloseDisplay(self->display);
	}
	delete self;
}

void attach(void *handle, void *parent, double scale) {
	Panel *self = static_cast<Panel *>(handle);
	if (self->display) {
		return;
	}
	self->display = XOpenDisplay(nullptr);
	if (!self->display) {
		return;
	}
	self->scale = static_cast<float>(scale);
	self->view = std::make_unique<View>(self->owner, self->scale);
	const paint::Picture &picture = self->view->picture();
	self->window = XCreateSimpleWindow(self->display, static_cast<::Window>(reinterpret_cast<uintptr_t>(parent)), 0, 0, picture.w, picture.h, 0, 0, 0);
	XSelectInput(self->display, self->window, ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask);
	self->gc = XCreateGC(self->display, self->window, 0, nullptr);
	XWindowAttributes is;
	XGetWindowAttributes(self->display, self->window, &is);
	self->visual = is.visual;
	self->depth = is.depth;
	XFlush(self->display);
}

void show(void *handle, bool visible) {
	Panel *self = static_cast<Panel *>(handle);
	if (!self->window) {
		return;
	}
	if (visible) {
		XMapWindow(self->display, self->window);
	} else {
		XUnmapWindow(self->display, self->window);
	}
	XFlush(self->display);
}

void idle(void *handle) {
	Panel *self = static_cast<Panel *>(handle);
	if (!self->window) {
		return;
	}
	bool uncovered = false;
	while (XPending(self->display)) {
		XEvent event;
		XNextEvent(self->display, &event);
		if (event.type == Expose) {
			uncovered = true;
		} else if (event.type == ButtonPress && event.xbutton.button == Button1) {
			const XButtonEvent &b = event.xbutton;
			const bool twice = self->pressed_at && b.time - self->pressed_at < 400 && std::abs(b.x - self->pressed_x) < 4 && std::abs(b.y - self->pressed_y) < 4;
			self->pressed_at = twice ? 0 : b.time;
			self->pressed_x = b.x;
			self->pressed_y = b.y;
			self->view->mouse_down(b.x / self->scale, b.y / self->scale, twice ? 2 : 1, (b.state & ShiftMask) != 0);
		} else if (event.type == ButtonRelease && event.xbutton.button == Button1) {
			self->view->mouse_up();
		} else if (event.type == MotionNotify) {
			const XMotionEvent &m = event.xmotion;
			self->view->mouse_move(m.x / self->scale, m.y / self->scale, (m.state & ShiftMask) != 0);
		}
	}
	if (self->view->render() || uncovered) {
		show_picture(self);
	}
	XFlush(self->display);
}

}
