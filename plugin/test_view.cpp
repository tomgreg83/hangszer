// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
// GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
// Checks the panel's drawing and mouse behaviour, the part every system shares, with made-up knobs and mouse moves.
// No window is opened. It writes what it drew to bin/panel_view.bmp.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

#include "panel_view.h"

static int failed = 0;
static void expect(const char *name, bool ok, double value = 0) {
	std::printf("%s  %s   %.3f\n", ok ? "PASS" : "FAIL", name, value);
	failed += ok ? 0 : 1;
}

struct Fake {
	float knobs[synth::PARAM_COUNT];
	int preset = 0, grabs = 0, releases = 0;
};

static panel::Owner owner_of(Fake &fake) {
	return { &fake,
		[](void *c, int id) { return static_cast<Fake *>(c)->knobs[id]; },
		[](void *c, int) { static_cast<Fake *>(c)->grabs++; },
		[](void *c, int id, float position) { static_cast<Fake *>(c)->knobs[id] = position; },
		[](void *c, int) { static_cast<Fake *>(c)->releases++; },
		[](void *c) { return static_cast<Fake *>(c)->preset; },
		[](void *c, int index) { static_cast<Fake *>(c)->preset = index; } };
}

static void start_as(Fake &fake, int preset) {
	for (int i = 0; i < synth::PARAM_COUNT; i++) {
		fake.knobs[i] = synth::to_position(i, synth::PRESETS[preset].values[i]);
	}
	fake.preset = preset;
}

static double since(std::chrono::steady_clock::time_point from) {
	return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
}

static void write_bmp(const char *path, const paint::Picture &p) {
	FILE *file = std::fopen(path, "wb");
	if (!file) {
		return;
	}
	const uint32_t size = 54 + p.w * p.h * 4;
	uint8_t head[54] = { 'B', 'M' };
	auto put = [&](int at, uint32_t v) {
		for (int i = 0; i < 4; i++) {
			head[at + i] = static_cast<uint8_t>(v >> (8 * i));
		}
	};
	put(2, size);
	put(10, 54);
	put(14, 40);
	put(18, p.w);
	put(22, static_cast<uint32_t>(-p.h));
	head[26] = 1;
	head[28] = 32;
	std::fwrite(head, 1, 54, file);
	std::fwrite(p.pixels.data(), 4, p.pixels.size(), file);
	std::fclose(file);
}

