// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
// GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>

#include "arp.h"
#include "effects.h"
#include "params.h"
#include "presets.h"

// A two-layer synth in the spirit of the big 70s polysynths. Each note has two layers, each with:
// saw + square + noise -> high-pass -> low-pass (both resonant), then the sine joins, then volume. A sweep moves both
// filters, they follow the keyboard, and how hard a key is hit and pressed changes brightness and loudness.
// Slow oscillators (LFOs) keep the sound moving. A ring modulator and a stereo chorus work on the whole thing, and a
// new note can glide in from the one before.
namespace synth {

// MIDI note 69 = A4 = 440 Hz. An octave (12 notes) doubles it.
inline float note_to_hz(int note) { return 440.0f * std::pow(2.0f, (note - 69) / 12.0f); }

// Smooths the sharp corners of saw and square waves, which would otherwise add tones that are out of tune with the
// note ("polyBLEP"). Spread over two samples each side of the corner; from the phase alone, so it adds no delay.
inline float blep(float t, float step) {
	if (step < 0.2f) {
		const float reach = 2.0f * step;
		float d;    // samples from the corner
		if (t < reach) {
			d = t / step;
		} else if (t > 1.0f - reach) {
			d = (t - 1.0f) / step;
		} else {
			return 0.0f;
		}
		const float far = 2.0f - std::fabs(d), near = std::fmax(0.0f, 1.0f - std::fabs(d));
		const float size = far * far * far * far / 12.0f - near * near * near * near / 3.0f;
		return d < 0.0f ? size : -size;
	}
	if (t < step) {    // very high notes, where the corners would reach into each other
		t /= step;
		return t + t - t * t - 1.0f;
	}
	if (t > 1.0f - step) {
		t = (t - 1.0f) / step;
		return t * t + t + t + 1.0f;
	}
	return 0.0f;
}

// A 12 dB/octave filter that stays stable while its cut-off moves (state variable filter, "TPT" form).
struct Filter {
	float a = 0.0f, b = 0.0f;
	void step(float in, float g, float k, float &low, float &high) {
		const float a1 = 1.0f / (1.0f + g * (g + k));
		const float a2 = g * a1;
		const float v3 = in - b;
		const float v1 = a1 * a + a2 * v3;
		const float v2 = b + a2 * a + g * a2 * v3;
		a = 2.0f * v1 - a;
		b = 2.0f * v2 - b;
		low = v2;
		high = in - k * v1 - v2;
	}
};

// A safety for very big chords, with no latency. The volume eases down over a few milliseconds (an instant step is
// heard as noise), holds still, and lets go slowly. Ordinary chords never reach it: see HEADROOM.
struct Limiter {
	float gain = 1.0f, target = 1.0f;
	int held = 0;

	void next(float &l, float &r, float ceiling, float rate) {
		const float most = std::fmax(std::fabs(l), std::fabs(r));
		const float fits = most > ceiling ? ceiling / most : 1.0f;
		if (most == 0.0f) {    // silence: the next sound starts at full level
			gain = target = 1.0f;
			held = 0;
		} else if (fits < target) {
			target = fits;
			held = static_cast<int>(0.5f * rate);
		} else if (held > 0) {
			held--;
		} else {
			target += (1.0f - target) / (2.0f * rate);
		}
		gain += (target - gain) / (0.004f * rate);
		if (most * gain > 0.98f) {    // the last resort, for a huge chord: a step is still better than clipping
			gain = 0.98f / most;
		}
		l *= gain;
		r *= gain;
	}
};

class Synth {
public:
	static constexpr int VOICES = 16;
	static constexpr float HEADROOM = 0.15f;    // how loud one note is in the mix: low enough for chords to add up

	Synth() {
		for (int i = 0; i < PARAM_COUNT; i++) {
			target[i] = position[i] = default_position(i);
		}
		echo.set_sample_rate(sample_rate);
		reverb.set_sample_rate(sample_rate);
		cloud.set_sample_rate(sample_rate);
		update(1.0f);
	}

	void set_sample_rate(float rate) {
		sample_rate = rate;
		echo.set_sample_rate(rate);
		reverb.set_sample_rate(rate);
		cloud.set_sample_rate(rate);
		update(1.0f);
	}

	void set_param(int id, float to) {
		if (id >= 0 && id < PARAM_COUNT) {
			target[id] = clamp01(to);
		}
	}

	// `id` names the key being held, so the same key can be let go later even if its pitch has changed since.
	// With the arpeggiator on, the key is only held: the clock decides when it sounds.
	void note_on(int id, int note, float velocity) {
		follow_arp_knob();
		for (int i = ending_count - 1; i >= 0; i--) {    // a note struck again is not ended by its earlier self
			if (ending[i].id == id) {
				ending[i] = ending[--ending_count];
			}
		}
		if (!arping) {
			sound(id, note, velocity);
			return;
		}
		const bool first = arp.count == 0;
		arp.press(id, note, clamp01(velocity));
		if (first) {
			start_arp();
		}
	}

	// Starts a note on the next beat line, lines being `grid` beats apart (1 is a quarter note, 0.5 an eighth), for
	// events that should sound in time. It lasts `length` beats, or with 0 until `note_off`. A grid of 0: now.
	void note_on_beat(int id, int note, float velocity, double grid, double length) {
		if (waiting_count < TIMED) {
			waiting[waiting_count++] = { id, note, velocity, grid, grid > 0.0 ? beats.line(grid) : beats.beat, length };
		}
	}

	// Beats a minute. A DAW's tempo arrives here; an app sets its own.
	void set_tempo(double bpm) { beats.tempo = std::fmax(20.0, std::fmin(bpm, 300.0)); }
	double beat() const { return beats.beat; }

