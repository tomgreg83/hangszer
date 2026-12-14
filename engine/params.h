// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
// GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
#pragma once
#include <cmath>
#include <cstdio>

#include "arp.h"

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
	// Playing held keys one at a time, in step with the clock. Ready-made sounds leave these alone.
	ARP_MODE, ARP_RATE, ARP_OCTAVES, ARP_GATE,
	// Fades the reverb from its plain room into the cloud: a shimmer into a larger room where every echo drifts.
	REVERB_CLOUD,
	// How far apart the reverb's left and right are, in either kind.
	REVERB_WIDTH,
	PARAM_COUNT
};
inline constexpr int LAYER_SIZE = SAW_2 - SAW;
inline constexpr int TOUCH_SIZE = HIT_BRIGHT_2 - HIT_BRIGHT;

// LOG: the same knob distance multiplies by the same amount (for Hz and seconds). SQUARED: finer near zero, and can be zero.
enum Curve { LINEAR, LOG, SQUARED };
enum Unit { PERCENT, HERTZ, OCTAVES, SECONDS, CENTS, WHOLE_OCTAVES, SEMITONES, PER_OCTAVE, SMOOTH_OR_STEPS, DECIBELS,
	LFO_SHAPES, SHARED_OR_OWN, FILTER_SLOPE, OFF_OR_FIFTH, VOICE_COUNT, SUSTAIN_KIND, ARP_MODES, ARP_RATES, ARP_RANGE };

struct Param {
	const char *name;
	const char *section;
	float min, max;
	Curve curve;
	Unit unit;
};

