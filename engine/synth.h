#pragma once
#include <array>
#include <cmath>
#include <cstdint>

#include "params.h"

// A two-layer synth in the spirit of the big 70s polysynths. Each note has two layers, each with:
// saw + square + sine + noise -> high-pass -> low-pass (both resonant) -> volume, with a sweep that moves both filters.
// Slow oscillators (LFOs) keep the sound moving, and a stereo chorus widens the whole thing.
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
			for (int l = 0; l < LAYERS; l++) {
				v.layer[l].sweep = value[l * LAYER_SIZE + SWEEP_START];
				v.layer[l].phase = random(v) * 0.5f + 0.5f;    // the two layers never start in step
				v.layer[l].wobble = random(v) * 0.5f + 0.5f;
			}
		}
		v.active = true;
		v.released = false;
		v.id = id;
		v.age = ++counter;
		v.hz = note_to_hz(note);
		v.gain = 0.3f + 0.7f * clamp01(velocity);
		for (Layer &layer : v.layer) {
			layer.stage = ATTACKING;
			layer.sweep_rising = true;
		}
	}

	// An id below 0 lets everything go.
	void note_off(int id) {
		for (Voice &v : voices) {
			if (v.active && (id < 0 || v.id == id)) {
				for (Layer &layer : v.layer) {
					if (layer.stage != DONE) {
						layer.stage = RELEASING;
						layer.sweep_rising = false;
					}
				}
				v.released = true;
			}
		}
	}

	// A held key changes pitch (octave or mode switched) without starting over.
	void move_note(int id, int note) {
		for (Voice &v : voices) {
			if (v.active && v.id == id && !v.released) {
				v.hz = note_to_hz(note);
			}
		}
	}

	void reset() {
		voices = {};
		delay = {};
	}

	// One moment of sound, left and right.
	void next(float &left, float &right) {
		if (tick == 0) {
			update(smoothing);
		}
		tick = (tick + 1) % CONTROL_EVERY;
		advance(lfo_phase, value[LFO_SPEED]);
		advance(pwm_phase[0], value[PWM_SPEED]);
		advance(pwm_phase[1], value[PWM_SPEED_2]);
		lfo = std::sin(lfo_phase * TURN);
		float sum = 0.0f;
		for (Voice &v : voices) {
			if (v.active) {
				sum += render(v);
			}
		}
		const float dry = std::tanh(sum * 0.4f);    // many loud notes round off softly instead of clipping
		chorus(dry, left, right);
	}