	// Moves the clock, for example to put two synths on the same beat. What was waiting moves with it.
	void set_beat(double to) {
		const double shift = to - beats.beat;
		beats.beat = to;
		if (std::fabs(shift) < 0.01) {    // rounding, not a jump
			return;
		}
		for (int i = 0; i < ending_count; i++) {
			ending[i].at += shift;
		}
		for (int i = 0; i < waiting_count; i++) {
			waiting[i].at = waiting[i].grid > 0.0 ? beats.line(waiting[i].grid) : to;
		}
		arp.off += shift;
		arp.next = beats.grid ? beats.line(step_beats()) : arp.next + shift;
	}

	// For a plug-in: where the DAW's song is, and whether it is playing. While it plays, steps fall on its beats.
	void sync(double song_beat, bool playing) {
		const bool started = playing && !beats.grid;
		beats.grid = playing;
		if (!playing) {
			return;
		}
		set_beat(song_beat);
		if (started) {
			arp.next = beats.line(step_beats());
		}
	}

	// An id below 0 lets everything go. With the pedal down a note keeps sounding, unless `at_once` says otherwise.
	void note_off(int id, bool at_once = false) {
		for (int i = waiting_count - 1; i >= 0; i--) {    // not started yet: it never will
			if (id < 0 || waiting[i].id == id) {
				waiting[i] = waiting[--waiting_count];
			}
		}
		lift(id, at_once);
	}

private:
	// The key comes up. What is still waiting for its beat is left alone.
	void lift(int id, bool at_once) {
		for (int i = arp.count - 1; i >= 0; i--) {
			if (id < 0 || arp.keys[i].id == id) {
				if (sustain && id >= 0 && !at_once) {
					arp.keys[i].pedalled = true;
				} else {
					arp.remove(i);
				}
			}
		}
		if (arp.count == 0) {
			stop_step();
		}
		let_go_of(id, at_once);
	}

	// Plays a note.
	void sound(int id, int note, float velocity) {
		bool sounding = false, holding = false;
		for (const Voice &v : voices) {
			sounding = sounding || v.active;
			holding = holding || (v.active && !v.released && !v.pedalled);
		}
		if (!sounding) {    // from silence, settings apply at once instead of gliding there
			update(1.0f);
			gain_now = gain;
		}
		ring_rising = ring_rising || !holding;    // the ring sweep starts again only after all keys were up
		// Notes struck together count as one chord: each glides from whatever was played before the chord.
		const float to = (note - 60) / 12.0f;
		const bool new_chord = !played || clock - chord_at > static_cast<uint64_t>(0.03f * sample_rate);
		if (new_chord) {
			chord_glides = played;
			chord_from = latest_pitch();
			chord_at = clock;
			if (value[SUSTAIN_MODE] > 0.5f) {    // only the latest chord rings on
				for (Voice &v : voices) {
					if (v.active && (v.released || v.pedalled)) {
						release(v);    // the pedal no longer holds it
						v.cut = true;
					}
				}
			}
		}
		const int parts = static_cast<int>(value[UNISON]);
		for (int part = 0; part < parts; part++) {
			Voice &v = pick(id, part);
			const int slot = static_cast<int>(&v - voices.data());
			if (!v.active) {
				v = Voice();
				v.noise = 0x9e3779b9u * (counter + 1);
				for (int l = 0; l < LAYERS; l++) {
					v.layer[l].sweep = value[l * LAYER_SIZE + SWEEP_START];
					v.layer[l].phase = random(v) * 0.5f + 0.5f;    // the two layers never start in step
					v.layer[l].wobble = random(v) * 0.5f + 0.5f;
					v.layer[l].off_pitch = random(v);    // no two notes are built quite alike
					v.layer[l].off_cut = random(v);
					v.layer[l].drift_slow = 0.5f * scatter(slot, l, DRIFT_SLOW);
					v.layer[l].drift_fast = 0.5f * scatter(slot, l, DRIFT_FAST);
					v.layer[l].drift = 0.7f * std::sin(v.layer[l].drift_slow * TURN) + 0.3f * std::sin(v.layer[l].drift_fast * TURN);
				}
				v.lfo_phase = value[LFO_OWN] > 0.5f ? 0.5f + 0.5f * scatter(slot, 0, LFO_START) : lfo_phase;
				v.pan_phase = 0.5f + 0.5f * scatter(slot, 1, LFO_START);
			}
			v.active = true;
			v.released = false;
			v.pedalled = false;
			v.cut = false;
			v.id = id;
			v.note = note;
			v.part = part;
			v.age = ++counter;
			v.velocity = clamp01(velocity);
			v.own_pressure = 0.0f;
			v.tuning_to = v.tuning = 0.0f;
			v.apart = parts > 1 ? (part / (parts - 1.0f) - 0.5f) * value[UNISON_DETUNE] / 1200.0f : 0.0f;
			v.level = parts > 1 ? 1.0f / std::sqrt(static_cast<float>(parts)) : 1.0f;
			set_pitch(v, note);
			v.glide = chord_glides ? chord_from - to : 0.0f;
			v.swoop = -value[HIT_BEND] * v.velocity / 1200.0f;    // a hard hit starts below the note and slides up
			v.lfo_rate = 1.0f + 0.06f * scatter(slot, 0, LFO_RATE);
			v.touch = 1.0f + 0.6f * value[VARY_TOUCH] * scatter(slot, 0, TOUCH_AMOUNT);
			for (int l = 0; l < LAYERS; l++) {
				Layer &layer = v.layer[l];
				for (int what = 0; what < FIXED; what++) {
					layer.fixed[what] = scatter(slot, l, what);
				}
				layer.pace = std::exp2(layer.fixed[TIMES] * value[VARY_TIMES]);
				layer.stage = ATTACKING;
				layer.sweep_rising = true;
			}
			if (part == 0) {
				played = true;
				latest = slot;
				latest_age = v.age;
				latest_to = to;
			}
		}
		for (Voice &v : voices) {    // the key had more voices last time than now
			if (v.active && v.id == id && v.part >= parts) {
				release(v);
			}
		}
	}