int main() {
	std::setvbuf(stdout, nullptr, _IONBF, 0);    // a crash must not swallow the lines before it
	using namespace synth;
	Fake fake;
	start_as(fake, 1);
	auto from = std::chrono::steady_clock::now();
	panel::View view(owner_of(fake), 2.0f);
	const double painting = since(from);
	const panel::Layout &layout = view.layout;
	expect("the panel is painted quickly (ms)", painting < 3000, painting);
	expect("the first look draws it", view.render());
	expect("...and nothing is redrawn while nothing changes", !view.render());
	write_bmp("bin/panel_view.bmp", view.picture());

	// The first knob: drag it all the way down, double-click it, then a fine drag.
	const panel::Control &saw = layout.controls[0];
	const float x = saw.x + panel::CELL_W / 2, y = saw.y + 22;
	view.mouse_down(x, y, 1, false);
	view.mouse_move(x, y + 400, false);
	view.mouse_up();
	expect("dragging down turns a knob down", fake.knobs[saw.id] == 0, fake.knobs[saw.id]);
	expect("the host is told it was grabbed and let go", fake.grabs == 1 && fake.releases == 1);
	view.mouse_down(x, y, 2, false);
	expect("double-clicking puts it back", std::fabs(fake.knobs[saw.id] - default_position(saw.id)) < 1e-6, fake.knobs[saw.id]);
	expect("...and lets go of it", fake.grabs == fake.releases);
	fake.knobs[saw.id] = 0.5f;
	view.mouse_down(x, y, 1, true);
	view.mouse_move(x, y - 90, true);
	view.mouse_up();
	expect("with Shift a drag turns a fifth as far", std::fabs(fake.knobs[saw.id] - 0.6f) < 1e-4, fake.knobs[saw.id]);

	// Scrolling over it, as a Surface Dial does.
	fake.knobs[saw.id] = 0.5f;
	fake.grabs = fake.releases = 0;
	for (int i = 0; i < 36; i++) {
		view.wheel(x, y, 5);
	}
	expect("scrolling over a knob turns it, 1800 points for all of it", std::fabs(fake.knobs[saw.id] - 0.6f) < 1e-4, fake.knobs[saw.id]);
	expect("...as one move for the host", fake.grabs == 1 && fake.releases == 0, fake.grabs);
	view.wheel(x, y, -5000);
	expect("...and stops at the end", fake.knobs[saw.id] == 0, fake.knobs[saw.id]);
	const panel::Control &next = layout.controls[1];
	view.wheel(next.x + panel::CELL_W / 2, next.y + 22, 5);
	expect("moving on to another knob lets go of the first", fake.grabs == 2 && fake.releases == 1, fake.releases);
	view.wheel_end();
	view.wheel_end();
	expect("...and the end of scrolling lets go once", fake.releases == 2, fake.releases);
	view.wheel(1, 1, 5);
	expect("scrolling beside the knobs does nothing", fake.grabs == 2);

	for (const panel::Control &c : layout.controls) {
		if (c.id == GLIDE_STEPS) {
			view.wheel(c.x + panel::CELL_W / 2, c.y + 22, 5);
			const float right = fake.knobs[c.id];
			view.wheel(c.x + panel::CELL_W / 2, c.y + 22, -5);
			view.wheel_end();
			expect("scrolling over a switch: right is on, left is off", right == 1 && fake.knobs[c.id] == 0, right);
			view.mouse_down(c.x + panel::CELL_W / 2, c.y + 22, 1, false);
			view.mouse_up();
			const float once = fake.knobs[c.id];
			view.mouse_down(c.x + panel::CELL_W / 2, c.y + 22, 1, false);
			view.mouse_up();
			expect("clicking a switch flips it, and back", once == 1 && fake.knobs[c.id] == 0, once);
		}
	}

	// The graphs: take the sustain point and pull it right and down.
	for (const panel::Section &section : layout.sections) {
		if (section.graph == panel::VOLUME_GRAPH && section.layer == 0) {
			std::vector<panel::GraphHandle> handles;
			const panel::Box box = panel::graph_box(section);
			panel::graph_points(section.graph, 0, [&](int id) { return fake.knobs[id]; }, &handles);
			for (const panel::GraphHandle &h : handles) {
				if (h.x_id == DECAY) {
					const float decay = fake.knobs[DECAY], sustain = fake.knobs[SUSTAIN];
					const float px = box.x + h.at.x * box.width, py = box.y + (1 - h.at.y) * box.height;
					view.mouse_down(px, py, 1, false);
					view.mouse_move(px + 10, py + 10, false);
					view.mouse_up();
					expect("dragging a graph's point turns both its knobs", fake.knobs[DECAY] > decay && fake.knobs[SUSTAIN] < sustain, fake.knobs[SUSTAIN]);
				}
			}
		}
	}

	// The preset menu.
	auto click = [&](const panel::Box &box) {
		view.mouse_down(box.x + box.width / 2, box.y + box.height / 2, 1, false);
		view.mouse_up();
		view.render();
	};
	fake.knobs[MASTER_GAIN] = 0.3f;
	fake.knobs[ARP_MODE] = 0.4f;
	click(panel::preset_button(layout));
	write_bmp("bin/panel_menu.bmp", view.picture());
	click(panel::menu_item(layout, 3));
	expect("picking from the menu sets the preset", fake.preset == 3 && std::fabs(fake.knobs[LP_CUTOFF] - to_position(LP_CUTOFF, PRESETS[3].values[LP_CUTOFF])) < 1e-6, fake.preset);
	expect("...and leaves loudness and the arpeggiator alone", fake.knobs[MASTER_GAIN] == 0.3f && fake.knobs[ARP_MODE] == 0.4f);
	const float before = fake.knobs[saw.id];
	click(panel::preset_button(layout));
	view.mouse_down(x, y, 1, false);
	view.mouse_move(x, y + 100, false);
	view.mouse_up();
	expect("a click outside the open menu only closes it", fake.knobs[saw.id] == before && fake.preset == 3);
	const panel::Box menu = panel::menu_box(layout);
	expect("the whole menu fits on the panel", menu.x >= 0 && menu.y + menu.height <= layout.height, menu.y + menu.height);

	// Only what changed is redrawn. That must give the same picture as drawing everything afresh.
	view.render();
	for (int i = 0; i < PARAM_COUNT; i += 3) {
		fake.knobs[i] = clamp01(fake.knobs[i] + 0.31f > 1 ? fake.knobs[i] - 0.43f : fake.knobs[i] + 0.31f);
	}
	fake.preset = 2;
	from = std::chrono::steady_clock::now();
	view.render();
	const double again = since(from);
	panel::View fresh(owner_of(fake), 2.0f);
	fresh.render();
	size_t differ = 0;
	for (size_t i = 0; i < fresh.picture().pixels.size(); i++) {
		differ += fresh.picture().pixels[i] != view.picture().pixels[i];
	}
	expect("redrawing only what changed matches drawing afresh (pixels off)", differ == 0, static_cast<double>(differ));
	expect("...and is quick (ms)", again < 120, again);

	std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
	return failed ? 1 : 0;
}
