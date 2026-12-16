// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
// GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
// Headless check of the plug-in's panel: no window is opened. It draws the panel into a picture (bin/panel.png),
// turns a knob with made-up mouse events and checks that the host is told about it.
#import <Cocoa/Cocoa.h>
#include <clap/clap.h>
#include <dlfcn.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "panel_view.h"
#include "../engine/presets.h"

static int failed = 0;
static void expect(const char *name, bool ok, double value = 0) {
	std::printf("%s  %s   %.3f\n", ok ? "PASS" : "FAIL", name, value);
	failed += ok ? 0 : 1;
}

struct Told { uint16_t type; int id; double value; };
static std::vector<Told> told;
static bool push(const clap_output_events_t *, const clap_event_header_t *h) {
	if (h->type == CLAP_EVENT_PARAM_VALUE) {
		const auto *e = reinterpret_cast<const clap_event_param_value_t *>(h);
		told.push_back({ h->type, static_cast<int>(e->param_id), e->value });
	} else {
		told.push_back({ h->type, static_cast<int>(reinterpret_cast<const clap_event_param_gesture_t *>(h)->param_id), 0 });
	}
	return true;
}
static uint32_t no_events(const clap_input_events_t *) { return 0; }
static const clap_event_header_t *no_event(const clap_input_events_t *, uint32_t) { return nullptr; }

static NSEvent *mouse(NSEventType type, NSView *view, float x, float y) {
	return [NSEvent mouseEventWithType:type location:[view convertPoint:NSMakePoint(x, y) toView:nil] modifierFlags:0 timestamp:0 windowNumber:0 context:nil eventNumber:0 clickCount:1 pressure:1];
}

