#pragma once
#include <cmath>
#include <vector>

#include "../engine/params.h"

// Where everything sits on the plug-in's panel. Plain C++, so a Windows or Linux panel can use the same layout.
// Two rows, one per layer, each split into sections of round knobs, two lines high. The sections with a graph have
// it on the upper line. The controls both layers share sit at the right-hand end.
namespace panel {

inline constexpr float MARGIN = 16, HEADER = 44, ROW_LABEL = 26, GAP = 12;
inline constexpr float CELL_W = 52, CELL_H = 74, SECTION_TITLE = 20;
inline constexpr float ROW = SECTION_TITLE + 2 * CELL_H + 16;

enum GraphKind { NONE, VOLUME_GRAPH, SWEEP_GRAPH };    // a picture of the shape, drawn above the knobs

struct Control {
	int id;
	const char *label;
	float x, y;    // top left of the knob's cell
	int section;
};

struct Section {
	const char *title;
	int colour;    // 0xRRGGBB
	float x, y, width;
	GraphKind graph;
	int layer;    // 0, or LAYER_SIZE for layer 2: added to a layer 1 id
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
	const int SOURCE = 0xE8B060, PULSE = 0xC9C46A, FILTER = 0x62C4B6, SWEEP = 0xE07A86, LOUD = 0xA898E0, SHARED = 0x7FB2E8;
	auto layer = [&](int at, int pwm_speed, int pwm_depth) {
		return std::vector<Group>{
			{ "SOURCE", SOURCE, 3, { { at + SAW, "Saw", 0, 0 }, { at + SQUARE, "Square", 1, 0 }, { at + SINE, "Sine", 2, 0 }, { at + NOISE, "Noise", 0, 1 }, { at + PULSE_WIDTH, "Width", 1, 1 } } },
			{ "PWM", PULSE, 1, { { pwm_speed, "Speed", 0, 0 }, { pwm_depth, "Depth", 0, 1 } } },
			{ "FILTER", FILTER, 2, { { at + LP_CUTOFF, "Lo cut", 0, 0 }, { at + LP_RESONANCE, "Lo reso", 1, 0 }, { at + HP_CUTOFF, "Hi cut", 0, 1 }, { at + HP_RESONANCE, "Hi reso", 1, 1 } } },
			{ "SWEEP", SWEEP, 5, { { at + SWEEP_START, "Start", 0, 1 }, { at + SWEEP_PEAK, "Peak", 1, 1 }, { at + SWEEP_ATTACK, "Rise", 2, 1 }, { at + SWEEP_DECAY, "Settle", 3, 1 }, { at + SWEEP_RELEASE, "Fall", 4, 1 } }, SWEEP_GRAPH, at },
			{ "VOLUME", LOUD, 5, { { at + ATTACK, "Attack", 0, 1 }, { at + DECAY, "Decay", 1, 1 }, { at + SUSTAIN, "Sustain", 2, 1 }, { at + RELEASE, "Release", 3, 1 }, { at + VOLUME, "Level", 4, 1 } }, VOLUME_GRAPH, at },
		};
	};
	std::vector<Group> rows[2] = { layer(0, PWM_SPEED, PWM_DEPTH), layer(LAYER_SIZE, PWM_SPEED_2, PWM_DEPTH_2) };
	rows[0].push_back({ "LFO", SHARED, 2, { { LFO_SPEED, "Speed", 0, 0 }, { LFO_PITCH, "Pitch", 1, 0 }, { LFO_FILTER, "Filter", 0, 1 }, { LFO_VOLUME, "Volume", 1, 1 } } });
	rows[1].push_back({ "LAYER 2", SHARED, 1, { { DETUNE, "Detune", 0, 0 }, { OCTAVE_2, "Octave", 0, 1 } } });
	rows[1].push_back({ "CHORUS", SHARED, 1, { { CHORUS, "Amount", 0, 0 }, { CHORUS_SPEED, "Speed", 0, 1 } } });

	Layout layout;
	for (int r = 0; r < 2; r++) {
		float x = MARGIN + ROW_LABEL;
		const float y = HEADER + r * ROW;
		for (const Group &group : rows[r]) {
			const float width = group.columns * CELL_W;
			const int section = static_cast<int>(layout.sections.size());
			layout.sections.push_back({ group.title, group.colour, x, y, width, group.graph, group.at });
			for (const Item &item : group.items) {
				layout.controls.push_back({ item.id, item.label, x + item.column * CELL_W, y + SECTION_TITLE + item.line * CELL_H, section });
			}
			x += width + GAP;
		}
		if (x - GAP + MARGIN > layout.width) {
			layout.width = x - GAP + MARGIN;
		}
	}
	layout.height = HEADER + 2 * ROW;
	return layout;
}

struct GraphPoint {
	float x, y;    // both 0..1, y upwards
};

// The shape a section's sliders make. `knob(id)` says where a slider is (0..1). Longer times draw wider.
template <typename Knob>
std::vector<GraphPoint> graph_points(GraphKind kind, int layer, Knob knob) {
	using namespace synth;
	auto wide = [&](int id) { return 0.04f + 0.24f * knob(layer + id); };
	auto real = [&](int id) { return to_value(layer + id, knob(layer + id)); };
	std::vector<GraphPoint> points;
	float x = 0;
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
		ease(wide(DECAY), 1, sustain);
		points.push_back({ x += HOLD, sustain });
		ease(wide(RELEASE), sustain, 0);
	} else if (kind == SWEEP_GRAPH) {
		auto height = [](float octaves) { return (octaves + 6.0f) / 12.0f; };    // the middle is the cut-off sliders' own setting
		const float start = height(real(SWEEP_START)), peak = height(real(SWEEP_PEAK));
		points = { { 0, start }, { x = wide(SWEEP_ATTACK), peak } };
		ease(wide(SWEEP_DECAY), peak, 0.5f);
		points.push_back({ x += HOLD, 0.5f });
		ease(wide(SWEEP_RELEASE), 0.5f, start);
	}
	return points;
}

}
