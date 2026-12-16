// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
// GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
// The panel as it behaves, on every system: what is drawn over the backdrop, what the mouse does, and the preset menu.
// A system's own file (panel_mac.mm, panel_win.cpp, panel_x11.cpp) only opens a window, shows the picture made here
// and passes the mouse on. Mouse places are in the panel's points, y downwards.
#pragma once

#include <cmath>
#include <vector>

#include "../engine/presets.h"
#include "panel.h"
#include "panel_art.h"

namespace panel {

inline constexpr float MENU_ROW = 17, MENU_COLUMN = 170, MENU_TOP = 39;

inline Box preset_button(const Layout &layout) { return { layout.width - MARGIN - 180, 9, 180, 26 }; }

// How many presets stand under each other in the open menu: all of them, if the panel is tall enough.
inline int menu_rows(const Layout &layout) {
	const int fit = static_cast<int>((layout.height - MENU_TOP - 12) / MENU_ROW);
	return synth::PRESET_COUNT <= fit ? synth::PRESET_COUNT : fit;
}

inline Box menu_box(const Layout &layout) {
	const int rows = menu_rows(layout), columns = (synth::PRESET_COUNT + rows - 1) / rows;
	return { layout.width - MARGIN - columns * MENU_COLUMN, MENU_TOP, columns * MENU_COLUMN, rows * MENU_ROW + 8 };
}

inline Box menu_item(const Layout &layout, int index) {
	const Box menu = menu_box(layout);
	const int rows = menu_rows(layout);
	return { menu.x + index / rows * MENU_COLUMN, menu.y + 4 + index % rows * MENU_ROW, MENU_COLUMN, MENU_ROW };
}

inline bool inside(const Box &box, float x, float y) { return x >= box.x && x < box.x + box.width && y >= box.y && y < box.y + box.height; }

class View {
public:
	const Layout layout = make_layout();

	View(const Owner &who, float pixels_per_point) : owner(who) { set_scale(pixels_per_point); }

	// Sharp screens have more pixels to a point. Everything is painted again for them.
	void set_scale(float pixels_per_point) {
		if (back.scale == pixels_per_point && back.w > 0) {
			return;
		}
		back = panel_art::backdrop(layout, pixels_per_point);
		front = back;
		thumb = panel_art::knob_face(7.5f, 0.72f, 0.24f, pixels_per_point);
		all = true;
	}

	const paint::Picture &picture() const { return front; }

	// Brings the picture up to date with the knobs. False: nothing has changed since the last time.
	bool render() {
		const int preset = owner.preset(owner.context);
		bool changed = all;
		std::vector<float> now(layout.controls.size());
		for (size_t i = 0; i < layout.controls.size(); i++) {
			now[i] = owner.get(owner.context, layout.controls[i].id);
			changed = changed || shown.size() != now.size() || now[i] != shown[i];
		}
		if (!changed && preset == shown_preset && !marks) {
			return false;
		}
		const bool whole = all || open || shown.size() != now.size();    // the menu lies over everything
		if (whole) {
			front = back;
		}
		// The graphs hover: their shadows fall on the tops of the knobs below. So their area is cleared first, those knobs
		// are drawn again, and the graphs go on top.
		if (!whole) {
			for (const Section &section : layout.sections) {
				if (section.graph != NONE) {
					const Box box = graph_box(section);
					front.restore(back, box.x - 14, box.y - 14, box.width + 28, box.height + 34);
				}
			}
		}
		for (size_t i = 0; i < layout.controls.size(); i++) {
			const Control &control = layout.controls[i];
			if (whole || now[i] != shown[i] || layout.sections[control.section].graph != NONE) {
				if (!whole) {
					front.restore(back, control.x, control.y, control.big ? control.width : CELL_W, control.big ? control.height : CELL_H);
				}
				draw_knob(control, now[i], layout.sections[control.section].colour);
			}
		}
		for (const Section &section : layout.sections) {
			if (section.graph != NONE) {
				draw_graph(section);
			}
		}
		if (whole || preset != shown_preset) {
			const Box button = preset_button(layout);
			if (!whole) {
				front.restore(back, button.x, button.y, button.width - 22, button.height);
			}
			if (preset >= 0 && preset < synth::PRESET_COUNT) {
				paint::text(front, synth::PRESETS[preset].name, button.x + 6, button.y + 18.4f, button.width - 30, 12.2f, false, paint::rgb(0xF2F3F5));
			}
		}
		if (open) {
			draw_menu(preset);
		}
		shown = now;
		shown_preset = preset;
		all = marks = false;
		return true;
	}