	// Lets the voices of a note go.
	void let_go_of(int id, bool at_once) {
		for (Voice &v : voices) {
			if (v.active && (id < 0 || v.id == id)) {
				if (sustain && id >= 0 && !at_once) {
					v.pedalled = true;
				} else {
					release(v);
				}
			}
		}
	}

public:
	// A held key changes pitch (octave or mode switched) without starting over.
	void move_note(int id, int note) {
		const int key = arp.find(id);
		if (key >= 0) {
			arp.keys[key].note = note;
		}
		for (Voice &v : voices) {
			if (v.active && v.id == id && !v.released) {
				set_pitch(v, note);
			}
		}
	}

	// How hard a held key is pressed, 0..1. An id below 0 is the pressure of the whole keyboard.
	void set_pressure(int id, float to) {
		if (id < 0) {
			shared_pressure = clamp01(to);
			return;
		}
		const int key = arp.find(id);
		if (key >= 0) {    // remembered for the steps to come, and given to the one sounding
			arp.keys[key].pressure = clamp01(to);
			id = arp.source == id ? arp.voice : id;
		}
		for (Voice &v : voices) {
			if (v.active && v.id == id) {
				v.own_pressure = clamp01(to);
			}
		}
	}

	// Bends one note (an id below 0: every sounding note) by this many semitones.
	void set_tuning(int id, float semitones) {
		for (int i = 0; i < arp.count; i++) {
			if (id < 0 || arp.keys[i].id == id) {
				arp.keys[i].bend = semitones;
			}
		}
		if (arp.find(id) >= 0 && arp.source == id) {
			id = arp.voice;
		}
		for (Voice &v : voices) {
			if (v.active && (id < 0 || v.id == id)) {
				v.tuning_to = semitones;
			}
		}
	}

	// The pitch wheel, -1..1. The "Bend range" control says how far that is.
	void set_wheel(float to) { wheel_to = std::fmax(-1.0f, std::fmin(to, 1.0f)); }

	// The expression pedal, 0..1. All the way down (1) until something moves it.
	void set_expression(float to) { expression_to = clamp01(to); }

	// The sustain pedal.
	void set_sustain(bool down) {
		sustain = down;
		if (down) {
			return;
		}
		for (int i = arp.count - 1; i >= 0; i--) {
			if (arp.keys[i].pedalled) {
				arp.remove(i);
			}
		}
		if (arp.count == 0) {
			stop_step();
		}
		for (Voice &v : voices) {
			if (v.active && v.pedalled) {
				release(v);
			}
		}
	}

	void reset() {
		gain_now = gain;
		voices = {};
		arp = Arp();
		arping = false;
		waiting_count = ending_count = 0;
		beats.beat = 0.0;
		beats.grid = false;
		delay[0] = {};
		delay[1] = {};
		echo.clear();
		reverb.clear();
		cloud.clear();
		sustain = false;
		shared_pressure = wheel = wheel_to = 0.0f;
		expression = expression_to = 1.0f;
		trem_phase = lfo_phase = 0.0f;
		tone[0] = tone[1] = Tone();
		mix_limiter = out_limiter = Limiter();
		copy[0] = copy[1] = side_low[0] = side_low[1] = pan_phase = 0.0f;
		played = ring_rising = false;
		ring_level = ring_phase = 0.0f;
	}

	// One moment of sound, left and right.
	void next(float &left, float &right) {
		if (tick == 0) {
			update(smoothing);
			follow_arp_knob();
		}
		run_clock();
		tick = (tick + 1) % CONTROL_EVERY;
		advance(lfo_phase, value[LFO_SPEED]);
		if (value[LFO_SHAPE] > 3.5f) {
			hiss = random(hiss_state);
		}
		advance(pwm_phase[0], value[PWM_SPEED]);
		advance(pwm_phase[1], value[PWM_SPEED_2]);
		lfo = wave(lfo_phase);
		expression += (expression_to - expression) * finger_smoothing;
		wheel += (wheel_to - wheel) * finger_smoothing;
		advance(pan_phase, value[PAN_SPEED]);
		float both[2] = { 0.0f, 0.0f };
		for (Voice &v : voices) {
			if (v.active) {
				render(v, both);
			}
		}
		clock++;
		// The ring modulator: everything multiplied by a sine. Its speed climbs once, then falls back.
		if (ring_rising) {
			ring_level += 1.0f / (value[RING_ATTACK] * sample_rate);
			if (ring_level >= 1.0f) {
				ring_level = 1.0f;
				ring_rising = false;
			}
		} else {
			ring_level -= ring_level * ring_fall_step;
		}
		if (value[RING_MIX] > 0.0f) {
			advance(ring_phase, std::fmin(value[RING_SPEED] * std::exp2(ring_level * value[RING_DEPTH]), 0.45f * sample_rate));
			const float rung = 1.0f - value[RING_MIX] + value[RING_MIX] * std::sin(ring_phase * TURN);
			both[0] *= rung;
			both[1] *= rung;
		}
		both[0] *= HEADROOM;
		both[1] *= HEADROOM;
		shape(both);
		chorus(both, left, right);
		if (value[TREMOLO] > 0.0f) {
			advance(trem_phase, value[TREMOLO_SPEED]);
			const float swing = std::sin(trem_phase * TURN);
			left *= 1.0f - value[TREMOLO] * (0.5f + 0.5f * swing);
			right *= 1.0f - value[TREMOLO] * (0.5f + 0.5f * swing * (1.0f - 2.0f * value[TREMOLO_WIDTH]));
		}
		left *= expression;    // the pedal comes before the effects, so their tails ring on
		right *= expression;
		echo.next(left, right, value[ECHO], value[ECHO_TIME], value[ECHO_REPEATS], value[ECHO_TONE], value[ECHO_WOBBLE], value[ECHO_SIDES]);
		reverberate(left, right);
		left = std::fabs(left) < 1e-9f ? 0.0f : left;    // the effects' tiny number must not leak out: silence is silence
		right = std::fabs(right) < 1e-9f ? 0.0f : right;
		if (value[ECHO] > 0.0f || value[REVERB] > 0.0f) {
			// Echo and reverb add up: turned down when that gets too loud, rather than clipped.
			out_limiter.next(left, right, 0.95f, sample_rate);
		}
		gain_now += (gain - gain_now) * finger_smoothing;    // a jump of the volume knob would click
		left *= gain_now;
		right *= gain_now;
	}

private:
	// The plain room, the cloud, or on the way from one to the other both at once, faded between.
	void reverberate(float &left, float &right) {
		const float mix = value[REVERB], part = value[REVERB_CLOUD], width = value[REVERB_WIDTH];
		if (part >= 1.0f - SILENT) {
			reverb.next(left, right, 0.0f, value[REVERB_LENGTH], value[REVERB_TONE], value[REVERB_GAP], width);
			cloud.next(left, right, mix, value[REVERB_LENGTH], value[REVERB_TONE], value[REVERB_GAP], width);
			return;
		}
		float other[2] = { left, right };
		reverb.next(left, right, mix, value[REVERB_LENGTH], value[REVERB_TONE], value[REVERB_GAP], width);
		const bool clouded = part > SILENT;
		cloud.next(other[0], other[1], clouded ? mix : 0.0f, value[REVERB_LENGTH], value[REVERB_TONE], value[REVERB_GAP], width);
		if (clouded) {
			left += (other[0] - left) * part;
			right += (other[1] - right) * part;
		}
	}