inline const Param PARAMS[PARAM_COUNT] = {
	{ "I VCO Saw", "I VCO", 0, 1, LINEAR, PERCENT },
	{ "I VCO Square", "I VCO", 0, 1, LINEAR, PERCENT },
	{ "I VCO PW", "I VCO", 0.05f, 0.5f, LINEAR, PERCENT },
	{ "I VCO Sine", "I VCO", 0, 1, LINEAR, PERCENT },
	{ "I VCO Noise", "I VCO", 0, 1, LINEAR, PERCENT },
	{ "I VCF HPF", "I VCF", 20, 16000, LOG, HERTZ },
	{ "I VCF RES H", "I VCF", 0, 1, LINEAR, PERCENT },
	{ "I VCF LPF", "I VCF", 20, 20000, LOG, HERTZ },
	{ "I VCF RES L", "I VCF", 0, 1, LINEAR, PERCENT },
	{ "I VCF IL", "I VCF EG", -8, 0, LINEAR, OCTAVES },
	{ "I VCF AL", "I VCF EG", 0, 8, LINEAR, OCTAVES },
	{ "I VCF Attack", "I VCF EG", 0.001f, 60, LOG, SECONDS },
	{ "I VCF Decay", "I VCF EG", 0.005f, 60, LOG, SECONDS },
	{ "I VCF Release", "I VCF EG", 0.005f, 60, LOG, SECONDS },
	{ "I VCA Attack", "I VCA", 0.001f, 60, LOG, SECONDS },
	{ "I VCA Decay", "I VCA", 0.005f, 60, LOG, SECONDS },
	{ "I VCA Sustain", "I VCA", 0, 1, LINEAR, PERCENT },
	{ "I VCA Release", "I VCA", 0.005f, 60, LOG, SECONDS },
	{ "I VCA Level", "I VCA", 0, 1, LINEAR, PERCENT },

	{ "II VCO Saw", "II VCO", 0, 1, LINEAR, PERCENT },
	{ "II VCO Square", "II VCO", 0, 1, LINEAR, PERCENT },
	{ "II VCO PW", "II VCO", 0.05f, 0.5f, LINEAR, PERCENT },
	{ "II VCO Sine", "II VCO", 0, 1, LINEAR, PERCENT },
	{ "II VCO Noise", "II VCO", 0, 1, LINEAR, PERCENT },
	{ "II VCF HPF", "II VCF", 20, 16000, LOG, HERTZ },
	{ "II VCF RES H", "II VCF", 0, 1, LINEAR, PERCENT },
	{ "II VCF LPF", "II VCF", 20, 20000, LOG, HERTZ },
	{ "II VCF RES L", "II VCF", 0, 1, LINEAR, PERCENT },
	{ "II VCF IL", "II VCF EG", -8, 0, LINEAR, OCTAVES },
	{ "II VCF AL", "II VCF EG", 0, 8, LINEAR, OCTAVES },
	{ "II VCF Attack", "II VCF EG", 0.001f, 60, LOG, SECONDS },
	{ "II VCF Decay", "II VCF EG", 0.005f, 60, LOG, SECONDS },
	{ "II VCF Release", "II VCF EG", 0.005f, 60, LOG, SECONDS },
	{ "II VCA Attack", "II VCA", 0.001f, 60, LOG, SECONDS },
	{ "II VCA Decay", "II VCA", 0.005f, 60, LOG, SECONDS },
	{ "II VCA Sustain", "II VCA", 0, 1, LINEAR, PERCENT },
	{ "II VCA Release", "II VCA", 0.005f, 60, LOG, SECONDS },
	{ "II VCA Level", "II VCA", 0, 1, LINEAR, PERCENT },

	{ "Detune CH II", "Feet", 0, 100, LINEAR, CENTS },
	{ "Feet II", "Feet", -3, 3, LINEAR, WHOLE_OCTAVES },
	{ "I PWM Speed", "I PWM", 0.05f, 60, LOG, HERTZ },
	{ "I PWM Depth", "I PWM", 0, 1, LINEAR, PERCENT },
	{ "II PWM Speed", "II PWM", 0.05f, 60, LOG, HERTZ },
	{ "II PWM Depth", "II PWM", 0, 1, LINEAR, PERCENT },
	{ "LFO Speed", "Sub Osc", 0.02f, 200, LOG, HERTZ },
	{ "LFO VCO", "Sub Osc", 0, 1200, SQUARED, CENTS },
	{ "LFO VCF", "Sub Osc", 0, 6, LINEAR, OCTAVES },
	{ "LFO VCA", "Sub Osc", 0, 1, LINEAR, PERCENT },
	{ "Chorus", "Chorus", 0, 1, LINEAR, PERCENT },
	{ "Chorus Speed", "Chorus", 0.05f, 20, LOG, HERTZ },

	{ "I Initial Brilliance", "I Touch", 0, 6, LINEAR, OCTAVES },
	{ "I Initial Level", "I Touch", 0, 1, LINEAR, PERCENT },
	{ "I After Brilliance", "I Touch", 0, 6, LINEAR, OCTAVES },
	{ "I After Level", "I Touch", 0, 1, LINEAR, PERCENT },
	{ "II Initial Brilliance", "II Touch", 0, 6, LINEAR, OCTAVES },
	{ "II Initial Level", "II Touch", 0, 1, LINEAR, PERCENT },
	{ "II After Brilliance", "II Touch", 0, 6, LINEAR, OCTAVES },
	{ "II After Level", "II Touch", 0, 1, LINEAR, PERCENT },

	{ "KBD Follow", "Keyboard Control", 0, 1.5f, LINEAR, PERCENT },
	{ "Voice Detune", "Voice Variation", 0, 1, LINEAR, PERCENT },
	{ "Brilliance", "Master", -6, 6, LINEAR, OCTAVES },
	{ "Resonance", "Master", 0, 1, LINEAR, PERCENT },
	{ "Pitch Bend Range", "Master", 0, 24, LINEAR, SEMITONES },

	{ "Ring Modulation", "Ring Modulator", 0, 1, LINEAR, PERCENT },
	{ "Ring Speed", "Ring Modulator", 0.1f, 8000, LOG, HERTZ },
	{ "Ring Depth", "Ring Modulator", 0, 8, LINEAR, OCTAVES },
	{ "Ring Attack Time", "Ring Modulator", 0.001f, 20, LOG, SECONDS },
	{ "Ring Decay Time", "Ring Modulator", 0.01f, 30, LOG, SECONDS },
	{ "Portamento", "Portamento", 0, 6, SQUARED, PER_OCTAVE },
	{ "Glissando", "Portamento", 0, 1, LINEAR, SMOOTH_OR_STEPS },

	{ "Volume", "Output", -48, 6, LINEAR, DECIBELS },

	{ "Vary VCO Pitch", "Voice Variation", 0, 1, SQUARED, PERCENT },
	{ "Vary PW", "Voice Variation", 0, 1, SQUARED, PERCENT },
	{ "Vary VCF Cutoff", "Voice Variation", 0, 1, SQUARED, PERCENT },
	{ "Vary VCF Resonance", "Voice Variation", 0, 1, SQUARED, PERCENT },
	{ "Vary EG Times", "Voice Variation", 0, 1, SQUARED, PERCENT },
	{ "Vary Touch", "Voice Variation", 0, 1, SQUARED, PERCENT },
	{ "LFO Function", "Sub Osc", 0, 4, LINEAR, LFO_SHAPES },
	{ "LFO per note", "Sub Osc", 0, 1, LINEAR, SHARED_OR_OWN },
	{ "Initial Pitch Bend", "Touch", 0, 1200, SQUARED, CENTS },
	{ "After LFO Speed", "Touch", 0, 6, LINEAR, OCTAVES },
	{ "After VCO", "Touch", 0, 600, SQUARED, CENTS },
	{ "After VCF", "Touch", 0, 6, LINEAR, OCTAVES },
	{ "Tremolo", "Tremolo", 0, 1, LINEAR, PERCENT },
	{ "Tremolo Speed", "Tremolo", 0.05f, 50, LOG, HERTZ },
	{ "Tremolo Stereo", "Tremolo", 0, 1, LINEAR, PERCENT },
	{ "VCO Curve", "VCO", 0, 1, LINEAR, PERCENT },
	{ "I VCO Triangle", "I VCO", 0, 1, LINEAR, PERCENT },
	{ "II VCO Triangle", "II VCO", 0, 1, LINEAR, PERCENT },
	{ "I VCF Slope", "I VCF", 0, 1, LINEAR, FILTER_SLOPE },
	{ "II VCF Slope", "II VCF", 0, 1, LINEAR, FILTER_SLOPE },
	{ "Feet I", "Feet", -3, 3, LINEAR, WHOLE_OCTAVES },
	{ "I Fifth", "I Feet", 0, 1, LINEAR, OFF_OR_FIFTH },
	{ "II Fifth", "II Feet", 0, 1, LINEAR, OFF_OR_FIFTH },
	{ "Unison Voices", "Unison", 1, 8, LINEAR, VOICE_COUNT },
	{ "Unison Detune", "Unison", 0, 100, LINEAR, CENTS },
	{ "KBD Brilliance Low", "Keyboard Control", -2, 2, LINEAR, OCTAVES },
	{ "KBD Brilliance High", "Keyboard Control", -2, 2, LINEAR, OCTAVES },
	{ "KBD Level Low", "Keyboard Control", -1, 1, LINEAR, PERCENT },
	{ "KBD Level High", "Keyboard Control", -1, 1, LINEAR, PERCENT },
	{ "Sustain Mode", "Foot Pedals", 0, 1, LINEAR, SUSTAIN_KIND },
	{ "EXP Wah", "Foot Pedals", 0, 4, LINEAR, OCTAVES },
	{ "Delay Mix", "Delay", 0, 1, LINEAR, PERCENT },
	{ "Delay Time", "Delay", 0.02f, 4, LOG, SECONDS },
	{ "Delay Feedback", "Delay", 0, 0.98f, LINEAR, PERCENT },
	{ "Delay Tone", "Delay", 0, 1, LINEAR, PERCENT },
	{ "Delay Wow", "Delay", 0, 1, LINEAR, PERCENT },
	{ "Delay Ping-Pong", "Delay", 0, 1, LINEAR, PERCENT },
	{ "Reverb Mix", "Reverb", 0, 1, LINEAR, PERCENT },
	{ "Reverb Decay", "Reverb", 0.3f, 30, LOG, SECONDS },
	{ "Reverb Tone", "Reverb", 0, 1, LINEAR, PERCENT },
	{ "Reverb Pre-Delay", "Reverb", 0, 0.2f, LINEAR, SECONDS },
	{ "Chorus Depth", "Chorus", 0, 1, LINEAR, PERCENT },
	{ "Drive", "Analog", 0, 1, LINEAR, PERCENT },
	{ "Warmth", "Analog", 0, 1, LINEAR, PERCENT },
	{ "Drift", "Analog", 0, 1, LINEAR, PERCENT },
	{ "Bass", "Analog", 0, 1, LINEAR, PERCENT },
	{ "Auto-Pan Depth", "Pan", 0, 1, LINEAR, PERCENT },
	{ "Auto-Pan Speed", "Pan", 0.02f, 40, LOG, HERTZ },
	{ "Pan I/II", "Pan", 0, 1, LINEAR, PERCENT },
	{ "Pan per note", "Pan", 0, 1, LINEAR, SHARED_OR_OWN },
	{ "After Pan", "Pan", 0, 1, LINEAR, PERCENT },
	{ "Arp Mode", "Arpeggiator", 0, 5, LINEAR, ARP_MODES },
	{ "Arp Rate", "Arpeggiator", 0, ARP_RATE_COUNT - 1, LINEAR, ARP_RATES },
	{ "Arp Octaves", "Arpeggiator", 1, 4, LINEAR, ARP_RANGE },
	{ "Arp Gate", "Arpeggiator", 0.05f, 1, LINEAR, PERCENT },
	{ "Reverb Cloud", "Reverb", 0, 1, LINEAR, PERCENT },
	{ "Reverb Width", "Reverb", 0, 1, LINEAR, PERCENT },
};

