// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
// GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
// The look of the panel: brushed metal, raised plates and metal knobs, all painted by code.
// Everything that never moves is painted once into one picture, the "backdrop". Light comes from the top left.
#pragma once

#include "paint.h"
#include "panel_layout.h"
#include "title_gt83.h"

namespace panel_art {

using paint::Canvas;
using paint::Colour;
using paint::Path;
using paint::Picture;
using paint::rgb;

inline constexpr float KNOB = 14, BIG_KNOB = 22;       // knob radius
inline constexpr float RING = 18.5f, BIG_RING = 28;    // radius of the coloured ring around it
inline constexpr float RING_WIDTH = 1.75f, BIG_RING_WIDTH = 2;

// Where a control's knob is centred.
inline paint::Point centre_of(const panel::Control &control) {
	return control.big ? paint::Point{ control.x + control.width / 2, control.y + 36 } : paint::Point{ control.x + panel::CELL_W / 2, control.y + 22 };
}

// The same "random" numbers every time, so the metal never changes.
struct Noise {
	uint32_t state = 0x2545F491u;
	float next() {    // -1..1
		state ^= state << 13;
		state ^= state >> 17;
		state ^= state << 5;
		return state / 2147483648.0f - 1.0f;
	}
};

// A turned-metal knob seen from above: two bright fans of reflection, fine circles from the lathe, a bevelled rim.
inline Picture knob_face(float radius, float base, float shine, float scale) {
	const int size = static_cast<int>(std::ceil(radius * 2 * scale));
	Picture face(size, size);
	Noise noise;
	float circles[128];
	for (float &c : circles) {
		c = noise.next();
	}
	for (int y = 0; y < size; y++) {
		for (int x = 0; x < size; x++) {
			const float dx = (x + 0.5f) / scale - radius, dy = (y + 0.5f) / scale - radius;
			const float away = std::sqrt(dx * dx + dy * dy);
			const float cover = std::max(0.0f, std::min((radius - away) * scale + 0.5f, 1.0f));
			if (cover <= 0) {
				continue;
			}
			const float angle = std::atan2(dy, dx), from_light = angle + 2.356f;    // the light: up and to the left
			const float fan = std::cos(2 * from_light);
			const float middle = std::min(away / (radius * 0.45f), 1.0f);
			float v = base + shine * middle * (fan > 0 ? fan * fan : -0.5f * fan * fan) + 0.05f * shine * std::cos(5 * angle + 1.3f)
					+ 0.035f * circles[static_cast<int>(away * 2.4f) % 128] - 0.05f * dy / radius;
			if (away > radius - 1.7f) {
				v = base + 0.32f * std::cos(from_light);
			}
			v = std::max(0.0f, std::min(v, 1.0f));
			auto byte = [cover](float value) { return static_cast<uint32_t>(std::min(value, 1.0f) * cover * 255.0f + 0.5f); };
			face.pixels[static_cast<size_t>(y) * size + x] = byte(1.0f) << 24 | byte(v * 0.98f) << 16 | byte(v) << 8 | byte(v * 1.05f);
		}
	}
	return face;
}

// The thin light and dark edges that make a shape stand out (top and left lit) or sink in (the other way round).
inline void bevel(Canvas &c, float x, float y, float w, float h, bool raised) {
	c.fill_rect(x + 2, y, w - 4, 1, rgb(raised ? 0xFFFFFF : 0x000000, raised ? 0.34f : 0.85f));
	c.fill_rect(x, y + 2, 1, h - 4, rgb(raised ? 0xFFFFFF : 0x000000, raised ? 0.16f : 0.6f));
	c.fill_rect(x + 2, y + h - 1, w - 4, 1, rgb(raised ? 0x000000 : 0xFFFFFF, raised ? 0.7f : 0.24f));
	c.fill_rect(x + w - 1, y + 2, 1, h - 4, rgb(raised ? 0x000000 : 0xFFFFFF, raised ? 0.5f : 0.12f));
}

// The name plate: the outlined letters in polished metal, standing a little off the chassis.
inline void title(Canvas &c, float x, float y, float cap) {
	Path path;
	auto px = [&](float v) { return x + v * cap; };
	auto py = [&](float v) { return y + v * cap; };
	for (const title_art::Step &s : title_art::STEPS) {
		if (s.kind == 'M') {
			path.move_to(px(s.at[0]), py(s.at[1]));
		} else if (s.kind == 'L') {
			path.line_to(px(s.at[0]), py(s.at[1]));
		} else if (s.kind == 'C') {
			path.cubic_to(px(s.at[0]), py(s.at[1]), px(s.at[2]), py(s.at[3]), px(s.at[4]), py(s.at[5]));
		} else if (s.kind == 'Q') {
			path.quad_to(px(s.at[0]), py(s.at[1]), px(s.at[2]), py(s.at[3]));
		}
	}
	c.shadow(path, 1.5f, 2.5f, rgb(0x000000, 0.85f));
	c.fade(path, y, y + cap, rgb(0xFFFFFF), rgb(0xAEB4C0));
}

// Horizontal brush strokes: light and dark streaks to lay over a colour, one number for each pixel.
inline std::vector<float> brush_streaks(int width, int height) {
	std::vector<float> streaks(static_cast<size_t>(width) * height);
	Noise noise;
	float row = 0, streak = 0;
	for (size_t i = 0; i < streaks.size(); i++) {
		if (i % width == 0) {
			row = noise.next();
			streak = noise.next();
		}
		streak = streak * 0.97f + noise.next() * 0.24f;
		streaks[i] = std::max(-1.0f, std::min(row * 0.55f + streak * 0.6f + noise.next() * 0.12f, 1.0f));
	}
	return streaks;
}

// Everything on the panel that never moves.
inline Canvas backdrop(const panel::Layout &layout, float scale) {
	using namespace panel;
	Canvas c(layout.width, layout.height, scale);

	const std::vector<float> streaks = brush_streaks(c.w, c.h);
	auto brush = [&](const Path &shape, float strength) {
		c.fill_with(c.mask(shape), [&](float x, float y) {
			const int i = std::min(c.w - 1, static_cast<int>(x * scale)), j = std::min(c.h - 1, static_cast<int>(y * scale));
			const float n = streaks[static_cast<size_t>(j) * c.w + i];
			const float light = n > 0 ? 1.0f : 0.0f;
			return Colour{ light, light, light, std::fabs(n) * strength };
		});
	};

	// The chassis.
	const Path all = Path::rect(0, 0, layout.width, layout.height);
	c.fade(all, 0, layout.height, rgb(0x3C3F46), rgb(0x1D1E23));
	brush(all, 0.12f);
	title(c, MARGIN + ROW_LABEL, 13, 18);    // lined up with the left edge of the first plates
	// The legal notice the licence asks to stay on screen (ADDITIONAL_TERMS.md). The font here has plain ASCII only.
	const std::string notice = "Originally created by Tamas Greguricz   |   Copyright 2026   |   free software under AGPL-3.0, no warranty   |   github.com/tomgreg83/hangszer";
	const float after = MARGIN + ROW_LABEL + title_art::WIDTH * 18 + 18;
	paint::text(c, notice, after, 31, paint::text_width(paint::HEROS_REGULAR, notice, 9.5f, 0.01f) + 2, 9.5f, false, rgb(0x9AA0AB));
	for (int r = 0; r < 2; r++) {
		paint::text(c, r == 0 ? "I" : "II", MARGIN - 5, HEADER + r * ROW + SECTION_TITLE + CELL_H + GRAPH_EXTRA / 2 + 9, 24, 22, true, rgb(0xC4C8D1));
	}
	paint::text(c, "I+II", MARGIN - 9, HEADER + 2 * ROW + SHARED_ROW + SECTION_TITLE + 33, 34, 13, true, rgb(0xC4C8D1));

	// The raised button that shows the preset, and its label.
	const float bx = layout.width - MARGIN - 180;
	paint::text(c, "PRESETS", bx - 84, 26.4f, 78, 12, true, rgb(0xC4C8D1), 0.06f);
	const Path button = Path::round_rect(bx, 9, 180, 26, 3);
	c.shadow(button, 2, 4, rgb(0x000000, 0.65f));
	c.fade(button, 9, 35, rgb(0x585D68), rgb(0x31343B));
	brush(button, 0.10f);
	bevel(c, bx, 9, 180, 26, true);
	for (float way : { -1.0f, 1.0f }) {    // the two little arrows
		const float x = bx + 166, y = 22 + way * 3;
		c.fill(Path::stroke({ { x - 3, y }, { x, y + way * 3 }, { x + 3, y } }, 1.4f), rgb(0xE6E9EF));
	}

	// One raised plate per section.
	for (const Section &section : layout.sections) {
		const float x = section.x, y = section.y - 4, w = section.width, h = SECTION_TITLE + section.height + 10;
		const Path outline = Path::round_rect(x, y, w, h, 3);
		c.shadow(outline, 3, 6, rgb(0x000000, 0.65f));
		c.fade(outline, y, y + h, rgb(0x4A4E57), rgb(0x2A2C32));
		brush(outline, 0.10f);
		bevel(c, x, y, w, h, true);

		paint::text(c, section.title, section.x, section.y + 9.8f, section.width, 11.4f, true, rgb(section.colour), 0.06f);
	}

	// Knob bodies, their grooves and names.
	const Picture dark = knob_face(KNOB, 0.25f, 0.17f, scale), bright = knob_face(KNOB, 0.70f, 0.27f, scale), master = knob_face(BIG_KNOB, 0.55f, 0.38f, scale);
	for (const Control &control : layout.controls) {
		const paint::Point centre = centre_of(control);
		if (!synth::is_switch(control.id)) {
			const float radius = control.big ? BIG_KNOB : KNOB;
			c.fill(Path::thick_arc(centre.x, centre.y, control.big ? BIG_RING : RING, 0.75f * paint::PI, 2.25f * paint::PI, control.big ? BIG_RING_WIDTH : RING_WIDTH), rgb(0x08090B, 0.85f));
			c.shadow(Path::circle(centre.x, centre.y, radius), control.big ? 4 : 3, control.big ? 6 : 4, rgb(0x000000, 0.75f));
			c.fill(Path::circle(centre.x, centre.y, radius + 0.5f), rgb(0x101114));
			c.draw(control.big ? master : control.bright ? bright : dark, centre.x - radius, centre.y - radius);
		}
		if (control.big) {
			paint::text(c, control.label, control.x, control.y + 81.5f, control.width, 13.6f, true, rgb(0xF2F3F5));
		} else {
			paint::text(c, control.label, control.x - 2, control.y + 53, CELL_W + 4, 10.5f, false, rgb(0xF0F1F4));
		}
	}
	return c;
}

}
