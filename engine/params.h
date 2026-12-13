#pragma once
#include <cmath>
#include <cstdio>

// Plain C++: nothing in this folder may include Godot or plug-in code, so both can use it.
namespace synth {

// Every control of the synth, listed once. The Godot panel and the plug-in are both built from this list.
// On the outside a control is always 0..1. Only ever add new ones at the END: saved sounds and DAW projects rely on the order.
enum Id {
	// Layer 1.
	SAW, SQUARE, PULSE_WIDTH, SINE, NOISE,
	HP_CUTOFF, HP_RESONANCE, LP_CUTOFF, LP_RESONANCE,
	SWEEP_START, SWEEP_PEAK, SWEEP_ATTACK, SWEEP_DECAY, SWEEP_RELEASE,
	ATTACK, DECAY, SUSTAIN, RELEASE, VOLUME,
	// Layer 2: the same controls in the same order, so a layer 1 id + LAYER_SIZE is its twin.
	SAW_2, SQUARE_2, PULSE_WIDTH_2, SINE_2, NOISE_2,
	HP_CUTOFF_2, HP_RESONANCE_2, LP_CUTOFF_2, LP_RESONANCE_2,
	SWEEP_START_2, SWEEP_PEAK_2, SWEEP_ATTACK_2, SWEEP_DECAY_2, SWEEP_RELEASE_2,
	ATTACK_2, DECAY_2, SUSTAIN_2, RELEASE_2, VOLUME_2,
	// Both layers, movement and chorus.
	DETUNE, OCTAVE_2,
	PWM_SPEED, PWM_DEPTH, PWM_SPEED_2, PWM_DEPTH_2,
	LFO_SPEED, LFO_PITCH, LFO_FILTER, LFO_VOLUME,
	CHORUS, CHORUS_SPEED,
	// What your touch does, per layer: how hard a key is hit, and how hard it is then pressed.
	HIT_BRIGHT, HIT_LOUD, PRESS_BRIGHT, PRESS_LOUD,
	HIT_BRIGHT_2, HIT_LOUD_2, PRESS_BRIGHT_2, PRESS_LOUD_2,
	// Everything at once.
	KEY_FOLLOW, SPREAD, BRILLIANCE, RESONANCE, BEND_RANGE,
	// Ring modulator over everything, and gliding from note to note.
	RING_MIX, RING_SPEED, RING_DEPTH, RING_ATTACK, RING_DECAY,
	GLIDE, GLIDE_STEPS,
	// The loudness of the whole instrument. Ready-made sounds leave it alone.
	MASTER_GAIN,
	PARAM_COUNT
};
inline constexpr int LAYER_SIZE = SAW_2 - SAW;
inline constexpr int TOUCH_SIZE = HIT_BRIGHT_2 - HIT_BRIGHT;

// LOG: the same knob distance multiplies by the same amount (for Hz and seconds). SQUARED: finer near zero, and can be zero.
enum Curve { LINEAR, LOG, SQUARED };
enum Unit { PERCENT, HERTZ, OCTAVES, SECONDS, CENTS, WHOLE_OCTAVES, SEMITONES, PER_OCTAVE, SMOOTH_OR_STEPS, DECIBELS };

struct Param {
	const char *name;
	const char *section;
	float min, max;
	Curve curve;
	Unit unit;
};

inline const Param PARAMS[PARAM_COUNT] = {
	{ "Saw", "Source", 0, 1, LINEAR, PERCENT },
	{ "Square", "Source", 0, 1, LINEAR, PERCENT },
	{ "Pulse width", "Source", 0.05f, 0.5f, LINEAR, PERCENT },
	{ "Sine", "Source", 0, 1, LINEAR, PERCENT },
	{ "Noise", "Source", 0, 1, LINEAR, PERCENT },
	{ "High cut-off", "Filter", 20, 8000, LOG, HERTZ },
	{ "High reso", "Filter", 0, 1, LINEAR, PERCENT },
	{ "Low cut-off", "Filter", 40, 16000, LOG, HERTZ },
	{ "Low reso", "Filter", 0, 1, LINEAR, PERCENT },
	{ "Start", "Sweep", -6, 0, LINEAR, OCTAVES },
	{ "Peak", "Sweep", 0, 6, LINEAR, OCTAVES },
	{ "Rise", "Sweep", 0.005f, 8, LOG, SECONDS },
	{ "Settle", "Sweep", 0.02f, 10, LOG, SECONDS },
	{ "Fall", "Sweep", 0.02f, 10, LOG, SECONDS },
	{ "Attack", "Volume", 0.002f, 8, LOG, SECONDS },
	{ "Decay", "Volume", 0.02f, 10, LOG, SECONDS },
	{ "Sustain", "Volume", 0, 1, LINEAR, PERCENT },
	{ "Release", "Volume", 0.02f, 10, LOG, SECONDS },
	{ "Level", "Volume", 0, 1, LINEAR, PERCENT },

	{ "2 Saw", "2 Source", 0, 1, LINEAR, PERCENT },
	{ "2 Square", "2 Source", 0, 1, LINEAR, PERCENT },
	{ "2 Pulse width", "2 Source", 0.05f, 0.5f, LINEAR, PERCENT },
	{ "2 Sine", "2 Source", 0, 1, LINEAR, PERCENT },
	{ "2 Noise", "2 Source", 0, 1, LINEAR, PERCENT },
	{ "2 High cut-off", "2 Filter", 20, 8000, LOG, HERTZ },
	{ "2 High reso", "2 Filter", 0, 1, LINEAR, PERCENT },
	{ "2 Low cut-off", "2 Filter", 40, 16000, LOG, HERTZ },
	{ "2 Low reso", "2 Filter", 0, 1, LINEAR, PERCENT },
	{ "2 Start", "2 Sweep", -6, 0, LINEAR, OCTAVES },
	{ "2 Peak", "2 Sweep", 0, 6, LINEAR, OCTAVES },
	{ "2 Rise", "2 Sweep", 0.005f, 8, LOG, SECONDS },
	{ "2 Settle", "2 Sweep", 0.02f, 10, LOG, SECONDS },
	{ "2 Fall", "2 Sweep", 0.02f, 10, LOG, SECONDS },
	{ "2 Attack", "2 Volume", 0.002f, 8, LOG, SECONDS },
	{ "2 Decay", "2 Volume", 0.02f, 10, LOG, SECONDS },
	{ "2 Sustain", "2 Volume", 0, 1, LINEAR, PERCENT },
	{ "2 Release", "2 Volume", 0.02f, 10, LOG, SECONDS },
	{ "2 Level", "2 Volume", 0, 1, LINEAR, PERCENT },

	{ "Detune", "Layers", 0, 50, LINEAR, CENTS },
	{ "2 Octave", "Layers", -2, 2, LINEAR, WHOLE_OCTAVES },
	{ "PWM speed", "Motion", 0.05f, 12, LOG, HERTZ },
	{ "PWM depth", "Motion", 0, 1, LINEAR, PERCENT },
	{ "2 PWM speed", "Motion", 0.05f, 12, LOG, HERTZ },
	{ "2 PWM depth", "Motion", 0, 1, LINEAR, PERCENT },
	{ "LFO speed", "Motion", 0.05f, 20, LOG, HERTZ },
	{ "LFO to pitch", "Motion", 0, 100, LINEAR, CENTS },
	{ "LFO to filter", "Motion", 0, 3, LINEAR, OCTAVES },
	{ "LFO to volume", "Motion", 0, 1, LINEAR, PERCENT },
	{ "Chorus", "Chorus", 0, 1, LINEAR, PERCENT },
	{ "Chorus speed", "Chorus", 0.05f, 8, LOG, HERTZ },

	{ "Hit to bright", "Touch", 0, 4, LINEAR, OCTAVES },
	{ "Hit to loud", "Touch", 0, 1, LINEAR, PERCENT },
	{ "Press to bright", "Touch", 0, 4, LINEAR, OCTAVES },
	{ "Press to loud", "Touch", 0, 1, LINEAR, PERCENT },
	{ "2 Hit to bright", "2 Touch", 0, 4, LINEAR, OCTAVES },
	{ "2 Hit to loud", "2 Touch", 0, 1, LINEAR, PERCENT },
	{ "2 Press to bright", "2 Touch", 0, 4, LINEAR, OCTAVES },
	{ "2 Press to loud", "2 Touch", 0, 1, LINEAR, PERCENT },

	{ "Key follow", "Master", 0, 1, LINEAR, PERCENT },
	{ "Note spread", "Master", 0, 1, LINEAR, PERCENT },
	{ "Brightness", "Master", -4, 4, LINEAR, OCTAVES },
	{ "Resonance", "Master", 0, 1, LINEAR, PERCENT },
	{ "Bend range", "Wheel", 0, 12, LINEAR, SEMITONES },

	{ "Ring amount", "Ring", 0, 1, LINEAR, PERCENT },
	{ "Ring speed", "Ring", 0.5f, 2000, LOG, HERTZ },
	{ "Ring sweep", "Ring", 0, 5, LINEAR, OCTAVES },
	{ "Ring rise", "Ring", 0.001f, 5, LOG, SECONDS },
	{ "Ring fall", "Ring", 0.01f, 10, LOG, SECONDS },
	{ "Glide", "Glide", 0, 2, SQUARED, PER_OCTAVE },
	{ "Glide steps", "Glide", 0, 1, LINEAR, SMOOTH_OR_STEPS },

	{ "Master gain", "Output", -48, 6, LINEAR, DECIBELS },
};

// Ready-made sounds, in real values: layer 1, layer 2, then the shared controls, in the order of the list above.
// After those come the touch controls of layer 1 and of layer 2, then the master ones, ring and glide.
// Master gain is left out of them: that makes it 0 dB, and choosing a sound does not move it.
// The first one is what the synth starts with.
struct Preset {
	const char *name;
	float values[PARAM_COUNT];
};

inline const Preset PRESETS[] = {
	{ "Sweep brass", {
			0.8f, 0.3f, 0.35f, 0.2f, 0, 30, 0.1f, 700, 0.45f, -2, 3, 0.9f, 2.5f, 1.2f, 0.08f, 1.0f, 0.8f, 1.2f, 0.7f,
			0.8f, 0.4f, 0.3f, 0, 0, 60, 0.1f, 900, 0.35f, -2, 3, 1.3f, 3, 1.4f, 0.12f, 1.2f, 0.8f, 1.4f, 0.55f,
			9, 0, 0.6f, 0.4f, 0.9f, 0.5f, 5, 0, 0, 0, 0.5f, 0.6f,
			1.5f, 0.7f, 1.5f, 0.3f, 1.2f, 0.7f, 1.2f, 0.3f, 1, 0.3f, 0, 0, 2,
			0, 100, 0, 0.005f, 1, 0, 0 } },
	{ "Slow swell", {
			0.8f, 0.5f, 0.25f, 0.3f, 0, 80, 0.2f, 400, 0.65f, -3, 4, 3.5f, 5, 3, 1.5f, 2, 0.9f, 3, 0.7f,
			0.7f, 0.3f, 0.4f, 0.4f, 0, 40, 0.1f, 300, 0.55f, -2, 3.5f, 5, 6, 3, 2.5f, 2, 0.9f, 3.5f, 0.6f,
			12, -1, 0.25f, 0.5f, 0.4f, 0.6f, 0.2f, 0, 0.3f, 0, 0.7f, 0.35f,
			1, 0.5f, 2, 0.5f, 1, 0.5f, 2, 0.5f, 0.7f, 0.4f, 0, 0, 2,
			0, 100, 0, 0.005f, 1, 0, 0 } },
	{ "Hollow lead", {
			0, 1, 0.5f, 0.4f, 0, 100, 0, 2500, 0.55f, 0, 1.5f, 0.01f, 0.4f, 0.3f, 0.005f, 0.5f, 0.7f, 0.2f, 0.7f,
			0, 0.8f, 0.25f, 0, 0, 200, 0, 3500, 0.3f, 0, 1, 0.01f, 0.5f, 0.3f, 0.005f, 0.5f, 0.6f, 0.2f, 0.3f,
			6, 1, 1.5f, 0.3f, 2, 0.3f, 5.5f, 12, 0, 0, 0.35f, 0.8f,
			2, 0.6f, 1.5f, 0.2f, 2, 0.6f, 1.5f, 0.2f, 1, 0.2f, 0, 0, 2,
			0, 100, 0, 0.005f, 1, 0, 0 } },
	{ "Wind", {
			0, 0, 0.5f, 0, 1, 200, 0.6f, 900, 0.85f, -2, 2, 4, 6, 4, 2, 3, 0.8f, 4, 0.7f,
			0, 0, 0.5f, 0, 1, 500, 0.5f, 2200, 0.9f, -1, 1.5f, 6, 7, 5, 3, 3, 0.8f, 5, 0.4f,
			0, 0, 1, 0, 1, 0, 0.12f, 0, 0.8f, 0.3f, 0.8f, 0.2f,
			1, 0.7f, 2, 0.5f, 1, 0.7f, 2, 0.5f, 1, 0.3f, 0, 0, 2,
			0, 100, 0, 0.005f, 1, 0, 0 } },
	{ "Gong", {
			0, 0, 0.5f, 1, 0, 20, 0, 6000, 0.2f, 0, 0, 0.005f, 0.02f, 0.02f, 0.002f, 4, 0, 3, 0.8f,
			0.4f, 0, 0.5f, 0, 0, 20, 0, 3000, 0.2f, 0, 2, 0.005f, 1.5f, 1, 0.002f, 2.5f, 0, 2, 0.5f,
			7, 0, 1, 0, 1, 0, 5, 0, 0, 0, 0.3f, 0.5f,
			1, 0.7f, 0, 0, 1, 0.7f, 0, 0, 1, 0.2f, 0, 0, 2,
			0.8f, 280, 1, 0.005f, 1.5f, 0, 0 } },
	{ "Pure sine", {
			0, 0, 0.5f, 1, 0, 20, 0, 16000, 0, 0, 0, 0.005f, 0.02f, 0.02f, 0.01f, 0.02f, 1, 0.05f, 0.7f,
			0, 0, 0.5f, 1, 0, 20, 0, 16000, 0, 0, 0, 0.005f, 0.02f, 0.02f, 0.01f, 0.02f, 1, 0.05f, 0,
			0, 0, 1, 0, 1, 0, 5, 0, 0, 0, 0, 0.6f,
			0, 0.7f, 0, 0, 0, 0.7f, 0, 0, 1, 0, 0, 0, 2,
			0, 100, 0, 0.005f, 1, 0, 0 } },
};
inline constexpr int PRESET_COUNT = sizeof(PRESETS) / sizeof(PRESETS[0]);

inline float clamp01(float x) { return x > 0.0f ? (x < 1.0f ? x : 1.0f) : 0.0f; }

// 0..1 -> the real value (Hz, seconds, ...), and back.
inline float to_value(int id, float position) {
	const Param &p = PARAMS[id];
	const float part = p.curve == SQUARED ? position * position : position;
	const float v = p.curve == LOG ? p.min * std::pow(p.max / p.min, position) : p.min + part * (p.max - p.min);
	return p.unit == WHOLE_OCTAVES || p.unit == SEMITONES || p.unit == SMOOTH_OR_STEPS ? std::round(v) : v;
}

inline float to_position(int id, float value) {
	const Param &p = PARAMS[id];
	if (p.curve == LOG) {
		return clamp01(std::log(value / p.min) / std::log(p.max / p.min));
	}
	const float part = clamp01((value - p.min) / (p.max - p.min));
	return p.curve == SQUARED ? std::sqrt(part) : part;
}

inline float default_position(int id) { return to_position(id, PRESETS[0].values[id]); }

// The value as a person reads it.
inline void to_text(int id, float position, char *out, unsigned size) {
	const float v = to_value(id, position);
	switch (PARAMS[id].unit) {
		case PERCENT: std::snprintf(out, size, "%.0f%%", v * 100.0f); break;
		case HERTZ:
			if (v < 20) {
				std::snprintf(out, size, "%.2f Hz", v);
			} else {
				std::snprintf(out, size, v < 1000 ? "%.0f Hz" : "%.1f kHz", v < 1000 ? v : v / 1000.0f);
			}
			break;
		case OCTAVES: std::snprintf(out, size, "%+.1f oct", v); break;
		case SECONDS: std::snprintf(out, size, v < 1 ? "%.0f ms" : "%.1f s", v < 1 ? v * 1000.0f : v); break;
		case CENTS: std::snprintf(out, size, "%.0f cents", v); break;
		case WHOLE_OCTAVES: std::snprintf(out, size, "%+d oct", static_cast<int>(v)); break;
		case SEMITONES: std::snprintf(out, size, "%.0f semi", v); break;
		case PER_OCTAVE:
			if (v < 0.001f) {
				std::snprintf(out, size, "off");
			} else {
				std::snprintf(out, size, "%.2f s/oct", v);
			}
			break;
		case SMOOTH_OR_STEPS: std::snprintf(out, size, "%s", v > 0.5f ? "Steps" : "Smooth"); break;
		case DECIBELS:
			if (v <= PARAMS[id].min) {
				std::snprintf(out, size, "off");
			} else {
				std::snprintf(out, size, "%+.1f dB", v);
			}
			break;
	}
}

}
