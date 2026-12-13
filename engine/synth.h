#pragma once
#include <array>
#include <cmath>
#include <cstdint>

#include "params.h"

// A two-layer synth in the spirit of the big 70s polysynths. Each note has two layers, each with:
// saw + square + noise -> high-pass -> low-pass (both resonant), then the sine joins, then volume. A sweep moves both
// filters, they follow the keyboard, and how hard a key is hit and pressed changes brightness and loudness.
// Slow oscillators (LFOs) keep the sound moving. A ring modulator and a stereo chorus work on the whole thing, and a
// new note can glide in from the one before.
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
		bool sounding = false, holding = false;
		for (const Voice &v : voices) {
			sounding = sounding || v.active;
			holding = holding || (v.active && !v.released && !v.pedalled);
		}
		if (!sounding) {    // from silence, settings apply at once instead of gliding there
			update(1.0f);
		}
		ring_rising = ring_rising || !holding;    // the ring sweep starts again only after all keys were up
		// Notes struck together count as one chord: each glides from whatever was played before the chord.
		const float to = (note - 60) / 12.0f;
		if (!played || clock - chord_at > static_cast<uint64_t>(0.03f * sample_rate)) {
			chord_glides = played;
			chord_from = latest_pitch();
			chord_at = clock;
		}
		Voice &v = pick(id);
		if (!v.active) {
			v = Voice();
			v.noise = 0x9e3779b9u * (counter + 1);
			for (int l = 0; l < LAYERS; l++) {
				v.layer[l].sweep = value[l * LAYER_SIZE + SWEEP_START];
				v.layer[l].phase = random(v) * 0.5f + 0.5f;    // the two layers never start in step
				v.layer[l].wobble = random(v) * 0.5f + 0.5f;
				v.layer[l].off_pitch = random(v);    // no two notes are built quite alike
				v.layer[l].off_cut = random(v);
			}
		}
		v.active = true;
		v.released = false;
		v.pedalled = false;
		v.id = id;
		v.age = ++counter;
		v.velocity = clamp01(velocity);
		v.own_pressure = 0.0f;
		v.tuning_to = v.tuning = 0.0f;
		set_pitch(v, note);
		v.glide = chord_glides ? chord_from - to : 0.0f;
		played = true;
		latest = static_cast<int>(&v - voices.data());
		latest_age = v.age;
		latest_to = to;
		for (Layer &layer : v.layer) {
			layer.stage = ATTACKING;
			layer.sweep_rising = true;
		}
	}

	// An id below 0 lets everything go. With the pedal down a note keeps sounding, unless `at_once` says otherwise.
	void note_off(int id, bool at_once = false) {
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

	// A held key changes pitch (octave or mode switched) without starting over.
	void move_note(int id, int note) {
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
		for (Voice &v : voices) {
			if (v.active && v.id == id) {
				v.own_pressure = clamp01(to);
			}
		}
	}

	// Bends one note (an id below 0: every sounding note) by this many semitones.
	void set_tuning(int id, float semitones) {
		for (Voice &v : voices) {
			if (v.active && (id < 0 || v.id == id)) {
				v.tuning_to = semitones;
			}
		}
	}

	// The pitch wheel, -1..1. The "Bend range" control says how far that is.
	void set_wheel(float to) { wheel_to = std::fmax(-1.0f, std::fmin(to, 1.0f)); }

	// The sustain pedal.
	void set_sustain(bool down) {
		sustain = down;
		if (down) {
			return;
		}
		for (Voice &v : voices) {
			if (v.active && v.pedalled) {
				release(v);
			}
		}
	}

	void reset() {
		voices = {};
		delay = {};
		sustain = false;
		shared_pressure = wheel = wheel_to = 0.0f;
		played = ring_rising = false;
		ring_level = ring_phase = 0.0f;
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
		wheel += (wheel_to - wheel) * finger_smoothing;
		float sum = 0.0f;
		for (Voice &v : voices) {
			if (v.active) {
				sum += render(v);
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
			sum *= 1.0f - value[RING_MIX] + value[RING_MIX] * std::sin(ring_phase * TURN);
		}
		const float dry = std::tanh(sum * 0.4f);    // many loud notes round off softly instead of clipping
		chorus(dry, left, right);
		left *= gain;
		right *= gain;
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
		float off_pitch = 0.0f, off_cut = 0.0f;    // -1..1: how this note differs from the others
		Stage stage = ATTACKING;
		Filter high, low;
	};

	struct Voice {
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
	bool ring_rising = false;
	float ring_level = 0.0f, ring_phase = 0.0f, ring_fall_step = 0.0f;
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
		finger_smoothing = 1.0f - std::exp(-1.0f / (0.008f * sample_rate));
		auto step = [&](float seconds) { return 1.0f - std::exp(-4.6f / (seconds * sample_rate)); };
		ring_fall_step = step(value[RING_DECAY]);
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
		v.pressure += (std::fmax(v.own_pressure, shared_pressure) - v.pressure) * finger_smoothing;
		v.tuning += (v.tuning_to - v.tuning) * finger_smoothing;
		const float bend = (wheel * value[BEND_RANGE] + v.tuning) / 12.0f;    // octaves
		const float left = std::fmax(0.0f, std::fabs(v.glide) - 1.0f / (std::fmax(value[GLIDE], 1e-5f) * sample_rate));
		v.glide = std::copysign(left, v.glide);
		const float shift = bend + (value[GLIDE_STEPS] > 0.5f ? std::round(v.glide * 12.0f) / 12.0f : v.glide);
		const float pitch = v.hz * std::exp2(shift + lfo * value[LFO_PITCH] / 1200.0f);
		const float second = std::exp2(value[OCTAVE_2] + value[DETUNE] / 1200.0f);
		for (int l = 0; l < LAYERS; l++) {
			if (v.layer[l].stage != DONE) {
				const float off = std::exp2(v.layer[l].off_pitch * value[SPREAD] * 10.0f / 1200.0f);    // up to 10 cents
				sum += render_layer(v, l, pitch * off * (l == 0 ? 1.0f : second), v.octaves_from_c + shift);
				alive = alive || v.layer[l].stage != DONE;
			}
		}
		v.active = alive;
		return sum * (1.0f - value[LFO_VOLUME] * (0.5f + 0.5f * lfo));
	}

	float render_layer(Voice &v, int l, float hz, float key_octaves) {
		Layer &layer = v.layer[l];
		const float *knob = value + l * LAYER_SIZE;    // this layer's controls
		const float *touch = value + HIT_BRIGHT + l * TOUCH_SIZE;    // hit bright, hit loud, press bright, press loud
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
		const float source = saw * knob[SAW] + square * knob[SQUARE] + noise * knob[NOISE];    // the sine skips the filters
		// Filters.
		const float hit = touch[HIT_BRIGHT - HIT_BRIGHT] * (v.velocity - 0.75f);    // a medium hit changes nothing
		const float press = touch[PRESS_BRIGHT - HIT_BRIGHT] * v.pressure;
		const float multiply = std::exp2(layer.sweep + lfo * value[LFO_FILTER] + value[BRILLIANCE] + key_octaves * value[KEY_FOLLOW] + hit + press
				+ layer.off_cut * value[SPREAD] * 0.3f);
		auto g = [&](float cut) { return std::tan(3.14159265f * std::fmax(10.0f, std::fmin(cut * multiply, 0.45f * sample_rate)) / sample_rate); };
		float low, high, unused;
		auto damping = [&](float resonance) { return 2.0f - 1.9f * std::fmin(resonance + value[RESONANCE], 1.0f); };
		layer.high.step(source, g(knob[HP_CUTOFF]), damping(knob[HP_RESONANCE]), unused, high);
		layer.low.step(high, g(knob[LP_CUTOFF]), damping(knob[LP_RESONANCE]), low, unused);
		const float loud = (1.0f - touch[HIT_LOUD - HIT_BRIGHT] * (1.0f - v.velocity)) * (1.0f + touch[PRESS_LOUD - HIT_BRIGHT] * v.pressure);
		return (low + sine * knob[SINE]) * layer.level * loud * knob[VOLUME];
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