	// Scrolling turns the knob under the mouse, without a click: a mouse wheel, or a Surface Dial through its app.
	// 1800 points are the whole range. The host sees one move, from the first scroll until wheel_end().
	void wheel(float x, float y, float points) {
		if (open || dragged[0] >= 0 || dragged[1] >= 0) {
			return;
		}
		const int knob = knob_at(x, y);
		const int id = knob >= 0 ? layout.controls[knob].id : -1;
		if (id != wheeled) {
			wheel_end();
			if (id < 0) {
				return;
			}
			wheeled = id;
			wheel_at = owner.get(owner.context, id);
			owner.grab(owner.context, id);
		}
		if (id < 0) {
			return;
		}
		if (synth::is_switch(id)) {
			wheel_at = points > 0 ? 1.0f : 0.0f;
		} else {
			wheel_at = synth::clamp01(wheel_at + points / 1800.0f);
		}
		owner.turn(owner.context, id, wheel_at);
		marks = true;
	}

	void wheel_end() {
		if (wheeled >= 0) {
			owner.release(owner.context, wheeled);
			wheeled = -1;
		}
	}

	void mouse_down(float x, float y, int clicks, bool fine) {
		wheel_end();
		if (open) {
			for (int i = 0; i < synth::PRESET_COUNT; i++) {
				if (inside(menu_item(layout, i), x, y)) {
					choose(i);
				}
			}
			open = false;
			all = true;
			return;
		}
		if (inside(preset_button(layout), x, y)) {
			open = all = true;
			hover = -1;
			return;
		}
		GraphHandle handle;
		Box box;
		const int knob = knob_at(x, y);
		if (knob >= 0 && synth::is_switch(layout.controls[knob].id)) {
			const int id = layout.controls[knob].id;
			owner.grab(owner.context, id);
			owner.turn(owner.context, id, owner.get(owner.context, id) > 0.5f ? 0.0f : 1.0f);
			owner.release(owner.context, id);
			return;
		}
		if (knob >= 0) {    // a knob only goes up and down: 180 points of dragging is its whole range
			dragged[0] = -1;
			dragged[1] = layout.controls[knob].id;
			per_point[0] = 0;
			per_point[1] = 1.0f / 180.0f;
		} else if (handle_at(x, y, handle, box)) {    // a graph point stays under the mouse
			dragged[0] = handle.x_id;
			dragged[1] = handle.y_id;
			per_point[0] = handle.per_x / box.width;
			per_point[1] = handle.per_y / box.height;
		} else {
			return;
		}
		grabbed_x = last_x = x;
		grabbed_y = last_y = y;
		was_fine = fine;
		for (int axis = 0; axis < 2; axis++) {
			const int id = dragged[axis];
			if (id >= 0) {
				owner.grab(owner.context, id);
				if (clicks == 2) {
					owner.turn(owner.context, id, synth::default_position(id));
				}
				start[axis] = owner.get(owner.context, id);
			}
		}
		marks = true;
		if (clicks == 2) {
			mouse_up();
		}
	}

	void mouse_move(float x, float y, bool fine) {
		if (open) {
			int over = -1;
			for (int i = 0; i < synth::PRESET_COUNT; i++) {
				over = inside(menu_item(layout, i), x, y) ? i : over;
			}
			all = all || over != hover;
			hover = over;
			return;
		}
		if (dragged[0] < 0 && dragged[1] < 0) {
			return;
		}
		if (fine != was_fine) {    // Shift pressed or let go on the way: carry on from here, without a jump
			for (int axis = 0; axis < 2; axis++) {
				start[axis] = dragged[axis] >= 0 ? owner.get(owner.context, dragged[axis]) : 0;
			}
			grabbed_x = last_x;
			grabbed_y = last_y;
			was_fine = fine;
		}
		const float slow = fine ? 0.2f : 1.0f;    // Shift: fine adjustment
		const float moved[2] = { x - grabbed_x, grabbed_y - y };
		for (int axis = 0; axis < 2; axis++) {
			if (dragged[axis] >= 0) {
				owner.turn(owner.context, dragged[axis], synth::clamp01(start[axis] + moved[axis] * per_point[axis] * slow));
			}
		}
		last_x = x;
		last_y = y;
	}

	void mouse_up() {
		for (int &id : dragged) {
			if (id >= 0) {
				owner.release(owner.context, id);
				id = -1;
				marks = true;
			}
		}
	}

private:
	Owner owner;
	paint::Canvas back, front;
	paint::Picture thumb;    // the moving part of a switch
	std::vector<float> shown;
	int shown_preset = -2;
	bool all = true, marks = false, open = false, was_fine = false;
	int hover = -1;
	// What is being dragged: the knob moved sideways and the one moved up and down (-1: none).
	int dragged[2] = { -1, -1 };
	float per_point[2] = {}, start[2] = {};    // how far they turn per point of mouse movement, and from where
	float grabbed_x = 0, grabbed_y = 0, last_x = 0, last_y = 0;
	int wheeled = -1;    // the knob being turned by scrolling (-1: none), and how far it is
	float wheel_at = 0;