	static constexpr int CONTROL_EVERY = 16;
	static constexpr int LAYERS = 2;
	static constexpr int DELAY = 8192;    // long enough for the chorus up to 192 kHz
	static constexpr float TURN = 6.2831853f;
	enum Stage { ATTACKING, DECAYING, RELEASING, DONE };
	// What each voice has of its own, always the same for that voice. The first FIXED are per layer.
	enum Own { TUNE, WIDTH, LOW_CUT, HIGH_CUT, LOW_RESO, HIGH_RESO, TIMES, FIXED, LFO_START, LFO_RATE, TOUCH_AMOUNT, DRIFT_SLOW, DRIFT_FAST };

	struct Layer {
		bool sweep_rising = false;
		float phase = 0.0f, wobble = 0.0f, level = 0.0f, sweep = 0.0f;
		float off_pitch = 0.0f, off_cut = 0.0f;    // -1..1: how this note differs from the others
		float loud = -1.0f;    // how hard it was hit, as loudness: eased there, so a new strike does not click
		Stage stage = ATTACKING;
		float fixed[FIXED] = {};    // -1..1, see Own
		float pace = 1.0f;    // how fast this voice's envelopes run
		float drift_slow = 0.0f, drift_fast = 0.0f, drift = 0.0f;
		Filter high, low, high2, low2;
	};

	static constexpr int TIMED = 64;
	static constexpr int ARP_VOICE = 1 << 28;    // ids of the arpeggiator's own notes, far from any key's
	struct Waiting {
		int id, note;
		float velocity;
		double grid, at, length;
	};
	struct Ending {
		int id;
		double at;
	};

	struct Voice {
		int note = 60;
		bool active = false;
		bool released = false;
		bool pedalled = false;    // the key is up, the pedal holds it
		int id = 0;
		uint32_t age = 0;
		uint32_t noise = 1;
		float hz = 440.0f, velocity = 1.0f;
		float octaves_from_c = 0.0f;    // the key's distance from middle C
		float own_pressure = 0.0f, pressure = 0.0f;
		float tuning_to = 0.0f, tuning = 0.0f;    // semitones
		float glide = 0.0f;    // octaves still to travel
		bool cut = false;    // ringing on, and about to be silenced by a newer chord
		int part = 0;    // which of the key's unison voices
		float apart = 0.0f, level = 1.0f;    // unison: its detune in octaves, and its share of the loudness
		float swoop = 0.0f;    // octaves still to slide up after a hard hit
		float lfo_phase = 0.0f, lfo_rate = 1.0f, touch = 1.0f, pan_phase = 0.0f;
		Layer layer[LAYERS];
	};

	std::array<Voice, VOICES> voices{};
	float target[PARAM_COUNT], position[PARAM_COUNT], value[PARAM_COUNT];
	float sample_rate = 44100.0f, smoothing = 0.1f, finger_smoothing = 0.01f;
	float wheel = 0.0f, wheel_to = 0.0f, shared_pressure = 0.0f;
	bool sustain = false;
	// Gliding: the latest note played, and where the current chord comes from.
	bool played = false, chord_glides = false;
	int latest = 0;
	uint32_t latest_age = 0;
	float latest_to = 0.0f, chord_from = 0.0f;
	uint64_t clock = 0, chord_at = 0;
	float gain = 1.0f;
	float gain_now = 1.0f;
	struct Tone {
		float offset = 0.0f, bass = 0.0f, lows = 0.0f, highs = 0.0f;
	};
	Tone tone[2];
	float copy[2] = {}, pan_phase = 0.0f;
	Limiter mix_limiter, out_limiter;
	float bass_step = 0.0f, bass_gain = 0.0f;
	float drive_push = 0.2f, drive_lean = 0.0f, drive_rest = 0.0f, drive_scale = 1.0f;
	float offset_step = 0.0f, lows_step = 0.0f, highs_step = 0.0f, copy_step = 0.0f;
	bool ring_rising = false;
	float ring_level = 0.0f, ring_phase = 0.0f, ring_fall_step = 0.0f;
	float decay_step[LAYERS] = {}, release_step[LAYERS] = {}, settle_step[LAYERS] = {}, fall_step[LAYERS] = {};
	float lfo_phase = 0, lfo = 0, chorus_phase = 0;
	float side_low[2] = {};
	float trem_phase = 0, hiss = 0, expression = 1.0f, expression_to = 1.0f;
	float swoop_keep = 0.0f, cut_step = 0.0f;
	uint32_t hiss_state = 0x2545f491u;
	float pwm_phase[LAYERS] = {};
	std::array<float, DELAY> delay[2] = {};
	int delay_at = 0;
	Echo echo;
	Reverb reverb;
	Cloud cloud;
	Clock beats;
	Arp arp;
	bool arping = false;
	Waiting waiting[TIMED] = {};
	Ending ending[TIMED] = {};
	int waiting_count = 0, ending_count = 0;
	uint32_t counter = 0;
	int tick = 0;

