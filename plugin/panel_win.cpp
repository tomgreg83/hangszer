// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
// GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
// The Windows window for the panel. What is drawn and what the mouse does is in panel_view.h.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>

#include <cwchar>
#include <memory>

#include "panel_view.h"

namespace {

struct Panel {
	panel::Owner owner;
	std::unique_ptr<panel::View> view;    // made once we know how sharp the screen is
	HWND window = nullptr;
	float scale = 1.0f;
};

int open_windows = 0;
wchar_t class_name[64];

HINSTANCE this_module() {
	HMODULE module = nullptr;
	GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&open_windows), &module);
	return module;
}

void redraw(Panel *self) {
	if (self->view->render()) {
		InvalidateRect(self->window, nullptr, FALSE);
	}
}

LRESULT CALLBACK handle(HWND window, UINT message, WPARAM w, LPARAM l) {
	if (message == WM_NCCREATE) {
		SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW *>(l)->lpCreateParams));
		return DefWindowProcW(window, message, w, l);
	}
	Panel *self = reinterpret_cast<Panel *>(GetWindowLongPtrW(window, GWLP_USERDATA));
	if (!self || !self->view || !self->window) {
		return DefWindowProcW(window, message, w, l);
	}
	const float x = GET_X_LPARAM(l) / self->scale, y = GET_Y_LPARAM(l) / self->scale;
	const bool fine = (w & MK_SHIFT) != 0;
	switch (message) {
		case WM_PAINT: {
			self->view->render();
			const paint::Picture &picture = self->view->picture();
			BITMAPINFO info = {};
			info.bmiHeader.biSize = sizeof(info.bmiHeader);
			info.bmiHeader.biWidth = picture.w;
			info.bmiHeader.biHeight = -picture.h;    // the first line is the top one
			info.bmiHeader.biPlanes = 1;
			info.bmiHeader.biBitCount = 32;
			info.bmiHeader.biCompression = BI_RGB;
			PAINTSTRUCT paint_info;
			HDC screen = BeginPaint(window, &paint_info);
			SetDIBitsToDevice(screen, 0, 0, picture.w, picture.h, 0, 0, 0, picture.h, picture.pixels.data(), &info, DIB_RGB_COLORS);
			EndPaint(window, &paint_info);
			return 0;
		}
		case WM_ERASEBKGND:
			return 1;    // the picture covers everything
		case WM_TIMER:
			redraw(self);
			return 0;
		case WM_LBUTTONDOWN:
		case WM_LBUTTONDBLCLK:
			SetCapture(window);    // keeps the drag going outside the window
			self->view->mouse_down(x, y, message == WM_LBUTTONDBLCLK ? 2 : 1, fine);
			redraw(self);
			return 0;
		case WM_MOUSEMOVE:
			self->view->mouse_move(x, y, fine);
			redraw(self);
			return 0;
		case WM_LBUTTONUP:
			self->view->mouse_up();
			ReleaseCapture();
			redraw(self);
			return 0;
		case WM_CAPTURECHANGED:
			self->view->mouse_up();
			return 0;
	}
	return DefWindowProcW(window, message, w, l);
}

}

namespace panel {

void *create(const Owner &owner) {
	Panel *self = new Panel();
	self->owner = owner;
	return self;
}

void destroy(void *handle_) {
	Panel *self = static_cast<Panel *>(handle_);
	if (self->window) {
		KillTimer(self->window, 1);
		DestroyWindow(self->window);
		if (--open_windows == 0) {
			UnregisterClassW(class_name, this_module());
		}
	}
	delete self;
}

void attach(void *handle_, void *parent, double scale) {
	Panel *self = static_cast<Panel *>(handle_);
	if (self->window) {
		return;
	}
	self->scale = static_cast<float>(scale);
	self->view = std::make_unique<View>(self->owner, self->scale);
	if (open_windows == 0) {
		// The name holds this copy's own address: two plug-ins built from this code must not share one.
		std::swprintf(class_name, 64, L"GT83Panel%p", static_cast<void *>(this_module()));
		WNDCLASSEXW kind = {};
		kind.cbSize = sizeof(kind);
		kind.style = CS_DBLCLKS;
		kind.lpfnWndProc = handle;
		kind.hInstance = this_module();
		kind.hCursor = LoadCursor(nullptr, IDC_ARROW);
		kind.lpszClassName = class_name;
		RegisterClassExW(&kind);
	}
	const paint::Picture &picture = self->view->picture();
	self->window = CreateWindowExW(0, class_name, L"GT83", WS_CHILD, 0, 0, picture.w, picture.h, static_cast<HWND>(parent), nullptr, this_module(), self);
	if (self->window) {
		open_windows++;
	}
}

void show(void *handle_, bool visible) {
	Panel *self = static_cast<Panel *>(handle_);
	if (!self->window) {
		return;
	}
	ShowWindow(self->window, visible ? SW_SHOWNA : SW_HIDE);
	if (visible) {
		SetTimer(self->window, 1, 50, nullptr);
	} else {
		KillTimer(self->window, 1);
	}
}

void idle(void *) {}    // Windows has its own timer above

}