	void choose(int index) {
		owner.pick(owner.context, index);
		for (int i = 0; i < synth::PARAM_COUNT; i++) {
			if (!synth::preset_sets(i)) {
				continue;    // the loudness and the arpeggiator stay as they were set
			}
			owner.grab(owner.context, i);
			owner.turn(owner.context, i, synth::to_position(i, synth::PRESETS[index].values[i]));
			owner.release(owner.context, i);
		}
	}

	int knob_at(float x, float y) const {
		for (size_t i = 0; i < layout.controls.size(); i++) {
			const Control &c = layout.controls[i];
			if (x >= c.x && x < c.x + c.width && y >= c.y && y < c.y + c.height) {
				return static_cast<int>(i);
			}
		}
		return -1;
	}

	// The graph point nearest to the mouse, if one is close enough to take hold of.
	bool handle_at(float x, float y, GraphHandle &found, Box &found_box) const {
		float nearest = 11;
		bool any = false;
		for (const Section &section : layout.sections) {
			if (section.graph == NONE) {
				continue;
			}
			const Box box = graph_box(section);
			std::vector<GraphHandle> handles;
			graph_points(section.graph, section.layer, [&](int id) { return owner.get(owner.context, id); }, &handles);
			for (const GraphHandle &handle : handles) {
				const float away = std::hypot(x - (box.x + handle.at.x * box.width), y - (box.y + (1 - handle.at.y) * box.height));
				if (away < nearest) {
					nearest = away;
					found = handle;
					found_box = box;
					any = true;
				}
			}
		}
		return any;
	}

	// What changes on a control: its ring, its pointer and its number.
	void draw_knob(const Control &control, float position, int tint) {
		using paint::Path;
		using paint::rgb;
		const paint::Point centre = panel_art::centre_of(control);
		char words[32];
		synth::to_text(control.id, position, words, sizeof(words));
		if (control.big) {
			paint::text(front, words, control.x, control.y + 96.4f, control.width, 12.2f, false, rgb(0xC3C9D4));
		} else {
			paint::text(front, words, control.x, control.y + 66.3f, CELL_W, 10.9f, false, rgb(0xCBD1DC));
		}
		if (synth::is_switch(control.id)) {    // a two-way switch, clicked rather than turned
			const bool on = position > 0.5f;
			const Path slot = Path::round_rect(centre.x - 17, centre.y - 9, 34, 18, 9);
			const Path rim = Path::round_rect(centre.x - 17.5f, centre.y - 9.5f, 35, 19, 9.5f);
			std::vector<paint::Point> around = rim.loops.front();
			around.push_back(around.front());
			front.fill(slot, on ? rgb(tint) : rgb(0x07080A));
			front.fill(Path::stroke(around, 1), rgb(0xFFFFFF, 0.2f));
			front.draw(thumb, centre.x + (on ? 0.5f : -15.5f), centre.y - 7.5f);
			return;
		}
		// The ring runs from bottom left, over the top, to bottom right.
		const float first = 0.75f * paint::PI, span = 1.5f * paint::PI;
		const int id = control.id;
		using namespace synth;
		const bool two_way = id == OCTAVE_1 || id == OCTAVE_2 || id == BRILLIANCE || (id >= LOW_BRIGHT && id <= HIGH_LOUD);
		const float from = two_way ? 0.5f : 0.0f;    // "no change" is in the middle for these
		if (std::fabs(position - from) > 0.002f) {
			front.fill(Path::thick_arc(centre.x, centre.y, control.big ? panel_art::BIG_RING : panel_art::RING,
							   first + span * std::fmin(from, position), first + span * std::fmax(from, position), control.big ? panel_art::BIG_RING_WIDTH : panel_art::RING_WIDTH),
					rgb(tint));
		}
		const float radius = control.big ? panel_art::BIG_KNOB : panel_art::KNOB;
		const float angle = first + span * position;
		front.fill(Path::stroke({ { centre.x + radius * 0.3f * std::cos(angle), centre.y + radius * 0.3f * std::sin(angle) },
									{ centre.x + (radius - 2) * std::cos(angle), centre.y + (radius - 2) * std::sin(angle) } },
						   control.big ? 3.5f : 2.5f),
				rgb(control.bright || control.big ? 0x101217 : 0xF4F5F7));
	}