	// The arpeggiator's knobs are switches: read where they are set, not where they are gliding.
	float arp_knob(int id) const { return to_value(id, target[id]); }
	double step_beats() const { return ARP_STEP_BEATS[static_cast<int>(arp_knob(ARP_RATE))]; }

	void start_arp() {
		arp.step = 0;
		const double soon = beats.beat + 0.01 * beats.tempo / 60.0;    // 10 ms, so that a whole chord gets in
		if (!beats.grid) {
			arp.next = soon;
			return;
		}
		const double length = step_beats(), line = beats.line(length);
		arp.next = beats.beat - (line - length) < 0.2 * length ? soon : line;    // just after a line still counts
	}

	void stop_step() {
		if (arp.voice >= 0) {
			let_go_of(arp.voice, true);
			arp.voice = arp.source = -1;
		}
	}

	// Switching the arpeggiator on or off while keys are down keeps them held.
	void follow_arp_knob() {
		const bool want = arp_knob(ARP_MODE) > 0.5f;
		if (want == arping) {
			return;
		}
		arping = want;
		if (want) {
			for (const Voice &v : voices) {
				if (v.active && !v.released && v.part == 0) {
					arp.press(v.id, v.note, v.velocity);
					arp.keys[arp.find(v.id)].pedalled = v.pedalled;
				}
			}
			for (int i = 0; i < arp.count; i++) {
				let_go_of(arp.keys[i].id, true);
			}
			if (arp.count > 0) {
				start_arp();
			}
			return;
		}
		stop_step();
		for (int i = 0; i < arp.count; i++) {
			if (!arp.keys[i].pedalled) {
				sound(arp.keys[i].id, arp.keys[i].note, arp.keys[i].velocity);
			}
		}
		arp.count = 0;
	}

	void run_clock() {
		beats.advance(sample_rate);
		for (int i = 0; i < ending_count; i++) {
			if (beats.beat >= ending[i].at) {
				const int id = ending[i].id;
				ending[i--] = ending[--ending_count];
				lift(id, false);
			}
		}
		for (int i = 0; i < waiting_count; i++) {
			if (beats.beat >= waiting[i].at) {
				const Waiting start = waiting[i];
				waiting[i--] = waiting[--waiting_count];
				note_on(start.id, start.note, start.velocity);
				if (start.length > 0.0 && ending_count < TIMED) {
					ending[ending_count++] = { start.id, start.at + start.length };
				}
			}
		}
		if (arping && arp.count > 0) {
			run_arp();
		}
	}

	void run_arp() {
		const double length = step_beats();
		if (arp.next - beats.beat > length) {    // the steps just got shorter: do not sit out the old long one
			arp.next = beats.grid ? beats.line(length) : beats.beat + length;
		}
		if (arp.voice >= 0 && beats.beat >= arp.off) {
			stop_step();
		}
		if (beats.beat < arp.next) {
			return;
		}
		stop_step();
		int key = 0, note = 60;
		arp.choose(static_cast<int>(arp_knob(ARP_MODE)), static_cast<int>(arp_knob(ARP_OCTAVES)), 0.5f + 0.5f * random(hiss_state), key, note);
		const Arp::Key &from = arp.keys[key];
		arp.voice = ARP_VOICE + arp.made++ % 8;    // a few in turn, so each one's release can ring on
		arp.source = from.id;
		sound(arp.voice, note, from.velocity);
		for (Voice &v : voices) {
			if (v.active && v.id == arp.voice) {
				v.own_pressure = from.pressure;
				v.tuning_to = v.tuning = from.bend;
			}
		}
		arp.step++;
		arp.off = arp.next + arp_knob(ARP_GATE) * length;
		arp.next = beats.grid ? (std::floor(beats.beat / length + 1e-6) + 1.0) * length : arp.next + length;
	}

	// Knob moves glide over a few milliseconds, so they do not crackle.
	void update(float amount) {
		for (int i = 0; i < PARAM_COUNT; i++) {
			position[i] += (target[i] - position[i]) * amount;
			value[i] = to_value(i, position[i]);
		}
		smoothing = 1.0f - std::exp(-CONTROL_EVERY / (0.008f * sample_rate));
		finger_smoothing = 1.0f - std::exp(-1.0f / (0.008f * sample_rate));
		auto step = [&](float seconds) { return 1.0f - std::exp(-4.6f / (seconds * sample_rate)); };
		ring_fall_step = step(value[RING_DECAY]);
		swoop_keep = std::exp(-1.0f / (0.05f * sample_rate));
		drive_push = 0.2f + 2.8f * value[DRIVE];
		drive_lean = 0.25f * value[DRIVE];
		drive_rest = std::tanh(drive_lean);
		drive_scale = 1.0f / std::tanh(drive_push);
		offset_step = smoothing_for(10.0f, sample_rate);
		lows_step = smoothing_for(250.0f, sample_rate);
		highs_step = smoothing_for(20000.0f * std::pow(0.06f, value[WARMTH]), sample_rate);
		bass_step = smoothing_for(180.0f, sample_rate);
		bass_gain = std::pow(10.0f, value[BASS] * 12.0f / 20.0f) - 1.0f;    // up to 12 dB more
		copy_step = smoothing_for(9000.0f, sample_rate);
		cut_step = step(0.04f);
		gain = value[MASTER_GAIN] <= PARAMS[MASTER_GAIN].min + 0.01f ? 0.0f : std::pow(10.0f, value[MASTER_GAIN] / 20.0f);
		for (int l = 0; l < LAYERS; l++) {
			const int at = l * LAYER_SIZE;
			decay_step[l] = step(value[at + DECAY]);
			release_step[l] = step(value[at + RELEASE]);
			settle_step[l] = step(value[at + SWEEP_DECAY]);
			fall_step[l] = step(value[at + SWEEP_RELEASE]);
		}
	}

