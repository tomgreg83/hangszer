#pragma once
#include <array>
#include <cmath>
#include <cstdint>

#include "params.h"

// One synth layer in the spirit of the big 70s polysynths:
// saw + square + sine + noise -> high-pass -> low-pass (both resonant) -> volume, with a sweep that moves both filters.
namespace synth {

// MIDI note 69 = A4 = 440 Hz. An octave (12 notes) doubles it.
inline float note_to_hz(int note) { return 440.0f * std::pow(2.0f, (note - 69) / 12.0f); }

// Smooths the sharp corners of saw and square waves, which would otherwise whistle on high notes ("polyBLEP").
inline float blep(float t, float step) {
	if (t < step) {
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

class Synth {
public:
	static constexpr int VOICES = 16;

	Synth() {
		for (int i = 0; i < PARAM_COUNT; i++) {
			target[i] = position[i] = default_position(i);
		}
		update(1.0f);
	}

	void set_sample_rate(float rate) {
		sample_rate = rate;
		update(1.0f);
	}

	void set_param(int id, float to) {
		if (id >= 0 && id < PARAM_COUNT) {
			target[id] = clamp01(to);
		}
	}

	// `id` names the key being held, so the same key can be let go later even if its pitch has changed since.
	void note_on(int id, int note, float velocity) {
		bool sounding = false;
		for (const Voice &v : voices) {
			sounding = sounding || v.active;
		}
		if (!sounding) {    // from silence, settings apply at once instead of gliding there
			update(1.0f);
		}
		Voice &v = pick(id);
		if (!v.active) {
			v = Voice();
			v.noise = 0x9e3779b9u * (counter + 1);
			v.sweep = value[SWEEP_START];
		}
		v.active = true;
		v.id = id;
		v.age = ++counter;
		v.hz = note_to_hz(note);
		v.gain = 0.3f + 0.7f * clamp01(velocity);
		v.stage = ATTACKING;
		v.sweep_rising = true;
	}

	// An id below 0 lets everything go.
	void note_off(int id) {
		for (Voice &v : voices) {
			if (v.active && (id < 0 || v.id == id)) {
				v.stage = RELEASING;
				v.sweep_rising = false;
			}
		}
	}

	// A held key changes pitch (octave or mode switched) without starting over.
	void move_note(int id, int note) {
		for (Voice &v : voices) {
			if (v.active && v.id == id && v.stage != RELEASING) {
				v.hz = note_to_hz(note);
			}
		}
	}

	void reset() { voices = {}; }

	float next() {
		if (tick == 0) {
			update(smoothing);
		}
		tick = (tick + 1) % CONTROL_EVERY;
		float sum = 0.0f;
		for (Voice &v : voices) {
			if (v.active) {
				sum += render(v);
			}
		}
		return std::tanh(sum * 0.4f * value[VOLUME]);    // many loud notes round off softly instead of clipping
	}

private:
	static constexpr int CONTROL_EVERY = 16;
	enum Stage { ATTACKING, DECAYING, RELEASING };

	struct Voice {
		bool active = false;
		bool sweep_rising = false;
		int id = 0;
		uint32_t age = 0;
		uint32_t noise = 1;
		float hz = 440.0f, gain = 1.0f, phase = 0.0f, level = 0.0f, sweep = 0.0f;
		Stage stage = ATTACKING;
		Filter high, low;
	};

	std::array<Voice, VOICES> voices{};
	float target[PARAM_COUNT], position[PARAM_COUNT], value[PARAM_COUNT];
	float sample_rate = 44100.0f, smoothing = 0.1f;
	float decay_step = 0, release_step = 0, settle_step = 0, fall_step = 0;
	uint32_t counter = 0;
	int tick = 0;

	// Knob moves glide over a few milliseconds, so they do not crackle.
	void update(float amount) {
		for (int i = 0; i < PARAM_COUNT; i++) {
			position[i] += (target[i] - position[i]) * amount;
			value[i] = to_value(i, position[i]);
		}
		smoothing = 1.0f - std::exp(-CONTROL_EVERY / (0.008f * sample_rate));
		auto step = [&](float seconds) { return 1.0f - std::exp(-4.6f / (seconds * sample_rate)); };
		decay_step = step(value[DECAY]);
		release_step = step(value[RELEASE]);
		settle_step = step(value[SWEEP_DECAY]);
		fall_step = step(value[SWEEP_RELEASE]);
	}

	Voice &pick(int id) {
		for (Voice &v : voices) {
			if (v.active && v.id == id) {
				return v;
			}
		}
		Voice *oldest = &voices[0];
		for (Voice &v : voices) {
			if (!v.active) {
				return v;
			}
			if (v.age < oldest->age) {
				oldest = &v;
			}
		}
		return *oldest;
	}

	float render(Voice &v) {
		// Volume.
		if (v.stage == ATTACKING) {
			v.level += 1.0f / (value[ATTACK] * sample_rate);
			if (v.level >= 1.0f) {
				v.level = 1.0f;
				v.stage = DECAYING;
			}
		} else if (v.stage == DECAYING) {
			v.level += (value[SUSTAIN] - v.level) * decay_step;
		} else {
			v.level -= v.level * release_step;
			if (v.level < 0.0005f) {
				v.active = false;
				return 0.0f;
			}
		}
		// Sweep, in octaves away from the cut-off knobs: start -> peak -> the knobs' own position, and back to start on release.
		if (v.sweep_rising) {
			v.sweep += (value[SWEEP_PEAK] - value[SWEEP_START] + 0.001f) / (value[SWEEP_ATTACK] * sample_rate);
			if (v.sweep >= value[SWEEP_PEAK]) {
				v.sweep = value[SWEEP_PEAK];
				v.sweep_rising = false;
			}
		} else if (v.stage == RELEASING) {
			v.sweep += (value[SWEEP_START] - v.sweep) * fall_step;
		} else {
			v.sweep -= v.sweep * settle_step;
		}
		// Sources.
		const float step = std::fmin(v.hz / sample_rate, 0.45f);
		v.phase += step;
		v.phase -= std::floor(v.phase);
		const float width = value[PULSE_WIDTH];
		float falling = v.phase - width;
		falling -= std::floor(falling);
		const float saw = 2.0f * v.phase - 1.0f - blep(v.phase, step);
		const float square = (v.phase < width ? 1.0f : -1.0f) + blep(v.phase, step) - blep(falling, step);
		const float sine = std::sin(v.phase * 6.2831853f);
		v.noise ^= v.noise << 13;
		v.noise ^= v.noise >> 17;
		v.noise ^= v.noise << 5;
		const float noise = v.noise / 2147483648.0f - 1.0f;
		const float source = saw * value[SAW] + square * value[SQUARE] + sine * value[SINE] + noise * value[NOISE];
		// Filters.
		const float multiply = std::exp2(v.sweep);
		auto g = [&](float hz) { return std::tan(3.14159265f * std::fmax(10.0f, std::fmin(hz * multiply, 0.45f * sample_rate)) / sample_rate); };
		float low, high, unused;
		v.high.step(source, g(value[HP_CUTOFF]), 2.0f - 1.9f * value[HP_RESONANCE], unused, high);
		v.low.step(high, g(value[LP_CUTOFF]), 2.0f - 1.9f * value[LP_RESONANCE], low, unused);
		return low * v.level * v.gain;
	}
};

}
