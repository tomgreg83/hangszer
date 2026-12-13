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
	// Added later, so they come after the master gain. Where a preset leaves them at zero they change nothing.
	// How much the 16 voices differ from each other, and stay that way.
	VARY_PITCH, VARY_WIDTH, VARY_CUTOFF, VARY_RESO, VARY_TIMES, VARY_TOUCH,
	// The LFO's shape, and whether every note has its own.
	LFO_SHAPE, LFO_OWN,
	// What playing harder does, beyond brightness and loudness.
	HIT_BEND, PRESS_SPEED, PRESS_VIBRATO, PRESS_WAH,
	// Volume swinging, together or from side to side.
	TREMOLO, TREMOLO_SPEED, TREMOLO_WIDTH,
	// More from the sources and filters.
	WAVE_CURVE, TRIANGLE, TRIANGLE_2, SLOPE, SLOPE_2,
	OCTAVE_1, FIFTH, FIFTH_2,
	// Several voices on one key.
	UNISON, UNISON_DETUNE,
	// Brightness and loudness towards the two ends of the keyboard.
	LOW_BRIGHT, HIGH_BRIGHT, LOW_LOUD, HIGH_LOUD,
	// Only the latest chord rings on, and what the expression pedal does to the filters.
	SUSTAIN_MODE, PEDAL_WAH,
	// The effects at the end. Off while their amounts are zero.
	ECHO, ECHO_TIME, ECHO_REPEATS, ECHO_TONE, ECHO_WOBBLE, ECHO_SIDES,
	REVERB, REVERB_LENGTH, REVERB_TONE, REVERB_GAP,
	// How far the chorus sways, and the warmth of analog circuits.
	CHORUS_DEPTH, DRIVE, WARMTH, DRIFT,
	// More low end, and moving the sound between left and right.
	BASS, PAN_SWEEP, PAN_SPEED, PAN_SPREAD, PAN_OWN, PRESS_PAN,
	PARAM_COUNT
};
inline constexpr int LAYER_SIZE = SAW_2 - SAW;
inline constexpr int TOUCH_SIZE = HIT_BRIGHT_2 - HIT_BRIGHT;