	static void set_pitch(Voice &v, int note) {
		v.hz = note_to_hz(note);
		v.octaves_from_c = (note - 60) / 12.0f;
	}

	// Where the latest note is now (it may still be gliding), in octaves from middle C.
	float latest_pitch() const {
		const Voice &v = voices[latest];
		return v.active && v.age == latest_age ? v.octaves_from_c + v.glide : latest_to;
	}

	static void release(Voice &v) {
		for (Layer &layer : v.layer) {
			if (layer.stage != DONE) {
				layer.stage = RELEASING;
				layer.sweep_rising = false;
			}
		}
		v.released = true;
		v.pedalled = false;
	}

	// The voice already on this key, or else the free one that was started longest ago (so the voices take turns and
	// their differences are heard). With none free, a fading voice goes first, then one only the pedal holds, and a
	// key that is still down only when there is nothing else; the oldest of each kind.
	Voice &pick(int id, int part) {
		for (Voice &v : voices) {
			if (v.active && v.id == id && v.part == part) {
				return v;
			}
		}
		Voice *best = &voices[0];
		auto rank = [](const Voice &v) { return !v.active ? 0 : v.released ? 1 : v.pedalled ? 2 : 3; };
		for (Voice &v : voices) {
			if (rank(v) < rank(*best) || (rank(v) == rank(*best) && v.age < best->age)) {
				best = &v;
			}
		}
		return *best;
	}

	// A fixed number from -1 to 1 for one thing about one voice. The same every time, like a part soldered in.
	static float scatter(int voice, int layer, int what) {
		uint32_t x = (voice * 131u + layer * 41u + what + 1u) * 0x9e3779b9u;
		x ^= x >> 16;
		x *= 0x85ebca6bu;
		x ^= x >> 13;
		x *= 0xc2b2ae35u;
		x ^= x >> 16;
		return x / 2147483648.0f - 1.0f;
	}

	// The LFO's shape at a point of its cycle, -1..1.
	float wave(float phase) const {
		switch (static_cast<int>(value[LFO_SHAPE])) {
			case 1: return 1.0f - 2.0f * phase;
			case 2: return 2.0f * phase - 1.0f;
			case 3: return phase < 0.5f ? 1.0f : -1.0f;
			case 4: return hiss;
			default: return std::sin(phase * TURN);
		}
	}

	void advance(float &phase, float hz) const {
		phase += hz / sample_rate;
		phase -= std::floor(phase);
	}

	// A random number from -1 to 1.
	static float random(uint32_t &state) {
		state ^= state << 13;
		state ^= state >> 17;
		state ^= state << 5;
		return state / 2147483648.0f - 1.0f;
	}
	static float random(Voice &v) { return random(v.noise); }

	void render(Voice &v, float (&out)[2]) {
		bool alive = false;
		v.pressure += (std::fmax(v.own_pressure, shared_pressure) - v.pressure) * finger_smoothing;
		v.tuning += (v.tuning_to - v.tuning) * finger_smoothing;
		const float bend = (wheel * value[BEND_RANGE] + v.tuning) / 12.0f;    // octaves
		const float left = std::fmax(0.0f, std::fabs(v.glide) - 1.0f / (std::fmax(value[GLIDE], 1e-5f) * sample_rate));
		v.glide = std::copysign(left, v.glide);
		v.swoop *= swoop_keep;
		const float shift = bend + (value[GLIDE_STEPS] > 0.5f ? std::round(v.glide * 12.0f) / 12.0f : v.glide) + v.swoop;
		// The LFO: the shared one, or this note's own if it has one or pressing speeds it up.
		float swing = lfo;
		if (value[LFO_OWN] > 0.5f || value[PRESS_SPEED] > 0.0f) {
			const float own = value[LFO_OWN] > 0.5f ? v.lfo_rate : 1.0f;
			advance(v.lfo_phase, value[LFO_SPEED] * own * std::exp2(v.pressure * value[PRESS_SPEED]));
			swing = wave(v.lfo_phase);
		}
		const float vibrato = (value[LFO_PITCH] + v.pressure * value[PRESS_VIBRATO]) * v.touch;    // cents
		const float wah = (value[LFO_FILTER] + v.pressure * value[PRESS_WAH]) * v.touch;    // octaves
		const float pitch = v.hz * std::exp2(shift + swing * vibrato / 1200.0f + v.apart);
		const float first = std::exp2(value[OCTAVE_1] + value[FIFTH] * 7.0f / 12.0f);
		const float second = std::exp2(value[OCTAVE_2] + value[DETUNE] / 1200.0f + value[FIFTH_2] * 7.0f / 12.0f);
		// Towards the ends of the keyboard, louder or quieter.
		const float end = std::fmax(-1.0f, std::fmin(v.octaves_from_c / 2.5f, 1.0f));
		const float keys = std::exp2(end < 0.0f ? value[LOW_LOUD] * -end : value[HIGH_LOUD] * end);
		const float level = (1.0f - value[LFO_VOLUME] * (0.5f + 0.5f * swing)) * v.level * keys;
		// Left and right: a slow sweep, for all notes together or each on its own, and the two layers set apart.
		const float sweep = std::fmin(1.0f, value[PAN_SWEEP] + v.pressure * value[PRESS_PAN]);
		if (value[PAN_OWN] > 0.5f) {
			advance(v.pan_phase, value[PAN_SPEED] * v.lfo_rate);
		}
		const float swayed = sweep > 0.0f ? sweep * std::sin((value[PAN_OWN] > 0.5f ? v.pan_phase : pan_phase) * TURN) : 0.0f;
		for (int l = 0; l < LAYERS; l++) {
			if (v.layer[l].stage != DONE) {
				if (tick == 1) {    // slow enough to move only when the knobs do
					wander(v.layer[l]);
				}
				const float drift = value[DRIFT] * v.layer[l].drift;
				const float cents = v.layer[l].off_pitch * value[SPREAD] * 10.0f + v.layer[l].fixed[TUNE] * value[VARY_PITCH] * 25.0f
						+ drift * 6.0f;
				const float off = std::exp2(cents / 1200.0f);
				const float sound = level * render_layer(v, l, pitch * off * (l == 0 ? first : second), v.octaves_from_c + shift, swing * wah + drift * 0.15f);
				const float side = std::fmax(-1.0f, std::fmin(swayed + (l == 0 ? -1.0f : 1.0f) * value[PAN_SPREAD], 1.0f));
				if (side == 0.0f) {
					out[0] += sound;
					out[1] += sound;
				} else {    // the same loudness wherever it is
					out[0] += sound * std::sqrt(1.0f - side);
					out[1] += sound * std::sqrt(1.0f + side);
				}
				alive = alive || v.layer[l].stage != DONE;
			}
		}
		v.active = alive;
	}