// A control that is one of two things, shown as a switch.
inline bool is_switch(int id) {
	const Unit unit = PARAMS[id].unit;
	return unit == SMOOTH_OR_STEPS || unit == SHARED_OR_OWN || unit == FILTER_SLOPE || unit == OFF_OR_FIFTH || unit == SUSTAIN_KIND;
}

// What choosing a ready-made sound moves: not the loudness, and not how you are playing.
inline bool preset_sets(int id) { return id != MASTER_GAIN && (id < ARP_MODE || id > ARP_GATE); }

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
		case WHOLE_OCTAVES: std::snprintf(out, size, "%d'", 64 >> static_cast<int>(3.0f + v)); break;    // organ footage, as on the CS-80: 8' is at pitch
		case SEMITONES: std::snprintf(out, size, "%.0f semi", v); break;
		case PER_OCTAVE:
			if (v < 0.001f) {
				std::snprintf(out, size, "off");
			} else {
				std::snprintf(out, size, "%.2f s/oct", v);
			}
			break;
		case LFO_SHAPES: {
			const char *const names[] = { "Sine", "Saw down", "Saw up", "Square", "Noise" };
			std::snprintf(out, size, "%s", names[static_cast<int>(v)]);
			break;
		}
		case ARP_MODES: {
			const char *const names[] = { "Off", "Up", "Down", "Up-Down", "As played", "Random" };
			std::snprintf(out, size, "%s", names[static_cast<int>(v)]);
			break;
		}
		case ARP_RATES: std::snprintf(out, size, "%s", ARP_RATE_NAMES[static_cast<int>(v)]); break;
		case ARP_RANGE: std::snprintf(out, size, "%.0f oct", v); break;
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