// LOG: the same knob distance multiplies by the same amount (for Hz and seconds). SQUARED: finer near zero, and can be zero.
enum Curve { LINEAR, LOG, SQUARED };
enum Unit { PERCENT, HERTZ, OCTAVES, SECONDS, CENTS, WHOLE_OCTAVES, SEMITONES, PER_OCTAVE, SMOOTH_OR_STEPS, DECIBELS,
	LFO_SHAPES, SHARED_OR_OWN, FILTER_SLOPE, OFF_OR_FIFTH, VOICE_COUNT, SUSTAIN_KIND };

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
	{ "High cut-off", "Filter", 20, 16000, LOG, HERTZ },
	{ "High reso", "Filter", 0, 1, LINEAR, PERCENT },
	{ "Low cut-off", "Filter", 20, 20000, LOG, HERTZ },
	{ "Low reso", "Filter", 0, 1, LINEAR, PERCENT },
	{ "Start", "Sweep", -8, 0, LINEAR, OCTAVES },
	{ "Peak", "Sweep", 0, 8, LINEAR, OCTAVES },
	{ "Rise", "Sweep", 0.001f, 60, LOG, SECONDS },
	{ "Settle", "Sweep", 0.005f, 60, LOG, SECONDS },
	{ "Fall", "Sweep", 0.005f, 60, LOG, SECONDS },
	{ "Attack", "Volume", 0.001f, 60, LOG, SECONDS },
	{ "Decay", "Volume", 0.005f, 60, LOG, SECONDS },
	{ "Sustain", "Volume", 0, 1, LINEAR, PERCENT },
	{ "Release", "Volume", 0.005f, 60, LOG, SECONDS },
	{ "Level", "Volume", 0, 1, LINEAR, PERCENT },

	{ "2 Saw", "2 Source", 0, 1, LINEAR, PERCENT },
	{ "2 Square", "2 Source", 0, 1, LINEAR, PERCENT },
	{ "2 Pulse width", "2 Source", 0.05f, 0.5f, LINEAR, PERCENT },
	{ "2 Sine", "2 Source", 0, 1, LINEAR, PERCENT },
	{ "2 Noise", "2 Source", 0, 1, LINEAR, PERCENT },
	{ "2 High cut-off", "2 Filter", 20, 16000, LOG, HERTZ },
	{ "2 High reso", "2 Filter", 0, 1, LINEAR, PERCENT },
	{ "2 Low cut-off", "2 Filter", 20, 20000, LOG, HERTZ },
	{ "2 Low reso", "2 Filter", 0, 1, LINEAR, PERCENT },
	{ "2 Start", "2 Sweep", -8, 0, LINEAR, OCTAVES },
	{ "2 Peak", "2 Sweep", 0, 8, LINEAR, OCTAVES },
	{ "2 Rise", "2 Sweep", 0.001f, 60, LOG, SECONDS },
	{ "2 Settle", "2 Sweep", 0.005f, 60, LOG, SECONDS },
	{ "2 Fall", "2 Sweep", 0.005f, 60, LOG, SECONDS },
	{ "2 Attack", "2 Volume", 0.001f, 60, LOG, SECONDS },
	{ "2 Decay", "2 Volume", 0.005f, 60, LOG, SECONDS },
	{ "2 Sustain", "2 Volume", 0, 1, LINEAR, PERCENT },
	{ "2 Release", "2 Volume", 0.005f, 60, LOG, SECONDS },
	{ "2 Level", "2 Volume", 0, 1, LINEAR, PERCENT },

	{ "Detune", "Layers", 0, 100, LINEAR, CENTS },
	{ "2 Octave", "Layers", -3, 3, LINEAR, WHOLE_OCTAVES },
	{ "PWM speed", "Motion", 0.05f, 60, LOG, HERTZ },
	{ "PWM depth", "Motion", 0, 1, LINEAR, PERCENT },
	{ "2 PWM speed", "Motion", 0.05f, 60, LOG, HERTZ },
	{ "2 PWM depth", "Motion", 0, 1, LINEAR, PERCENT },
	{ "LFO speed", "Motion", 0.02f, 200, LOG, HERTZ },
	{ "LFO to pitch", "Motion", 0, 1200, SQUARED, CENTS },
	{ "LFO to filter", "Motion", 0, 6, LINEAR, OCTAVES },
	{ "LFO to volume", "Motion", 0, 1, LINEAR, PERCENT },
	{ "Chorus", "Chorus", 0, 1, LINEAR, PERCENT },
	{ "Chorus speed", "Chorus", 0.05f, 20, LOG, HERTZ },

	{ "Hit to bright", "Touch", 0, 6, LINEAR, OCTAVES },
	{ "Hit to loud", "Touch", 0, 1, LINEAR, PERCENT },
	{ "Press to bright", "Touch", 0, 6, LINEAR, OCTAVES },
	{ "Press to loud", "Touch", 0, 1, LINEAR, PERCENT },
	{ "2 Hit to bright", "2 Touch", 0, 6, LINEAR, OCTAVES },
	{ "2 Hit to loud", "2 Touch", 0, 1, LINEAR, PERCENT },
	{ "2 Press to bright", "2 Touch", 0, 6, LINEAR, OCTAVES },
	{ "2 Press to loud", "2 Touch", 0, 1, LINEAR, PERCENT },

	{ "Key follow", "Master", 0, 1.5f, LINEAR, PERCENT },
	{ "Note spread", "Master", 0, 1, LINEAR, PERCENT },
	{ "Brightness", "Master", -6, 6, LINEAR, OCTAVES },
	{ "Resonance", "Master", 0, 1, LINEAR, PERCENT },
	{ "Bend range", "Wheel", 0, 24, LINEAR, SEMITONES },

	{ "Ring amount", "Ring", 0, 1, LINEAR, PERCENT },
	{ "Ring speed", "Ring", 0.1f, 8000, LOG, HERTZ },
	{ "Ring sweep", "Ring", 0, 8, LINEAR, OCTAVES },
	{ "Ring rise", "Ring", 0.001f, 20, LOG, SECONDS },
	{ "Ring fall", "Ring", 0.01f, 30, LOG, SECONDS },
	{ "Glide", "Glide", 0, 6, SQUARED, PER_OCTAVE },
	{ "Glide steps", "Glide", 0, 1, LINEAR, SMOOTH_OR_STEPS },

	{ "Master gain", "Output", -48, 6, LINEAR, DECIBELS },

	{ "Vary pitch", "Voices", 0, 1, SQUARED, PERCENT },
	{ "Vary width", "Voices", 0, 1, SQUARED, PERCENT },
	{ "Vary cut-off", "Voices", 0, 1, SQUARED, PERCENT },
	{ "Vary reso", "Voices", 0, 1, SQUARED, PERCENT },
	{ "Vary times", "Voices", 0, 1, SQUARED, PERCENT },
	{ "Vary touch", "Voices", 0, 1, SQUARED, PERCENT },
	{ "LFO shape", "Motion", 0, 4, LINEAR, LFO_SHAPES },
	{ "LFO per note", "Motion", 0, 1, LINEAR, SHARED_OR_OWN },
	{ "Hit to bend", "Touch", 0, 1200, SQUARED, CENTS },
	{ "Press to LFO speed", "Touch", 0, 6, LINEAR, OCTAVES },
	{ "Press to vibrato", "Touch", 0, 600, SQUARED, CENTS },
	{ "Press to wah", "Touch", 0, 6, LINEAR, OCTAVES },
	{ "Tremolo", "Tremolo", 0, 1, LINEAR, PERCENT },
	{ "Tremolo speed", "Tremolo", 0.05f, 50, LOG, HERTZ },
	{ "Tremolo width", "Tremolo", 0, 1, LINEAR, PERCENT },
	{ "Wave curve", "Wave", 0, 1, LINEAR, PERCENT },
	{ "Triangle", "Wave", 0, 1, LINEAR, PERCENT },
	{ "2 Triangle", "2 Wave", 0, 1, LINEAR, PERCENT },
	{ "Slope", "Slope", 0, 1, LINEAR, FILTER_SLOPE },
	{ "2 Slope", "2 Slope", 0, 1, LINEAR, FILTER_SLOPE },
	{ "Octave", "Layers", -3, 3, LINEAR, WHOLE_OCTAVES },
	{ "Fifth", "Layers", 0, 1, LINEAR, OFF_OR_FIFTH },
	{ "2 Fifth", "Layers", 0, 1, LINEAR, OFF_OR_FIFTH },
	{ "Unison", "Voices", 1, 8, LINEAR, VOICE_COUNT },
	{ "Unison detune", "Voices", 0, 100, LINEAR, CENTS },
	{ "Low keys bright", "Keyboard", -2, 2, LINEAR, OCTAVES },
	{ "High keys bright", "Keyboard", -2, 2, LINEAR, OCTAVES },
	{ "Low keys loud", "Keyboard", -1, 1, LINEAR, PERCENT },
	{ "High keys loud", "Keyboard", -1, 1, LINEAR, PERCENT },
	{ "Sustain kind", "Pedals", 0, 1, LINEAR, SUSTAIN_KIND },
	{ "Pedal to wah", "Pedals", 0, 4, LINEAR, OCTAVES },
	{ "Echo", "Echo", 0, 1, LINEAR, PERCENT },
	{ "Echo time", "Echo", 0.02f, 4, LOG, SECONDS },
	{ "Echo repeats", "Echo", 0, 0.98f, LINEAR, PERCENT },
	{ "Echo tone", "Echo", 0, 1, LINEAR, PERCENT },
	{ "Echo wobble", "Echo", 0, 1, LINEAR, PERCENT },
	{ "Echo sides", "Echo", 0, 1, LINEAR, PERCENT },
	{ "Reverb", "Reverb", 0, 1, LINEAR, PERCENT },
	{ "Reverb length", "Reverb", 0.3f, 30, LOG, SECONDS },
	{ "Reverb tone", "Reverb", 0, 1, LINEAR, PERCENT },
	{ "Reverb gap", "Reverb", 0, 0.2f, LINEAR, SECONDS },
	{ "Chorus depth", "Chorus", 0, 1, LINEAR, PERCENT },
	{ "Drive", "Analog", 0, 1, LINEAR, PERCENT },
	{ "Warmth", "Analog", 0, 1, LINEAR, PERCENT },
	{ "Drift", "Analog", 0, 1, LINEAR, PERCENT },
	{ "Bass", "Analog", 0, 1, LINEAR, PERCENT },
	{ "Pan sweep", "Pan", 0, 1, LINEAR, PERCENT },
	{ "Pan speed", "Pan", 0.02f, 40, LOG, HERTZ },
	{ "Layers apart", "Pan", 0, 1, LINEAR, PERCENT },
	{ "Pan per note", "Pan", 0, 1, LINEAR, SHARED_OR_OWN },
	{ "Press to pan", "Pan", 0, 1, LINEAR, PERCENT },
};