	void wander(Layer &layer) const {
		advance(layer.drift_slow, CONTROL_EVERY * 0.11f * (1.0f + 0.5f * layer.fixed[TUNE]));
		advance(layer.drift_fast, CONTROL_EVERY * 0.47f * (1.0f + 0.5f * layer.fixed[WIDTH]));
		layer.drift = 0.7f * std::sin(layer.drift_slow * TURN) + 0.3f * std::sin(layer.drift_fast * TURN);
	}

	float render_layer(Voice &v, int l, float hz, float key_octaves, float wah) {
		Layer &layer = v.layer[l];
		const float *knob = value + l * LAYER_SIZE;    // this layer's controls
		const float *touch = value + HIT_BRIGHT + l * TOUCH_SIZE;    // hit bright, hit loud, press bright, press loud
		// Volume.
		if (layer.stage == ATTACKING) {
			layer.level += layer.pace / (knob[ATTACK] * sample_rate);
			if (layer.level >= 1.0f) {
				layer.level = 1.0f;
				layer.stage = DECAYING;
			}
		} else if (layer.stage == DECAYING) {
			layer.level += (knob[SUSTAIN] - layer.level) * std::fmin(1.0f, decay_step[l] * layer.pace);
		} else {
			layer.level -= layer.level * (v.cut ? cut_step : std::fmin(1.0f, release_step[l] * layer.pace));
			if (layer.level < 0.0005f) {
				layer.stage = DONE;
				return 0.0f;
			}
		}
		// Sweep, in octaves away from the cut-off knobs: start -> peak -> the knobs' own position, and back to start on release.
		if (layer.sweep_rising) {
			layer.sweep += (knob[SWEEP_PEAK] - knob[SWEEP_START] + 0.001f) / (knob[SWEEP_ATTACK] * sample_rate) * layer.pace;
			if (layer.sweep >= knob[SWEEP_PEAK]) {
				layer.sweep = knob[SWEEP_PEAK];
				layer.sweep_rising = false;
			}
		} else if (layer.stage == RELEASING) {
			layer.sweep += (knob[SWEEP_START] - layer.sweep) * std::fmin(1.0f, fall_step[l] * layer.pace);
		} else {
			layer.sweep -= layer.sweep * std::fmin(1.0f, settle_step[l] * layer.pace);
		}
		// Sources.
		const float step = std::fmin(hz / sample_rate, 0.45f);
		layer.phase += step;
		layer.phase -= std::floor(layer.phase);
		float width = knob[PULSE_WIDTH];
		const float depth = value[l == 0 ? PWM_DEPTH : PWM_DEPTH_2];
		if (depth > 0.0f) {
			width += depth * 0.4f * std::sin((pwm_phase[l] + layer.wobble) * TURN);
			width = std::fmax(0.05f, std::fmin(width, 0.95f));
		}
		if (value[VARY_WIDTH] > 0.0f) {
			width = std::fmax(0.05f, std::fmin(width + layer.fixed[WIDTH] * value[VARY_WIDTH] * 0.15f, 0.95f));
		}
		float falling = layer.phase - width;
		falling -= std::floor(falling);
		// The saw falls: a rising one would cancel the lowest tone of the square and the sine.
		float saw = 1.0f - 2.0f * layer.phase;
		float square = layer.phase < width ? 1.0f : -1.0f;
		const float curve = value[WAVE_CURVE];
		if (curve > 0.0f) {    // bent like the charging and discharging of the real circuit
			const float k = 4.0f * curve;
			saw = 1.0f - 2.0f * (1.0f - std::exp(-k * layer.phase)) / (1.0f - std::exp(-k));
			const float along = layer.phase < width ? layer.phase / width : (layer.phase - width) / (1.0f - width);
			square *= 1.0f - 0.5f * curve * along;
		}
		saw += blep(layer.phase, step);
		// The curve makes the square's jumps smaller, so their corners need less smoothing.
		square = square + (1.0f - 0.25f * curve) * (blep(layer.phase, step) - blep(falling, step));
		const float sine = std::sin(layer.phase * TURN);
		const float noise = random(v);
		float source = saw * knob[SAW] + square * knob[SQUARE] + noise * knob[NOISE];    // the sine skips the filters
		const float triangle = value[l == 0 ? TRIANGLE : TRIANGLE_2];
		if (triangle > 0.0f) {
			source += (1.0f - 4.0f * std::fabs(layer.phase - 0.5f)) * triangle;
		}
		// Filters.
		const float hit = touch[HIT_BRIGHT - HIT_BRIGHT] * (v.velocity - 0.75f) * v.touch;    // a medium hit changes nothing
		const float press = touch[PRESS_BRIGHT - HIT_BRIGHT] * v.pressure * v.touch;
		const float end = std::fmax(-1.0f, std::fmin(key_octaves / 2.5f, 1.0f));    // -1: low end, 1: high end
		const float keys = end < 0.0f ? value[LOW_BRIGHT] * -end : value[HIGH_BRIGHT] * end;
		const float common = layer.sweep + wah + value[BRILLIANCE] + key_octaves * value[KEY_FOLLOW] + hit + press
				+ layer.off_cut * value[SPREAD] * 0.3f + keys + (expression - 1.0f) * value[PEDAL_WAH];
		auto g = [&](float cut, int own) {
			const float multiply = std::exp2(common + layer.fixed[own] * value[VARY_CUTOFF]);
			return std::tan(3.14159265f * std::fmax(10.0f, std::fmin(cut * multiply, 0.45f * sample_rate)) / sample_rate);
		};
		float low, high, unused;
		auto damping = [&](float resonance, int own) {
			const float total = resonance + value[RESONANCE] + layer.fixed[own] * value[VARY_RESO] * 0.3f;
			const float sharp = std::fmax(0.0f, std::fmin(total, 1.0f));
			return sharp <= 0.8f ? 2.0f - 1.9f * sharp : 0.48f - 2.3f * (sharp - 0.8f);    // the top of the knob rings hard
		};
		const float g_high = g(knob[HP_CUTOFF], HIGH_CUT), g_low = g(knob[LP_CUTOFF], LOW_CUT);
		const bool steep = value[l == 0 ? SLOPE : SLOPE_2] > 0.5f;
		layer.high.step(source, g_high, damping(knob[HP_RESONANCE], HIGH_RESO), unused, high);
		if (steep) {
			layer.high2.step(high, g_high, 1.414f, unused, high);
		}
		if (value[DRIVE] > 0.0f) {    // each note overloads on its own, so chords stay clean
			high = overdriven(high);
		}
		layer.low.step(high, g_low, damping(knob[LP_RESONANCE], LOW_RESO), low, unused);
		if (steep) {
			layer.low2.step(low, g_low, 1.414f, low, unused);
		}
		const float loud = (1.0f - touch[HIT_LOUD - HIT_BRIGHT] * (1.0f - v.velocity)) * (1.0f + touch[PRESS_LOUD - HIT_BRIGHT] * v.pressure);
		layer.loud += (loud - layer.loud) * (layer.loud < 0.0f ? 1.0f : finger_smoothing);
		return (low + sine * knob[SINE]) * layer.level * layer.loud * knob[VOLUME];
	}