int main(int argc, char **argv) {
	@autoreleasepool {
		[NSApplication sharedApplication];
		void *library = dlopen(argc > 1 ? argv[1] : "", RTLD_NOW);
		if (!library) {
			std::printf("FAIL  could not load: %s\n", dlerror());
			return 1;
		}
		const auto *entry = static_cast<const clap_plugin_entry_t *>(dlsym(library, "clap_entry"));
		entry->init(argv[1]);
		const auto *factory = static_cast<const clap_plugin_factory_t *>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
		clap_host_t host = {};
		host.clap_version = CLAP_VERSION_INIT;
		host.get_extension = [](const clap_host_t *, const char *) -> const void * { return nullptr; };
		const clap_plugin_t *plugin = factory->create_plugin(factory, &host, factory->get_plugin_descriptor(factory, 0)->id);
		plugin->init(plugin);
		const auto *gui = static_cast<const clap_plugin_gui_t *>(plugin->get_extension(plugin, CLAP_EXT_GUI));
		const auto *params = static_cast<const clap_plugin_params_t *>(plugin->get_extension(plugin, CLAP_EXT_PARAMS));
		expect("the plug-in offers a Mac panel", gui && gui->is_api_supported(plugin, CLAP_WINDOW_API_COCOA, false) && gui->create(plugin, CLAP_WINDOW_API_COCOA, false));

		uint32_t width = 0, height = 0;
		gui->get_size(plugin, &width, &height);
		expect("the panel fits a laptop screen (width)", width > 800 && width < 1400, width);
		expect("...and in height", height > 300 && height < 820, height);

		const panel::Layout layout = panel::make_layout();
		std::vector<int> seen(synth::PARAM_COUNT, 0);
		bool apart = true;
		for (size_t i = 0; i < layout.controls.size(); i++) {
			seen[layout.controls[i].id]++;
			for (size_t j = i + 1; j < layout.controls.size(); j++) {
				apart = apart && (std::fabs(layout.controls[i].x - layout.controls[j].x) >= panel::CELL_W || std::fabs(layout.controls[i].y - layout.controls[j].y) >= panel::CELL_H);
			}
		}
		bool once = true;
		for (int count : seen) {
			once = once && count == 1;
		}
		expect("every control is on the panel exactly once", once, layout.controls.size());
		expect("no two knobs overlap", apart);

		// The graphs stay inside their box whatever the sliders say, and show the sustain level.
		bool inside = true;
		for (float at : { 0.0f, 1.0f }) {
			for (auto kind : { panel::VOLUME_GRAPH, panel::SWEEP_GRAPH }) {
				for (const panel::GraphPoint &p : panel::graph_points(kind, synth::LAYER_SIZE, [&](int) { return at; })) {
					inside = inside && p.x >= 0 && p.x <= 1.0001f && p.y >= -0.0001f && p.y <= 1.0001f;
				}
			}
		}
		expect("the graphs stay in their boxes at the extremes", inside);
		const auto shape = panel::graph_points(panel::VOLUME_GRAPH, 0, [](int id) { return id == synth::SUSTAIN ? 0.3f : 0.5f; });
		expect("the volume graph shows the sustain level", std::fabs(shape[shape.size() - 17].y - 0.3f) < 0.001f, shape[shape.size() - 17].y);

		NSView *parent = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, width, height)];
		clap_window_t window = {};
		window.api = CLAP_WINDOW_API_COCOA;
		window.cocoa = (__bridge void *)parent;
		gui->set_parent(plugin, &window);
		gui->show(plugin);
		expect("the panel sits inside the host's window", parent.subviews.count == 1);
		NSView *view = parent.subviews.firstObject;

		NSBitmapImageRep *picture = [view bitmapImageRepForCachingDisplayInRect:view.bounds];
		[view cacheDisplayInRect:view.bounds toBitmapImageRep:picture];
		[[picture representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@"bin/panel.png" atomically:YES];

		// Drag the first knob (Saw, layer 1) down, all the way.
		const panel::Control &saw = layout.controls[0];
		const float x = saw.x + panel::CELL_W / 2, y = saw.y + 22;
		[view mouseDown:mouse(NSEventTypeLeftMouseDown, view, x, y)];
		[view mouseDragged:mouse(NSEventTypeLeftMouseDragged, view, x, y + 400)];
		[view mouseUp:mouse(NSEventTypeLeftMouseUp, view, x, y + 400)];
		double value = -1;
		params->get_value(plugin, saw.id, &value);
		expect("dragging down turns the knob down", value == 0.0, value);

		clap_input_events_t in = { nullptr, no_events, no_event };
		clap_output_events_t out = { nullptr, push };
		params->flush(plugin, &in, &out);
		expect("the host is told: grabbed, moved, let go",
				told.size() == 3 && told[0].type == CLAP_EVENT_PARAM_GESTURE_BEGIN && told[1].type == CLAP_EVENT_PARAM_VALUE && told[1].id == saw.id && told[1].value == 0.0 && told[2].type == CLAP_EVENT_PARAM_GESTURE_END,
				told.size());

		// The scroll that the Surface Dial app sends, over the same knob. Without a window, places are the screen's.
		const NSPoint place = [view convertPoint:NSMakePoint(x, y) toView:nil];
		CGEventRef scroll = CGEventCreateScrollWheelEvent(nullptr, kCGScrollEventUnitPixel, 1, 180);
		CGEventSetLocation(scroll, CGPointMake(place.x, NSMaxY(NSScreen.screens.firstObject.frame) - place.y));
		[view scrollWheel:[NSEvent eventWithCGEvent:scroll]];
		CFRelease(scroll);
		params->get_value(plugin, saw.id, &value);
		expect("scrolling up over a knob turns it up", std::fabs(value - 0.1) < 1e-4, value);
		[NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.5]];
		told.clear();
		params->flush(plugin, &in, &out);
		expect("...and lets go of it a moment later", told.size() == 3 && told[0].type == CLAP_EVENT_PARAM_GESTURE_BEGIN && told[2].type == CLAP_EVENT_PARAM_GESTURE_END, told.size());

		// The points on the graphs. Where is a given one on the panel now?
		auto knob_at = [&](int id) {
			double v = 0;
			params->get_value(plugin, id, &v);
			return static_cast<float>(v);
		};
		auto point = [&](panel::GraphKind kind, int x_id, int y_id) {
			for (const panel::Section &section : layout.sections) {
				std::vector<panel::GraphHandle> handles;
				const panel::Box box = panel::graph_box(section);
				if (section.graph == kind) {
					panel::graph_points(kind, section.layer, knob_at, &handles);
				}
				for (const panel::GraphHandle &h : handles) {
					if (h.x_id == x_id && h.y_id == y_id) {
						return NSMakePoint(box.x + h.at.x * box.width, box.y + (1 - h.at.y) * box.height);
					}
				}
			}
			return NSMakePoint(-100, -100);
		};
		auto drag = [&](NSPoint from, float right, float down) {
			[view mouseDown:mouse(NSEventTypeLeftMouseDown, view, from.x, from.y)];
			[view mouseDragged:mouse(NSEventTypeLeftMouseDragged, view, from.x + right, from.y + down)];
			[view mouseUp:mouse(NSEventTypeLeftMouseUp, view, from.x + right, from.y + down)];
		};
		using namespace synth;
		told.clear();
		NSPoint from = point(panel::VOLUME_GRAPH, DECAY, SUSTAIN);
		const float decay = knob_at(DECAY), sustain = knob_at(SUSTAIN);
		drag(from, 10, 20);
		params->flush(plugin, &in, &out);
		NSPoint now = point(panel::VOLUME_GRAPH, DECAY, SUSTAIN);
		expect("dragging the sustain point right and down turns decay up and sustain down", knob_at(DECAY) > decay && knob_at(SUSTAIN) < sustain, knob_at(SUSTAIN));
		expect("...and the point stays under the mouse", std::fabs(now.x - from.x - 10) < 0.5 && std::fabs(now.y - from.y - 20) < 0.5, now.x - from.x);
		int grabs = 0, releases = 0;
		for (const Told &t : told) {
			grabs += t.type == CLAP_EVENT_PARAM_GESTURE_BEGIN;
			releases += t.type == CLAP_EVENT_PARAM_GESTURE_END;
		}
		expect("the host is told about both knobs", grabs == 2 && releases == 2, told.size());

		const float attack = knob_at(ATTACK_2), other = knob_at(ATTACK);
		drag(point(panel::VOLUME_GRAPH, ATTACK_2, -1), 8, 30);
		expect("layer 2's graph turns layer 2's knob", knob_at(ATTACK_2) > attack && knob_at(ATTACK) == other, knob_at(ATTACK_2));

		const float peak = knob_at(SWEEP_PEAK), rise = knob_at(SWEEP_ATTACK);
		drag(point(panel::SWEEP_GRAPH, SWEEP_ATTACK, SWEEP_PEAK), -10, -6);
		expect("dragging the sweep's peak turns peak and rise", knob_at(SWEEP_PEAK) > peak && knob_at(SWEEP_ATTACK) < rise, knob_at(SWEEP_PEAK));
		drag(point(panel::SWEEP_GRAPH, -1, SWEEP_START), 0, 200);
		expect("dragging its first point down turns Start all the way down", knob_at(SWEEP_START) == 0, knob_at(SWEEP_START));
		const float fall = knob_at(SWEEP_RELEASE);
		drag(point(panel::SWEEP_GRAPH, SWEEP_RELEASE, SWEEP_START), 10, 0);
		expect("dragging its last point sideways turns Fall", knob_at(SWEEP_RELEASE) > fall, knob_at(SWEEP_RELEASE));

		for (const panel::Control &c : layout.controls) {
			if (c.id == GLIDE_STEPS) {
				const NSPoint at = NSMakePoint(c.x + panel::CELL_W / 2, c.y + 22);
				drag(at, 0, 0);
				const float once = knob_at(GLIDE_STEPS);
				drag(at, 0, 0);
				expect("clicking the Slide switch flips it, and back", once == 1 && knob_at(GLIDE_STEPS) == 0, once);
			}
		}

		// The master gain: turn it down, then pick a ready-made sound.
		drag(NSMakePoint(layout.controls.back().x + layout.controls.back().width / 2, layout.controls.back().y + 36), 0, 60);
		const float quiet = knob_at(MASTER_GAIN);
		expect("the master gain knob is the big one", layout.controls.back().id == MASTER_GAIN && layout.controls.back().big && quiet < to_position(MASTER_GAIN, 0), quiet);
		auto click = [&](const panel::Box &box) { drag(NSMakePoint(box.x + box.width / 2, box.y + box.height / 2), 0, 0); };
		auto pick = [&](int i) {    // open the menu, click a name
			click(panel::preset_button(layout));
			click(panel::menu_item(layout, i));
		};
		pick(1);
		expect("a ready-made sound changes the knobs but not the loudness", knob_at(MASTER_GAIN) == quiet && std::fabs(knob_at(LP_CUTOFF) - to_position(LP_CUTOFF, PRESETS[1].values[LP_CUTOFF])) < 1e-5, knob_at(MASTER_GAIN));
		// The plug-in remembers the preset picked, and a saved project brings it back.
		const auto *state = static_cast<const clap_plugin_state_t *>(plugin->get_extension(plugin, CLAP_EXT_STATE));
		static std::string saved;
		static size_t read_at = 0;
		clap_ostream_t to_project = { nullptr, [](const clap_ostream_t *, const void *data, uint64_t size) -> int64_t {
			saved.append(static_cast<const char *>(data), size);
			return static_cast<int64_t>(size);
		} };
		clap_istream_t from_project = { nullptr, [](const clap_istream_t *, void *data, uint64_t size) -> int64_t {
			const size_t take = std::min<size_t>(size, saved.size() - read_at);
			std::memcpy(data, saved.data() + read_at, take);
			read_at += take;
			return static_cast<int64_t>(take);
		} };
		auto named = [&]() {    // the preset name a project saved now would hold
			saved.clear();
			state->save(plugin, &to_project);
			return std::string(saved.c_str() + 8 + 4 * PARAM_COUNT);
		};
		expect("the plug-in knows the preset picked", named() == PRESETS[1].name);
		drag(point(panel::VOLUME_GRAPH, DECAY, SUSTAIN), 0, -40);
		expect("...also after turning a knob", named() == PRESETS[1].name);
		const std::string project = saved;
		pick(3);
		saved = project;
		read_at = 0;
		state->load(plugin, &from_project);
		expect("a saved project brings the name back", named() == PRESETS[1].name);
		saved = project.substr(0, 8 + 4 * PARAM_COUNT);    // as saved before the name was added
		read_at = 0;
		const bool loaded = state->load(plugin, &from_project);
		expect("a project saved without a name still loads, and shows none", loaded && named().empty());

		// Back to the starting sound for the picture.
		pick(1);

		picture = [view bitmapImageRepForCachingDisplayInRect:view.bounds];
		[view cacheDisplayInRect:view.bounds toBitmapImageRep:picture];
		[[picture representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@"bin/panel_dragged.png" atomically:YES];

		gui->hide(plugin);
		gui->destroy(plugin);
		expect("closing the panel removes it", parent.subviews.count == 0);
		plugin->destroy(plugin);
		entry->deinit();
	}
	std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
	return failed ? 1 : 0;
}