// A control that is one of two things, shown as a switch.
inline bool is_switch(int id) {
	const Unit unit = PARAMS[id].unit;
	return unit == SMOOTH_OR_STEPS || unit == SHARED_OR_OWN || unit == FILTER_SLOPE || unit == OFF_OR_FIFTH || unit == SUSTAIN_KIND;
}

inline float clamp01(float x) { return x > 0.0f ? (x < 1.0f ? x : 1.0f) : 0.0f; }

// 0..1 -> the real value (Hz, seconds, ...), and back.
inline float to_value(int id, float position) {
	const Param &p = PARAMS[id];
	const float part = p.curve == SQUARED ? position * position : position;
	const float v = p.curve == LOG ? p.min * std::pow(p.max / p.min, position) : p.min + part * (p.max - p.min);
	const bool whole = p.unit == WHOLE_OCTAVES || p.unit == SEMITONES || p.unit == SMOOTH_OR_STEPS || p.unit >= LFO_SHAPES;
	return whole ? std::round(v) : v;
}

inline float to_position(int id, float value) {
	const Param &p = PARAMS[id];
	if (p.curve == LOG) {
		return clamp01(std::log(value / p.min) / std::log(p.max / p.min));
	}
	const float part = clamp01((value - p.min) / (p.max - p.min));
	return p.curve == SQUARED ? std::sqrt(part) : part;
}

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
		case LFO_SHAPES: {
			const char *const names[] = { "Sine", "Ramp down", "Ramp up", "Square", "Noise" };
			std::snprintf(out, size, "%s", names[static_cast<int>(v)]);
			break;
		}
		case SHARED_OR_OWN: std::snprintf(out, size, "%s", v > 0.5f ? "Own" : "Shared"); break;
		case FILTER_SLOPE: std::snprintf(out, size, "%s", v > 0.5f ? "24 dB" : "12 dB"); break;
		case OFF_OR_FIFTH: std::snprintf(out, size, "%s", v > 0.5f ? "+ a fifth" : "Off"); break;
		case VOICE_COUNT: std::snprintf(out, size, "%.0f voice%s", v, v > 1 ? "s" : ""); break;
		case SUSTAIN_KIND: std::snprintf(out, size, "%s", v > 0.5f ? "II" : "I"); break;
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
