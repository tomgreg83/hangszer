#pragma once
#include <cmath>
#include <vector>

#include "../engine/params.h"

// Where everything sits on the plug-in's panel. Plain C++, so a Windows or Linux panel can use the same layout.
// Two rows, one per layer, each split into sections of round knobs, two lines high. The sections with a graph have
// it on the upper line. Three single-line rows hold the controls both layers share.
namespace panel {

inline constexpr float MARGIN = 16, HEADER = 44, ROW_LABEL = 26, GAP = 12;
inline constexpr float CELL_W = 52, CELL_H = 74, SECTION_TITLE = 20;
inline constexpr float GRAPH_EXTRA = 32;    // added height, so the graphs have room to be dragged in
inline constexpr float ROW = SECTION_TITLE + 2 * CELL_H + GRAPH_EXTRA + 16;
inline constexpr float SHARED_ROW = SECTION_TITLE + CELL_H + 16;

enum GraphKind { NONE, VOLUME_GRAPH, SWEEP_GRAPH };    // the shape, drawn above the knobs, with points to drag

struct Control {
	int id;
	const char *label;
	float x, y;    // top left of the knob's cell
	int section;
	float width = CELL_W, height = CELL_H;
	bool bright = false;    // a silver knob: one you reach for while playing
	bool big = false;       // the master gain
};

struct Section {
	const char *title;
	int colour;    // 0xRRGGBB
	float x, y, width;
	GraphKind graph;
	int layer;    // 0, or LAYER_SIZE for layer 2: added to a layer 1 id
	float height;    // below the title
};

struct Layout {
	std::vector<Control> controls;
	std::vector<Section> sections;
	float width = 0, height = 0;
};

inline Layout make_layout() {
	using namespace synth;
	struct Item { int id; const char *label; int column, line; };
	struct Group { const char *title; int colour; int columns; std::vector<Item> items; GraphKind graph = NONE; int at = 0; };
	const int SOURCE = 0xFFA21F, PULSE = 0xF2D313, FILTER = 0x14DDB0, SWEEP = 0xFF3F5E, LOUD = 0x9B78FF, TOUCH = 0x5BE03A, SHARED = 0x3BA5FF, RING = 0xFF4FCB;
	auto layer = [&](int at, int pwm_speed, int pwm_depth, int touch) {
		return std::vector<Group>{
			{ "SOURCE", SOURCE, 3, { { at + SAW, "Saw", 0, 0 }, { at + SQUARE, "Square", 1, 0 }, { at + SINE, "Sine", 2, 0 }, { at + NOISE, "Noise", 0, 1 }, { at + PULSE_WIDTH, "Width", 1, 1 }, { at ? TRIANGLE_2 : TRIANGLE, "Triangle", 2, 1 } } },
			{ "PWM", PULSE, 1, { { pwm_speed, "Speed", 0, 0 }, { pwm_depth, "Depth", 0, 1 } } },
			{ "FILTER", FILTER, 3, { { at + LP_CUTOFF, "Lo cut", 0, 0 }, { at + LP_RESONANCE, "Lo reso", 1, 0 }, { at + HP_CUTOFF, "Hi cut", 0, 1 }, { at + HP_RESONANCE, "Hi reso", 1, 1 }, { at ? SLOPE_2 : SLOPE, "Slope", 2, 0 } } },
			{ "SWEEP", SWEEP, 5, { { at + SWEEP_START, "Start", 0, 1 }, { at + SWEEP_PEAK, "Peak", 1, 1 }, { at + SWEEP_ATTACK, "Rise", 2, 1 }, { at + SWEEP_DECAY, "Settle", 3, 1 }, { at + SWEEP_RELEASE, "Fall", 4, 1 } }, SWEEP_GRAPH, at },
			{ "VOLUME", LOUD, 5, { { at + ATTACK, "Attack", 0, 1 }, { at + DECAY, "Decay", 1, 1 }, { at + SUSTAIN, "Sustain", 2, 1 }, { at + RELEASE, "Release", 3, 1 }, { at + VOLUME, "Level", 4, 1 } }, VOLUME_GRAPH, at },
			{ "TOUCH", TOUCH, 2, { { touch + HIT_BRIGHT, "Hit tone", 0, 0 }, { touch + HIT_LOUD, "Hit loud", 0, 1 }, { touch + PRESS_BRIGHT, "Press tone", 1, 0 }, { touch + PRESS_LOUD, "Press loud", 1, 1 } } },
		};
	};
	std::vector<Group> rows[5] = { layer(0, PWM_SPEED, PWM_DEPTH, 0), layer(LAYER_SIZE, PWM_SPEED_2, PWM_DEPTH_2, TOUCH_SIZE), {}, {}, {} };
	rows[0].push_back({ "PITCH", SHARED, 2, { { BEND_RANGE, "Wheel", 0, 0 }, { OCTAVE_1, "Octave", 1, 0 }, { FIFTH, "Fifth", 1, 1 } } });
	rows[1].push_back({ "PITCH", SHARED, 2, { { DETUNE, "Detune", 0, 0 }, { OCTAVE_2, "Octave", 1, 0 }, { FIFTH_2, "Fifth", 1, 1 } } });
	rows[2] = {
		{ "LFO", SHARED, 6, { { LFO_SPEED, "Speed", 0, 0 }, { LFO_PITCH, "Pitch", 1, 0 }, { LFO_FILTER, "Filter", 2, 0 }, { LFO_VOLUME, "Volume", 3, 0 }, { LFO_SHAPE, "Shape", 4, 0 }, { LFO_OWN, "Per note", 5, 0 } } },
		{ "CHORUS", SHARED, 3, { { CHORUS, "Amount", 0, 0 }, { CHORUS_SPEED, "Speed", 1, 0 }, { CHORUS_DEPTH, "Depth", 2, 0 } } },
		{ "TREMOLO", SHARED, 3, { { TREMOLO, "Amount", 0, 0 }, { TREMOLO_SPEED, "Speed", 1, 0 }, { TREMOLO_WIDTH, "Sides", 2, 0 } } },
		{ "PAN", SHARED, 5, { { PAN_SWEEP, "Sweep", 0, 0 }, { PAN_SPEED, "Speed", 1, 0 }, { PAN_SPREAD, "Layers", 2, 0 }, { PAN_OWN, "Per note", 3, 0 }, { PRESS_PAN, "Press", 4, 0 } } },
		{ "RING MOD", RING, 5, { { RING_MIX, "Amount", 0, 0 }, { RING_SPEED, "Speed", 1, 0 }, { RING_DEPTH, "Sweep", 2, 0 }, { RING_ATTACK, "Rise", 3, 0 }, { RING_DECAY, "Fall", 4, 0 } } },
	};
	rows[3] = {
		{ "PLAYING HARDER", TOUCH, 4, { { HIT_BEND, "Hit bend", 0, 0 }, { PRESS_SPEED, "LFO speed", 1, 0 }, { PRESS_VIBRATO, "Vibrato", 2, 0 }, { PRESS_WAH, "Wah", 3, 0 } } },
		{ "VOICE DIFFERENCES", SOURCE, 6, { { VARY_PITCH, "Pitch", 0, 0 }, { VARY_WIDTH, "Width", 1, 0 }, { VARY_CUTOFF, "Cut-off", 2, 0 }, { VARY_RESO, "Reso", 3, 0 }, { VARY_TIMES, "Times", 4, 0 }, { VARY_TOUCH, "Touch", 5, 0 } } },
		{ "UNISON", SOURCE, 2, { { UNISON, "Voices", 0, 0 }, { UNISON_DETUNE, "Detune", 1, 0 } } },
		{ "KEYBOARD", FILTER, 4, { { LOW_BRIGHT, "Low tone", 0, 0 }, { HIGH_BRIGHT, "High tone", 1, 0 }, { LOW_LOUD, "Low loud", 2, 0 }, { HIGH_LOUD, "High loud", 3, 0 } } },
		{ "MORE", PULSE, 3, { { WAVE_CURVE, "Curve", 0, 0 }, { SUSTAIN_MODE, "Sustain", 1, 0 }, { PEDAL_WAH, "Pedal wah", 2, 0 } } },
		{ "GLIDE", RING, 2, { { GLIDE, "Time", 0, 0 }, { GLIDE_STEPS, "Slide", 1, 0 } } },
	};
	rows[4] = {
		{ "ECHO", LOUD, 6, { { ECHO, "Amount", 0, 0 }, { ECHO_TIME, "Time", 1, 0 }, { ECHO_REPEATS, "Repeats", 2, 0 }, { ECHO_TONE, "Tone", 3, 0 }, { ECHO_WOBBLE, "Wobble", 4, 0 }, { ECHO_SIDES, "Sides", 5, 0 } } },
		{ "REVERB", LOUD, 4, { { REVERB, "Amount", 0, 0 }, { REVERB_LENGTH, "Length", 1, 0 }, { REVERB_TONE, "Tone", 2, 0 }, { REVERB_GAP, "Gap", 3, 0 } } },
		{ "ANALOG", SOURCE, 4, { { DRIVE, "Drive", 0, 0 }, { BASS, "Bass", 1, 0 }, { WARMTH, "Warmth", 2, 0 }, { DRIFT, "Drift", 3, 0 } } },
		{ "MASTER", SHARED, 4, { { BRILLIANCE, "Bright", 0, 0 }, { RESONANCE, "Reso", 1, 0 }, { KEY_FOLLOW, "Follow", 2, 0 }, { SPREAD, "Spread", 3, 0 } } },
	};

	Layout layout;
	float ends[5] = {};    // how far each row reaches
	for (int r = 0; r < 5; r++) {
		float x = MARGIN + ROW_LABEL;
		const float y = r < 2 ? HEADER + r * ROW : HEADER + 2 * ROW + (r - 2) * SHARED_ROW;
		for (const Group &group : rows[r]) {
			const float width = group.columns * CELL_W;
			const int section = static_cast<int>(layout.sections.size());
			layout.sections.push_back({ group.title, group.colour, x, y, width, group.graph, group.at, r < 2 ? 2 * CELL_H + GRAPH_EXTRA : CELL_H });
			for (const Item &item : group.items) {
				layout.controls.push_back({ item.id, item.label, x + item.column * CELL_W, y + SECTION_TITLE + item.line * (CELL_H + GRAPH_EXTRA), section });
			}
			x += width + GAP;
		}
		ends[r] = x;
		if (x - GAP + MARGIN > layout.width) {
			layout.width = x - GAP + MARGIN;
		}
	}
	layout.height = HEADER + 2 * ROW + 3 * SHARED_ROW;
	// The plates of each shared row widen to fill it, their knobs staying in the middle. The master gain keeps the
	// bottom right corner.
	const float out_width = 180;
	int first = static_cast<int>(rows[0].size() + rows[1].size());
	for (int r = 2; r < 5; r++) {
		const int count = static_cast<int>(rows[r].size());
		const float extra = (layout.width - MARGIN - (ends[r] - GAP) - (r == 4 ? out_width + GAP : 0)) / count;
		for (int k = 0; k < count; k++) {
			layout.sections[first + k].x += k * extra;
			layout.sections[first + k].width += extra;
		}
		for (Control &control : layout.controls) {
			const int k = control.section - first;
			if (k >= 0 && k < count) {
				control.x += std::floor((k + 0.5f) * extra);    // whole points, so neighbours stay a full knob apart
			}
		}
		first += count;
	}
	const float out_x = layout.width - MARGIN - out_width;
	const float out_y = HEADER + 2 * ROW + 2 * SHARED_ROW;
	const int section = static_cast<int>(layout.sections.size());
	layout.sections.push_back({ "OUTPUT", 0xE6E9EF, out_x, out_y, out_width, NONE, 0, CELL_H });
	Control master = { MASTER_GAIN, "Gain", out_x, out_y + SECTION_TITLE, section };
	master.width = out_width;
	master.big = true;
	layout.controls.push_back(master);
	for (Control &control : layout.controls) {
		for (int id : { LP_CUTOFF, HP_CUTOFF, VOLUME }) {
			control.bright = control.bright || control.id == id || control.id == LAYER_SIZE + id;
		}
		for (int id : { BRILLIANCE, RESONANCE, CHORUS, RING_MIX, DRIVE, BASS, WARMTH, PAN_SWEEP }) {
			control.bright = control.bright || control.id == id;
		}
	}
	return layout;
}

struct GraphPoint {
	float x, y;    // both 0..1, y upwards
};

// A point that can be dragged. Sideways it turns `x_id`, up and down `y_id` (-1: it does not move that way).
// `per_x` and `per_y`: how far the knob turns when the point crosses the whole graph.
struct GraphHandle {
	int x_id, y_id;
	GraphPoint at;
	float per_x, per_y;
};

struct Box {
	float x, y, width, height;    // on the panel, y downwards
};

inline Box graph_box(const Section &section) {
	return { section.x + 9, section.y + SECTION_TITLE + 6, section.width - 18, CELL_H - 18 + GRAPH_EXTRA };
}

// The shape a section's knobs make, and where it can be taken hold of. `knob(id)` says where a knob is (0..1).
// Longer times draw wider.
template <typename Knob>
std::vector<GraphPoint> graph_points(GraphKind kind, int layer, Knob knob, std::vector<GraphHandle> *handles = nullptr) {
	using namespace synth;
	const float SHORTEST = 0.04f, SPAN = 0.24f;    // the width of one stage, as a part of the graph
	auto wide = [&](int id) { return SHORTEST + SPAN * knob(layer + id); };
	auto real = [&](int id) { return to_value(layer + id, knob(layer + id)); };
	std::vector<GraphPoint> points;
	float x = 0;
	// Marks the latest point as one to drag.
	auto handle = [&](int x_id, int y_id, float per_y) {
		if (handles) {
			handles->push_back({ x_id < 0 ? -1 : layer + x_id, y_id < 0 ? -1 : layer + y_id, points.back(), 1.0f / SPAN, per_y });
		}
	};
	// A leg that closes in on its target quickly at first, then slowly, as the engine does.
	auto ease = [&](float width, float from, float to) {
		for (int i = 1; i <= 16; i++) {
			const float t = i / 16.0f;
			points.push_back({ x + width * t, to + (from - to) * std::exp(-4.6f * t) * (i < 16) });
		}
		x += width;
	};
	const float HOLD = 0.16f;    // the key being held
	if (kind == VOLUME_GRAPH) {
		const float sustain = real(SUSTAIN);
		points = { { 0, 0 }, { x = wide(ATTACK), 1 } };
		handle(ATTACK, -1, 0);
		ease(wide(DECAY), 1, sustain);
		handle(DECAY, SUSTAIN, 1);
		points.push_back({ x += HOLD, sustain });
		ease(wide(RELEASE), sustain, 0);
		handle(RELEASE, -1, 0);
	} else if (kind == SWEEP_GRAPH) {
		auto height = [](float octaves) { return (octaves + 8.0f) / 16.0f; };    // the middle is the cut-off knobs' own setting
		const float start = height(real(SWEEP_START)), peak = height(real(SWEEP_PEAK));
		points = { { 0, start } };
		handle(-1, SWEEP_START, 2);    // Start and Peak each cover half the height
		points.push_back({ x = wide(SWEEP_ATTACK), peak });
		handle(SWEEP_ATTACK, SWEEP_PEAK, 2);
		ease(wide(SWEEP_DECAY), peak, 0.5f);
		handle(SWEEP_DECAY, -1, 0);
		points.push_back({ x += HOLD, 0.5f });
		ease(wide(SWEEP_RELEASE), 0.5f, start);
		handle(SWEEP_RELEASE, SWEEP_START, 2);
	}
	return points;
}

}