private:
	static constexpr int CONTROL_EVERY = 16;
	static constexpr int LAYERS = 2;
	static constexpr int DELAY = 8192;    // long enough for the chorus up to 192 kHz
	static constexpr float TURN = 6.2831853f;
	enum Stage { ATTACKING, DECAYING, RELEASING, DONE };

	struct Layer {
		bool sweep_rising = false;
		float phase = 0.0f, wobble = 0.0f, level = 0.0f, sweep = 0.0f;
		Stage stage = ATTACKING;
		Filter high, low;
	};

	struct Voice {
		bool active = false;
		bool released = false;
		int id = 0;
		uint32_t age = 0;
		uint32_t noise = 1;
		float hz = 440.0f, gain = 1.0f;
		Layer layer[LAYERS];
	};

	std::array<Voice, VOICES> voices{};
	float target[PARAM_COUNT], position[PARAM_COUNT], value[PARAM_COUNT];
	float sample_rate = 44100.0f, smoothing = 0.1f;
	float decay_step[LAYERS] = {}, release_step[LAYERS] = {}, settle_step[LAYERS] = {}, fall_step[LAYERS] = {};
	float lfo_phase = 0, lfo = 0, chorus_phase = 0;
	float pwm_phase[LAYERS] = {};
	std::array<float, DELAY> delay{};
	int delay_at = 0;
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
		for (int l = 0; l < LAYERS; l++) {
			const int at = l * LAYER_SIZE;
			decay_step[l] = step(value[at + DECAY]);
			release_step[l] = step(value[at + RELEASE]);
			settle_step[l] = step(value[at + SWEEP_DECAY]);
			fall_step[l] = step(value[at + SWEEP_RELEASE]);
		}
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

	void advance(float &phase, float hz) const {
		phase += hz / sample_rate;
		phase -= std::floor(phase);
	}

	// A random number from -1 to 1.
	static float random(Voice &v) {
		v.noise ^= v.noise << 13;
		v.noise ^= v.noise >> 17;
		v.noise ^= v.noise << 5;
		return v.noise / 2147483648.0f - 1.0f;
	}

	float render(Voice &v) {
		float sum = 0.0f;
		bool alive = false;
		const float vibrato = std::exp2(lfo * value[LFO_PITCH] / 1200.0f);
		const float second = std::exp2(value[OCTAVE_2] + value[DETUNE] / 1200.0f);
		for (int l = 0; l < LAYERS; l++) {
			if (v.layer[l].stage != DONE) {
				sum += render_layer(v, l, v.hz * vibrato * (l == 0 ? 1.0f : second));
				alive = alive || v.layer[l].stage != DONE;
			}
		}
		v.active = alive;
		return sum * v.gain * (1.0f - value[LFO_VOLUME] * (0.5f + 0.5f * lfo));
	}

	float render_layer(Voice &v, int l, float hz) {
		Layer &layer = v.layer[l];
		const float *knob = value + l * LAYER_SIZE;    // this layer's controls
		// Volume.
		if (layer.stage == ATTACKING) {
			layer.level += 1.0f / (knob[ATTACK] * sample_rate);
			if (layer.level >= 1.0f) {
				layer.level = 1.0f;
				layer.stage = DECAYING;
			}
		} else if (layer.stage == DECAYING) {
			layer.level += (knob[SUSTAIN] - layer.level) * decay_step[l];
		} else {
			layer.level -= layer.level * release_step[l];
			if (layer.level < 0.0005f) {
				layer.stage = DONE;
				return 0.0f;
			}
		}
		// Sweep, in octaves away from the cut-off knobs: start -> peak -> the knobs' own position, and back to start on release.
		if (layer.sweep_rising) {
			layer.sweep += (knob[SWEEP_PEAK] - knob[SWEEP_START] + 0.001f) / (knob[SWEEP_ATTACK] * sample_rate);
			if (layer.sweep >= knob[SWEEP_PEAK]) {
				layer.sweep = knob[SWEEP_PEAK];
				layer.sweep_rising = false;
			}
		} else if (layer.stage == RELEASING) {
			layer.sweep += (knob[SWEEP_START] - layer.sweep) * fall_step[l];
		} else {
			layer.sweep -= layer.sweep * settle_step[l];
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
		float falling = layer.phase - width;
		falling -= std::floor(falling);
		const float saw = 2.0f * layer.phase - 1.0f - blep(layer.phase, step);
		const float square = (layer.phase < width ? 1.0f : -1.0f) + blep(layer.phase, step) - blep(falling, step);
		const float sine = std::sin(layer.phase * TURN);
		const float noise = random(v);
		const float source = saw * knob[SAW] + square * knob[SQUARE] + sine * knob[SINE] + noise * knob[NOISE];
		// Filters.
		const float multiply = std::exp2(layer.sweep + lfo * value[LFO_FILTER]);
		auto g = [&](float cut) { return std::tan(3.14159265f * std::fmax(10.0f, std::fmin(cut * multiply, 0.45f * sample_rate)) / sample_rate); };
		float low, high, unused;
		layer.high.step(source, g(knob[HP_CUTOFF]), 2.0f - 1.9f * knob[HP_RESONANCE], unused, high);
		layer.low.step(high, g(knob[LP_CUTOFF]), 2.0f - 1.9f * knob[LP_RESONANCE], low, unused);
		return low * layer.level * knob[VOLUME];
	}

	// A copy of the sound, a few milliseconds late, with the delay swaying differently left and right.
	void chorus(float dry, float &left, float &right) {
		delay[delay_at] = dry;
		advance(chorus_phase, value[CHORUS_SPEED]);
		const float mix = value[CHORUS] * 0.5f;
		auto late = [&](float offset) {
			const float samples = (0.012f + 0.005f * std::sin((chorus_phase + offset) * TURN)) * sample_rate;
			float at = delay_at - std::fmin(samples, DELAY - 2.0f);
			at += at < 0 ? DELAY : 0;
			const int before = static_cast<int>(at);
			const float part = at - before;
			return delay[before % DELAY] * (1.0f - part) + delay[(before + 1) % DELAY] * part;
		};
		left = dry * (1.0f - mix) + late(0.0f) * mix;
		right = dry * (1.0f - mix) + late(0.5f) * mix;
		delay_at = (delay_at + 1) % DELAY;
	}
};

}
