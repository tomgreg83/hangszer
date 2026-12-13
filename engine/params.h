#pragma once
#include <cmath>
#include <cstdio>

// Plain C++: nothing in this folder may include Godot or plug-in code, so both can use it.
namespace synth {

// Every control of the synth, listed once. The Godot panel and the plug-in are both built from this list.
// On the outside a control is always 0..1. Only ever add new ones at the END: saved sounds and DAW projects rely on the order.
enum Id {
	SAW, SQUARE, PULSE_WIDTH, SINE, NOISE,
	HP_CUTOFF, HP_RESONANCE, LP_CUTOFF, LP_RESONANCE,
	SWEEP_START, SWEEP_PEAK, SWEEP_ATTACK, SWEEP_DECAY, SWEEP_RELEASE,
	ATTACK, DECAY, SUSTAIN, RELEASE, VOLUME,
	PARAM_COUNT
};

enum Curve { LINEAR, LOG };    // LOG: the same slider distance multiplies by the same amount (for Hz and seconds)
enum Unit { PERCENT, HERTZ, OCTAVES, SECONDS };

struct Param {
	const char *name;
	const char *section;
	float min, max, def;
	Curve curve;
	Unit unit;
};

inline const Param PARAMS[PARAM_COUNT] = {
	{ "Saw", "Source", 0, 1, 0.8f, LINEAR, PERCENT },
	{ "Square", "Source", 0, 1, 0.3f, LINEAR, PERCENT },
	{ "Pulse width", "Source", 0.05f, 0.5f, 0.35f, LINEAR, PERCENT },
	{ "Sine", "Source", 0, 1, 0.2f, LINEAR, PERCENT },
	{ "Noise", "Source", 0, 1, 0, LINEAR, PERCENT },
	{ "High cut-off", "Filter", 20, 8000, 30, LOG, HERTZ },
	{ "High reso", "Filter", 0, 1, 0.1f, LINEAR, PERCENT },
	{ "Low cut-off", "Filter", 40, 16000, 700, LOG, HERTZ },
	{ "Low reso", "Filter", 0, 1, 0.45f, LINEAR, PERCENT },
	{ "Start", "Sweep", -6, 0, -2, LINEAR, OCTAVES },
	{ "Peak", "Sweep", 0, 6, 3, LINEAR, OCTAVES },
	{ "Rise", "Sweep", 0.005f, 8, 0.9f, LOG, SECONDS },
	{ "Settle", "Sweep", 0.02f, 10, 2.5f, LOG, SECONDS },
	{ "Fall", "Sweep", 0.02f, 10, 1.2f, LOG, SECONDS },
	{ "Attack", "Volume", 0.002f, 8, 0.08f, LOG, SECONDS },
	{ "Decay", "Volume", 0.02f, 10, 1.0f, LOG, SECONDS },
	{ "Sustain", "Volume", 0, 1, 0.8f, LINEAR, PERCENT },
	{ "Release", "Volume", 0.02f, 10, 1.2f, LOG, SECONDS },
	{ "Level", "Volume", 0, 1, 0.7f, LINEAR, PERCENT },
};

inline float clamp01(float x) { return x > 0.0f ? (x < 1.0f ? x : 1.0f) : 0.0f; }

// 0..1 -> the real value (Hz, seconds, ...), and back.
inline float to_value(int id, float position) {
	const Param &p = PARAMS[id];
	return p.curve == LOG ? p.min * std::pow(p.max / p.min, position) : p.min + position * (p.max - p.min);
}

inline float to_position(int id, float value) {
	const Param &p = PARAMS[id];
	return clamp01(p.curve == LOG ? std::log(value / p.min) / std::log(p.max / p.min) : (value - p.min) / (p.max - p.min));
}

inline float default_position(int id) { return to_position(id, PARAMS[id].def); }

// The value as a person reads it.
inline void to_text(int id, float position, char *out, unsigned size) {
	const float v = to_value(id, position);
	switch (PARAMS[id].unit) {
		case PERCENT: std::snprintf(out, size, "%.0f%%", v * 100.0f); break;
		case HERTZ: std::snprintf(out, size, v < 1000 ? "%.0f Hz" : "%.1f kHz", v < 1000 ? v : v / 1000.0f); break;
		case OCTAVES: std::snprintf(out, size, "%+.1f oct", v); break;
		case SECONDS: std::snprintf(out, size, v < 1 ? "%.0f ms" : "%.1f s", v < 1 ? v * 1000.0f : v); break;
	}
}

// Ready-made sounds, in real values, in the order of the list above.
struct Preset {
	const char *name;
	float values[PARAM_COUNT];
};

inline const Preset PRESETS[] = {
	{ "Sweep brass", { 0.8f, 0.3f, 0.35f, 0.2f, 0, 30, 0.1f, 700, 0.45f, -2, 3, 0.9f, 2.5f, 1.2f, 0.08f, 1.0f, 0.8f, 1.2f, 0.7f } },
	{ "Slow swell", { 0.8f, 0.5f, 0.25f, 0.3f, 0, 80, 0.2f, 400, 0.65f, -3, 4, 3.5f, 5, 3, 1.5f, 2, 0.9f, 3, 0.7f } },
	{ "Hollow lead", { 0, 1, 0.5f, 0.4f, 0, 100, 0, 2500, 0.55f, 0, 1.5f, 0.01f, 0.4f, 0.3f, 0.005f, 0.5f, 0.7f, 0.2f, 0.7f } },
	{ "Wind", { 0, 0, 0.5f, 0, 1, 200, 0.6f, 900, 0.85f, -2, 2, 4, 6, 4, 2, 3, 0.8f, 4, 0.7f } },
	{ "Pure sine", { 0, 0, 0.5f, 1, 0, 20, 0, 16000, 0, 0, 0, 0.005f, 0.02f, 0.02f, 0.01f, 0.02f, 1, 0.05f, 0.7f } },
};
inline constexpr int PRESET_COUNT = sizeof(PRESETS) / sizeof(PRESETS[0]);

}