	// An overloaded transistor stage: loud parts are rounded off, one side a little more than the other.
	float overdriven(float x) const {
		const float in = std::fmax(-3.0f, std::fmin(drive_push * x + drive_lean, 3.0f));
		const float rounded = in * (27.0f + in * in) / (27.0f + 9.0f * in * in);    // close to tanh, far cheaper
		return (rounded - drive_rest) * drive_scale;
	}

	// The whole mix before the effects: no standing offset, more bass, fuller lows and softer highs, and a limiter that
	// turns loud chords down instead of bending their shape, which would add sour tones between the notes.
	void shape(float (&both)[2]) {
		for (int side = 0; side < 2; side++) {
			Tone &t = tone[side];
			float x = both[side];
			const bool silent = x == 0.0f;
			t.offset += (x - t.offset) * offset_step;
			x -= t.offset;
			if (value[BASS] > 0.0f) {
				t.bass += (x - t.bass) * bass_step;
				x += t.bass * bass_gain;
			}
			if (value[WARMTH] > 0.0f) {
				t.lows += (x - t.lows) * lows_step;
				x += t.lows * value[WARMTH];
				t.highs += (x - t.highs) * highs_step;
				x = t.highs;
			}
			if (silent) {    // the tails of these filters would never quite end
				for (float *tail : { &t.offset, &t.bass, &t.lows, &t.highs }) {
					*tail = std::fabs(*tail) < 1e-5f ? 0.0f : *tail;
				}
			}
			both[side] = x;
		}
		mix_limiter.next(both[0], both[1], 0.9f, sample_rate);
	}

	// A copy of the sound, a few milliseconds late, with the delay swaying differently left and right.
	void chorus(const float (&dry)[2], float &left, float &right) {
		delay[0][delay_at] = dry[0];
		delay[1][delay_at] = dry[1];
		advance(chorus_phase, value[CHORUS_SPEED]);
		const float mix = value[CHORUS] * 0.5f;
		auto late = [&](int side, float offset) {
			// A triangle, not a sine: the copy stays a fixed amount sharp, then as much flat, which sounds wider.
			const float turn = chorus_phase + offset - std::floor(chorus_phase + offset);
			const float sway = 0.005f * value[CHORUS_DEPTH] * (1.0f - 4.0f * std::fabs(turn - 0.5f));
			const float samples = (0.0055f + sway) * sample_rate;
			float at = delay_at - std::fmin(samples, DELAY - 2.0f);
			at += at < 0 ? DELAY : 0;
			const int before = static_cast<int>(at);
			const float part = at - before;
			return delay[side][before % DELAY] * (1.0f - part) + delay[side][(before + 1) % DELAY] * part;
		};
		copy[0] += (late(0, 0.0f) - copy[0]) * copy_step;
		copy[1] += (late(1, 0.5f) - copy[1]) * copy_step;
		for (float &tail : copy) {
			tail = std::fabs(tail) < 1e-7f ? 0.0f : tail;
		}
		// The bass stays in the middle: only what lies above it is spread to the sides.
		const float middle = 0.5f * (copy[0] + copy[1]), bass_step = smoothing_for(110.0f, sample_rate);
		float side = 0.5f * (copy[0] - copy[1]);
		for (float &low : side_low) {
			low += (side - low) * bass_step;
			low = std::fabs(low) < 1e-7f ? 0.0f : low;
			side -= low;
		}
		left = dry[0] * (1.0f - mix) + (middle + side) * mix;
		right = dry[1] * (1.0f - mix) + (middle - side) * mix;
		delay_at = (delay_at + 1) % DELAY;
	}
};

}