	void draw_graph(const Section &section) {
		using paint::Path;
		using paint::rgb;
		const Box box = graph_box(section);
		std::vector<GraphHandle> handles;
		const std::vector<GraphPoint> points = graph_points(section.graph, section.layer, [&](int id) { return owner.get(owner.context, id); }, &handles);
		auto place = [&](const GraphPoint &p) { return paint::Point{ box.x + p.x * box.width, box.y + box.height - p.y * box.height }; };
		const float floor = section.graph == SWEEP_GRAPH ? box.y + box.height / 2 : box.y + box.height;
		std::vector<paint::Point> rings;    // the points to take hold of
		std::vector<float> sizes;
		for (const GraphHandle &handle : handles) {
			const bool holding = (dragged[0] >= 0 || dragged[1] >= 0) && dragged[0] == handle.x_id && dragged[1] == handle.y_id;
			rings.push_back(place(handle.at));
			sizes.push_back(holding ? 7.25f : 6.0f);
		}
		if (section.graph == SWEEP_GRAPH) {    // where the cut-off knobs are, printed on the metal
			for (float x = box.x; x < box.x + box.width; x += 6) {
				const float end = std::fmin(x + 3.0f, box.x + box.width);
				for (const auto &piece : outside({ x, floor }, { end, floor }, rings, sizes)) {
					const float length = piece.second.x - piece.first.x;
					front.fill_rect(piece.first.x, floor + 0.5f, length, 1, rgb(0x000000, 0.5f));
					front.fill_rect(piece.first.x, floor - 0.5f, length, 1, rgb(0xFFFFFF, 0.28f));
				}
			}
		}
		// The line is the knob rings' width and colour, and hovers over the brushed metal: its shadow falls below it. It
		// stops at the edge of each point, so the metal shows through.
		Path stroke;
		for (size_t i = 1; i < points.size(); i++) {
			for (const auto &piece : outside(place(points[i - 1]), place(points[i]), rings, sizes)) {
				stroke.capsule(piece.first, piece.second, panel_art::RING_WIDTH);
			}
		}
		front.shadow(stroke, 4.5f, 2.5f, rgb(0x000000, 0.85f));
		front.fill(stroke, rgb(section.colour));
		for (size_t i = 0; i < rings.size(); i++) {
			const Path ring = Path::thick_arc(rings[i].x, rings[i].y, sizes[i], 0, 2 * paint::PI, panel_art::RING_WIDTH);
			front.shadow(ring, 4.5f, 2.5f, rgb(0x000000, 0.85f));
			front.fill(ring, rgb(section.colour));
		}
	}

	// The parts of the line from a to b that lie outside all the circles.
	static std::vector<std::pair<paint::Point, paint::Point>> outside(paint::Point a, paint::Point b, const std::vector<paint::Point> &centres, const std::vector<float> &radii) {
		std::vector<std::pair<float, float>> parts = { { 0.0f, 1.0f } };
		const float dx = b.x - a.x, dy = b.y - a.y, square = dx * dx + dy * dy;
		for (size_t i = 0; i < centres.size(); i++) {
			const float ox = a.x - centres[i].x, oy = a.y - centres[i].y;
			const float half = ox * dx + oy * dy, apart = ox * ox + oy * oy - radii[i] * radii[i];
			const float root = half * half - square * apart;
			if (square <= 0 || root <= 0) {
				if (square <= 0 && apart < 0) {
					parts.clear();
				}
				continue;
			}
			const float enter = (-half - std::sqrt(root)) / square, leave = (-half + std::sqrt(root)) / square;
			std::vector<std::pair<float, float>> left;
			for (const auto &part : parts) {
				if (part.first < std::fmin(part.second, enter)) {
					left.push_back({ part.first, std::fmin(part.second, enter) });
				}
				if (std::fmax(part.first, leave) < part.second) {
					left.push_back({ std::fmax(part.first, leave), part.second });
				}
			}
			parts = left;
		}
		std::vector<std::pair<paint::Point, paint::Point>> pieces;
		for (const auto &part : parts) {
			pieces.push_back({ { a.x + dx * part.first, a.y + dy * part.first }, { a.x + dx * part.second, a.y + dy * part.second } });
		}
		return pieces;
	}

	void draw_menu(int current) {
		using paint::Path;
		using paint::rgb;
		const Box menu = menu_box(layout);
		const Path plate = Path::round_rect(menu.x, menu.y, menu.width, menu.height, 4);
		front.shadow(plate, 6, 14, rgb(0x000000, 0.8f));
		front.fill(plate, rgb(0x25272D));
		panel_art::bevel(front, menu.x, menu.y, menu.width, menu.height, true);
		for (int i = 0; i < synth::PRESET_COUNT; i++) {
			const Box row = menu_item(layout, i);
			if (i == hover) {
				front.fill_rect(row.x + 4, row.y, row.width - 8, row.height, rgb(0x3AA3FF, 0.35f));
			}
			paint::text(front, synth::PRESETS[i].name, row.x + 8, row.y + 13.4f, row.width - 16, 12.2f, false, rgb(i == current ? 0xC9A14F : 0xF0F1F4));
		}
	}
};

}
