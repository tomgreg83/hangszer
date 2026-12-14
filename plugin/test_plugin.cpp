// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
// GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
// Headless check of the plug-in: loads it the way a DAW does, sends notes and knob moves, and measures the sound.
#include <clap/clap.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#undef near
#undef far
#undef small
// The calls this test needs, under the names the other systems use.
static void *dlopen(const char *path, int) { return LoadLibraryA(path); }
static void *dlsym(void *library, const char *name) { return reinterpret_cast<void *>(GetProcAddress(static_cast<HMODULE>(library), name)); }
static const char *dlerror() { return "the library could not be loaded"; }
static int dlclose(void *library) { return FreeLibrary(static_cast<HMODULE>(library)) ? 0 : 1; }
static const int RTLD_NOW = 0;
#else
#include <dlfcn.h>
#endif

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "../engine/synth.h"    // for what only an app can ask of the engine
#include "../engine/presets.h"

static int failed = 0;
static void expect(const char *name, bool ok, double value = 0) {
	std::printf("%s  %s   %.3f\n", ok ? "PASS" : "FAIL", name, value);
	failed += ok ? 0 : 1;
}

union Event {
	clap_event_header_t header;
	clap_event_note_t note;
	clap_event_param_value_t param;
	clap_event_note_expression_t expression;
	clap_event_midi_t midi;
};
static std::vector<Event> events;
static uint32_t event_count(const clap_input_events_t *) { return events.size(); }
static const clap_event_header_t *event_get(const clap_input_events_t *, uint32_t i) { return &events[i].header; }
static const clap_input_events_t INCOMING = { nullptr, event_count, event_get };    // not "IN": Windows takes that word

static void note(uint16_t type, int key, uint32_t time = 0, double velocity = 1.0) {
	Event e = {};
	e.note.header = { sizeof(e.note), time, CLAP_CORE_EVENT_SPACE_ID, type, 0 };
	e.note.note_id = -1;
	e.note.key = static_cast<int16_t>(key);
	e.note.velocity = velocity;
	events.push_back(e);
}

static void expression(int id, int key, double value) {
	Event e = {};
	e.expression.header = { sizeof(e.expression), 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_EXPRESSION, 0 };
	e.expression.expression_id = id;
	e.expression.note_id = -1;
	e.expression.port_index = 0;
	e.expression.channel = 0;
	e.expression.key = static_cast<int16_t>(key);
	e.expression.value = value;
	events.push_back(e);
}

static void midi(uint8_t status, uint8_t first, uint8_t second) {
	Event e = {};
	e.midi.header = { sizeof(e.midi), 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_MIDI, 0 };
	e.midi.data[0] = status;
	e.midi.data[1] = first;
	e.midi.data[2] = second;
	events.push_back(e);
}

static void knob(int id, double position) {
	Event e = {};
	e.param.header = { sizeof(e.param), 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0 };
	e.param.param_id = id;
	e.param.value = position;
	events.push_back(e);
}

static void preset(const char *name) {
	for (int p = 0; p < synth::PRESET_COUNT; p++) {
		if (!std::strcmp(synth::PRESETS[p].name, name)) {
			for (int i = 0; i < synth::PARAM_COUNT; i++) {
				knob(i, synth::to_position(i, synth::PRESETS[p].values[i]));
			}
		}
	}
}

static const int RATE = 48000;
static std::vector<float> last_right;    // the right channel of the latest run
static const clap_event_transport_t *song = nullptr;    // the DAW's tempo and place, when a test plays one

static std::vector<float> run(const clap_plugin_t *plugin, double seconds) {
	const int frames = static_cast<int>(seconds * RATE);
	std::vector<float> left(frames), right(frames);
	float *channels[2] = { left.data(), right.data() };
	clap_audio_buffer_t out = {};
	out.data32 = channels;
	out.channel_count = 2;
	clap_output_events_t none = { nullptr, [](const clap_output_events_t *, const clap_event_header_t *) { return true; } };
	clap_process_t block = {};
	block.out_events = &none;
	block.frames_count = frames;
	block.audio_outputs = &out;
	block.audio_outputs_count = 1;
	block.in_events = &INCOMING;
	block.transport = song;
	plugin->process(plugin, &block);
	events.clear();
	last_right = right;
	return left;
}

static float peak(const std::vector<float> &s, double from = 0, double to = -1) {
	float p = 0;
	const size_t end = to < 0 ? s.size() : static_cast<size_t>(to * RATE);
	for (size_t i = static_cast<size_t>(from * RATE); i < end; i++) {
		p = std::fmax(p, std::fabs(s[i]));
	}
	return p;
}

static double loudness(const std::vector<float> &s, double from, double to) {
	double sum = 0;
	const size_t a = static_cast<size_t>(from * RATE), b = static_cast<size_t>(to * RATE);
	for (size_t i = a; i < b; i++) {
		sum += s[i] * s[i];
	}
	return std::sqrt(sum / (b - a));
}

// How strong one frequency is in a stretch of sound.
static double tone(const std::vector<float> &s, double hz, double from, double to) {
	double re = 0, im = 0;
	const size_t a = static_cast<size_t>(from * RATE), b = static_cast<size_t>(to * RATE);
	for (size_t i = a; i < b; i++) {
		const double fade = 0.5 - 0.5 * std::cos(6.283185307 * (i - a) / (b - a));
		re += s[i] * fade * std::cos(6.283185307 * hz * i / RATE);
		im += s[i] * fade * std::sin(6.283185307 * hz * i / RATE);
	}
	return 4 * std::sqrt(re * re + im * im) / (b - a);
}

static double pitch_between(const std::vector<float> &s, double from, double to);

// Measures something in every 50 ms slice and returns how much it varies: highest / lowest.
template <typename F>
static double movement(const std::vector<float> &s, F measure) {
	double low = 1e9, high = 0;
	for (double t = 0.2; t + 0.05 <= double(s.size()) / RATE; t += 0.05) {
		const double m = measure(s, t, t + 0.05);
		low = std::fmin(low, m);
		high = std::fmax(high, m);
	}
	return high / std::fmax(low, 1e-9);
}

// Starts from the plain sine, changes some knobs (in real values), holds one note and returns the sound.
static std::vector<float> hold(const clap_plugin_t *plugin, std::vector<std::pair<int, float>> changes, int key = 48, double seconds = 3) {
	plugin->reset(plugin);
	preset("Pure sine");
	for (auto &change : changes) {
		knob(change.first, synth::to_position(change.first, change.second));
	}
	note(CLAP_EVENT_NOTE_ON, key);
	const std::vector<float> s = run(plugin, seconds);
	const std::vector<float> right = last_right;
	note(CLAP_EVENT_NOTE_OFF, -1);
	run(plugin, 0.5);
	last_right = right;
	return s;
}

// How bright a stretch of sound is: how much it changes from sample to sample, compared to how loud it is.
static double brightness(const std::vector<float> &s, double from, double to) {
	double change = 0, size = 1e-12;
	for (size_t i = static_cast<size_t>(from * RATE) + 1; i < static_cast<size_t>(to * RATE); i++) {
		change += (s[i] - s[i - 1]) * (s[i] - s[i - 1]);
		size += s[i] * s[i];
	}
	return std::sqrt(change / size);
}

static double pitch(const std::vector<float> &s, double from = 0.1) {
	int first = -1, last = -1, cycles = -1;
	for (size_t i = static_cast<size_t>(from * RATE); i < s.size(); i++) {
		if (s[i - 1] <= 0 && s[i] > 0) {
			if (first < 0) {
				first = i;
			}
			last = i;
			cycles++;
		}
	}
	return cycles > 0 ? cycles * double(RATE) / (last - first) : 0;
}

static double pitch_between(const std::vector<float> &s, double from, double to) {
	return pitch(std::vector<float>(s.begin() + static_cast<size_t>(from * RATE), s.begin() + static_cast<size_t>(to * RATE)), 0.001);
}

static std::string saved;
static size_t read_at = 0;
static int64_t write_some(const clap_ostream_t *, const void *data, uint64_t size) {
	const uint64_t n = size < 7 ? size : 7;    // hosts may take only part at a time
	saved.append(static_cast<const char *>(data), n);
	return n;
}
static int64_t read_some(const clap_istream_t *, void *data, uint64_t size) {
	uint64_t n = size < 5 ? size : 5;
	n = read_at + n > saved.size() ? saved.size() - read_at : n;
	std::memcpy(data, saved.data() + read_at, n);
	read_at += n;
	return n;
}

int main(int argc, char **argv) {
	std::setvbuf(stdout, nullptr, _IONBF, 0);    // a crash must not swallow the lines before it
	void *library = dlopen(argc > 1 ? argv[1] : "", RTLD_NOW);
	if (!library) {
		std::printf("FAIL  could not load: %s\n", dlerror());
		return 1;
	}
	const auto *entry = static_cast<const clap_plugin_entry_t *>(dlsym(library, "clap_entry"));
	entry->init(argv[1]);
	const auto *factory = static_cast<const clap_plugin_factory_t *>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
	clap_host_t host = {};
	host.clap_version = CLAP_VERSION_INIT;
	const clap_plugin_t *plugin = factory->create_plugin(factory, &host, factory->get_plugin_descriptor(factory, 0)->id);
	expect("the plug-in can be created", plugin && plugin->init(plugin) && plugin->activate(plugin, RATE, 1, RATE) && plugin->start_processing(plugin));

	const auto *params = static_cast<const clap_plugin_params_t *>(plugin->get_extension(plugin, CLAP_EXT_PARAMS));
	const auto *state = static_cast<const clap_plugin_state_t *>(plugin->get_extension(plugin, CLAP_EXT_STATE));
	const auto *pages = static_cast<const clap_plugin_remote_controls_t *>(plugin->get_extension(plugin, CLAP_EXT_REMOTE_CONTROLS));
	expect("it offers knobs, saving and knob pages", params && state && pages && pages->count(plugin) == 19);
	expect("it has every knob", params->count(plugin) == synth::PARAM_COUNT, params->count(plugin));
	char text[64];
	params->value_to_text(plugin, synth::LP_CUTOFF, synth::default_position(synth::LP_CUTOFF), text, sizeof(text));
	expect("knobs read in real units (700 Hz)", !std::strcmp(text, "700 Hz"));

	expect("silent with no notes", peak(run(plugin, 0.25)) == 0);

	preset("Pure sine");
	note(CLAP_EVENT_NOTE_ON, 69, 1000);
	std::vector<float> s = run(plugin, 1);
	expect("silent before the note's exact start", peak(s, 0, 1000.0 / RATE) == 0);
	expect("A4 sounds", peak(s, 0.1) > 0.05, peak(s, 0.1));
	expect("A4 is 440 Hz", std::fabs(pitch(s) - 440.0) < 0.5, pitch(s));
	note(CLAP_EVENT_NOTE_OFF, 69);
	s = run(plugin, 0.5);
	expect("silent after the note is let go", peak(s, 0.2) == 0, peak(s, 0.2));

	preset("Pure sine");
	knob(synth::SINE, 0);
	knob(synth::SAW, 1);
	knob(synth::LP_CUTOFF, synth::to_position(synth::LP_CUTOFF, 300));
	note(CLAP_EVENT_NOTE_ON, 48);
	s = run(plugin, 0.5);
	const double dull = brightness(s, 0.2, 0.5);
	knob(synth::LP_CUTOFF, 1);
	s = run(plugin, 0.5);
	expect("opening the low filter makes it brighter", brightness(s, 0.2, 0.5) > dull * 3, brightness(s, 0.2, 0.5) / dull);
	const double full = brightness(s, 0.2, 0.5);
	knob(synth::HP_CUTOFF, synth::to_position(synth::HP_CUTOFF, 2000));
	s = run(plugin, 0.5);
	expect("raising the high filter thins it", brightness(s, 0.2, 0.5) > full * 1.5, brightness(s, 0.2, 0.5) / full);
	note(CLAP_EVENT_NOTE_OFF, 48);
	run(plugin, 0.5);

	preset("Pure sine");
	knob(synth::SINE, 0);
	knob(synth::SAW, 1);
	knob(synth::LP_CUTOFF, synth::to_position(synth::LP_CUTOFF, 400));
	knob(synth::SWEEP_START, synth::to_position(synth::SWEEP_START, -2));
	knob(synth::SWEEP_PEAK, synth::to_position(synth::SWEEP_PEAK, 4));
	knob(synth::SWEEP_ATTACK, synth::to_position(synth::SWEEP_ATTACK, 1));
	knob(synth::SWEEP_DECAY, synth::to_position(synth::SWEEP_DECAY, 1));
	note(CLAP_EVENT_NOTE_ON, 48);
	s = run(plugin, 3);
	const double start = brightness(s, 0.02, 0.12), top = brightness(s, 0.9, 1.05), settled = brightness(s, 2.5, 3);
	expect("the sweep opens up as the note is held", top > start * 3, top / start);
	expect("...and settles back", settled < top * 0.6, settled / top);
	note(CLAP_EVENT_NOTE_OFF, 48);
	run(plugin, 0.5);

	preset("Pure sine");
	knob(synth::SINE, 0);
	knob(synth::NOISE, 1);
	note(CLAP_EVENT_NOTE_ON, 60);
	s = run(plugin, 0.5);
	expect("noise sounds", peak(s, 0.1) > 0.05 && brightness(s, 0.1, 0.5) > 0.5, brightness(s, 0.1, 0.5));
	note(CLAP_EVENT_NOTE_OFF, -1);
	run(plugin, 0.5);

	using namespace synth;
	s = hold(plugin, {}, 69);
	expect("plain sine: steady, and the same left and right", movement(s, loudness) < 1.05 && s == last_right, movement(s, loudness));
	s = hold(plugin, { { VOLUME_2, 0.7f }, { DETUNE, 15 } }, 69);
	expect("two detuned layers swell and fade against each other", movement(s, loudness) > 1.5, movement(s, loudness));
	s = hold(plugin, { { VOLUME, 0 }, { VOLUME_2, 0.7f }, { OCTAVE_2, 1 } }, 69);
	expect("layer 2 an octave up is 880 Hz", std::fabs(pitch(s) - 880) < 1, pitch(s));
	const std::vector<std::pair<int, float>> square = { { SINE, 0 }, { SQUARE, 1 }, { PULSE_WIDTH, 0.5f }, { LP_CUTOFF, 6000 } };
	auto with = [&](int id, float v, int id2 = -1, float v2 = 0) {
		std::vector<std::pair<int, float>> c = square;
		c.push_back({ id, v });
		if (id2 >= 0) {
			c.push_back({ id2, v2 });
		}
		return hold(plugin, c);
	};
	const double still = movement(with(PWM_DEPTH, 0), brightness);
	const double moving = movement(with(PWM_DEPTH, 1, PWM_SPEED, 1), brightness);
	expect("pulse width movement changes the tone over time", moving > still * 1.2, moving / still);
	s = with(LFO_FILTER, 3, LFO_SPEED, 1);
	expect("LFO to filter opens and closes it", movement(s, brightness) > still * 2, movement(s, brightness) / still);
	s = hold(plugin, { { LFO_VOLUME, 1 }, { LFO_SPEED, 1 } }, 69);
	expect("LFO to volume pulses the loudness", movement(s, loudness) > 3, movement(s, loudness));
	s = hold(plugin, { { LFO_PITCH, 100 }, { LFO_SPEED, 0.5f } }, 69);
	const double bend = movement(s, [](const std::vector<float> &v, double from, double to) {
		return pitch(std::vector<float>(v.begin() + static_cast<size_t>(from * RATE), v.begin() + static_cast<size_t>(to * RATE)), 0.001);
	});
	expect("LFO to pitch bends the note up and down", bend > 1.08, bend);
	s = hold(plugin, { { CHORUS, 1 }, { CHORUS_SPEED, 1 } }, 69);
	double apart = 0;
	for (size_t i = RATE; i < s.size(); i++) {
		apart = std::fmax(apart, std::fabs(s[i] - last_right[i]));
	}
	expect("chorus makes left and right differ", apart > 0.02, apart);
	plugin->reset(plugin);

	// Touch, the keyboard, the pedal, the wheel.
	const std::vector<std::pair<int, float>> saw = { { SINE, 0 }, { SAW, 1 }, { LP_CUTOFF, 500 }, { KEY_FOLLOW, 0 } };
	auto saw_with = [&](std::vector<std::pair<int, float>> more, int key = 48) {
		std::vector<std::pair<int, float>> c = saw;
		c.insert(c.end(), more.begin(), more.end());    // later settings win
		return hold(plugin, c, key, 1);
	};
	const double fixed = loudness(saw_with({}, 84), 0.3, 1);
	const double followed = loudness(saw_with({ { KEY_FOLLOW, 1 } }, 84), 0.3, 1);
	expect("filters follow the keyboard: a high note is not muffled away", followed > fixed * 2, followed / fixed);
	const double like_middle = followed / loudness(saw_with({ { KEY_FOLLOW, 1 } }, 60), 0.3, 1);
	expect("...it comes through like middle C does", std::fabs(like_middle - 1) < 0.15, like_middle);
	const double middle = loudness(saw_with({}, 60), 0.3, 1);
	expect("...and middle C sounds the same either way", std::fabs(loudness(saw_with({ { KEY_FOLLOW, 1 } }, 60), 0.3, 1) / middle - 1) < 0.01, middle);
	s = hold(plugin, { { LP_CUTOFF, 40 } }, 69, 1);
	expect("the sine skips the filters", peak(s, 0.3) > 0.9 * peak(hold(plugin, {}, 69, 1), 0.3), peak(s, 0.3));

	// One note with a given hit speed, then optionally something done to it while it is held.
	auto touched = [&](std::vector<std::pair<int, float>> changes, double velocity, void (*then)() = nullptr, int key = 48) {
		plugin->reset(plugin);
		preset("Pure sine");
		for (auto &change : changes) {
			knob(change.first, to_position(change.first, change.second));
		}
		note(CLAP_EVENT_NOTE_ON, key, 0, velocity);
		if (then) {
			then();
		}
		return run(plugin, 1);
	};
	const std::vector<std::pair<int, float>> soft_saw = { { SINE, 0 }, { SAW, 1 }, { LP_CUTOFF, 500 }, { KEY_FOLLOW, 0 } };
	auto and_saw = [&](int id, float v) {
		std::vector<std::pair<int, float>> c = soft_saw;
		c.push_back({ id, v });
		return c;
	};
	double soft = loudness(touched({}, 0.2), 0.3, 1), hard = loudness(touched({}, 1.0), 0.3, 1);
	expect("a harder hit is louder", hard > soft * 1.8, hard / soft);
	soft = loudness(touched({ { HIT_LOUD, 0 } }, 0.2), 0.3, 1);
	hard = loudness(touched({ { HIT_LOUD, 0 } }, 1.0), 0.3, 1);
	expect("...unless that knob is at zero", std::fabs(hard / soft - 1) < 0.01, hard / soft);
	soft = brightness(touched(and_saw(HIT_BRIGHT, 4), 0.2), 0.3, 1);
	hard = brightness(touched(and_saw(HIT_BRIGHT, 4), 1.0), 0.3, 1);
	expect("a harder hit is brighter", hard > soft * 1.5, hard / soft);
	auto press = [] { expression(CLAP_NOTE_EXPRESSION_PRESSURE, 48, 1.0); };
	auto press_keyboard = [] { midi(0xD0, 127, 0); };
	auto press_other = [] { expression(CLAP_NOTE_EXPRESSION_PRESSURE, 50, 1.0); };
	const double rest = brightness(touched(and_saw(PRESS_BRIGHT, 3), 0.75), 0.3, 1);
	const double pressed = brightness(touched(and_saw(PRESS_BRIGHT, 3), 0.75, press), 0.3, 1);
	expect("pressing a note makes it brighter", pressed > rest * 1.8, pressed / rest);
	expect("...as does a keyboard's own pressure", brightness(touched(and_saw(PRESS_BRIGHT, 3), 0.75, press_keyboard), 0.3, 1) > rest * 1.8);
	expect("...but not pressure on another note", std::fabs(brightness(touched(and_saw(PRESS_BRIGHT, 3), 0.75, press_other), 0.3, 1) / rest - 1) < 0.01);
	const double light = loudness(touched({ { PRESS_LOUD, 1 } }, 0.75), 0.3, 1);
	const double leaned = loudness(touched({ { PRESS_LOUD, 1 } }, 0.75, press), 0.3, 1);
	expect("pressing a note makes it louder", leaned > light * 1.5, leaned / light);

	s = touched({}, 1.0, [] { midi(0xE0, 127, 127); }, 69);
	expect("pitch wheel up is two semitones", std::fabs(pitch(s, 0.3) - 493.88) < 1, pitch(s, 0.3));
	s = touched({ { BEND_RANGE, 12 } }, 1.0, [] { midi(0xE0, 0, 0); }, 69);
	expect("...and the range knob makes it an octave down", std::fabs(pitch(s, 0.3) - 220) < 1, pitch(s, 0.3));
	s = touched({}, 1.0, [] { expression(CLAP_NOTE_EXPRESSION_TUNING, 69, 12.0); }, 69);
	expect("a bend drawn on a note moves its pitch", std::fabs(pitch(s, 0.3) - 880) < 2, pitch(s, 0.3));

	touched({}, 1.0, [] { midi(0xB0, 64, 127); }, 69);
	note(CLAP_EVENT_NOTE_OFF, 69);
	s = run(plugin, 0.5);
	expect("the pedal holds a note after the key is let go", peak(s, 0.3) > 0.05, peak(s, 0.3));
	midi(0xB0, 64, 0);
	s = run(plugin, 0.5);
	expect("...until the pedal comes up", peak(s, 0.2) == 0, peak(s, 0.2));
	plugin->reset(plugin);
	preset("Pure sine");
	midi(0x90, 69, 100);
	s = run(plugin, 0.5);
	const bool sounded = peak(s, 0.2) > 0.05;
	midi(0x80, 69, 0);
	run(plugin, 0.5);
	expect("notes sent as plain MIDI play too", sounded && peak(run(plugin, 0.2)) == 0);

	const double closed = brightness(saw_with({}), 0.3, 1);
	expect("the master brightness knob opens every filter", brightness(saw_with({ { BRILLIANCE, 3 } }), 0.3, 1) > closed * 2);
	expect("the master resonance knob rings them", loudness(saw_with({ { RESONANCE, 1 } }), 0.3, 1) > loudness(saw_with({}), 0.3, 1) * 1.1);
	auto two_notes = [&](float spread) {
		double heard[2];
		for (double &h : heard) {    // not reset in between: each note is a new one
			preset("Pure sine");
			knob(SPREAD, spread);
			note(CLAP_EVENT_NOTE_ON, 81);
			h = pitch(run(plugin, 1));
			note(CLAP_EVENT_NOTE_OFF, -1);
			run(plugin, 0.5);
		}
		return std::fabs(heard[0] - heard[1]);
	};
	// Over several pairs: any single pair may happen to land close together.
	double spread_apart = 0;
	for (int i = 0; i < 4; i++) {
		spread_apart = std::fmax(spread_apart, two_notes(1));
	}
	expect("note spread makes hits of one key differ slightly", spread_apart > 1 && spread_apart < 11, spread_apart);
	const double same = two_notes(0);
	expect("...and without it they are identical", same < 0.05, same);
	plugin->reset(plugin);

	// Ring modulator: a 440 Hz sine multiplied by 100 Hz leaves 340 and 540 Hz, and no 440.
	s = hold(plugin, { { RING_MIX, 1 }, { RING_SPEED, 100 } }, 69, 1);
	expect("ring modulator gives the sum and difference", tone(s, 340, 0.3, 1) > 0.05 && tone(s, 540, 0.3, 1) > 0.05, tone(s, 340, 0.3, 1));
	expect("...and takes the note itself away", tone(s, 440, 0.3, 1) < 0.005, tone(s, 440, 0.3, 1));
	s = hold(plugin, { { RING_SPEED, 100 } }, 69, 1);
	expect("...and does nothing at zero", tone(s, 440, 0.3, 1) > 0.1 && tone(s, 340, 0.3, 1) < 0.005, tone(s, 440, 0.3, 1));
	// Its speed sweep: 2 octaves up is 400 Hz (a 40 Hz difference tone), falling back to 100 Hz (340 Hz).
	auto ringing = [&] {
		plugin->reset(plugin);
		preset("Pure sine");
		knob(RING_MIX, 1);
		knob(RING_SPEED, to_position(RING_SPEED, 100));
		knob(RING_DEPTH, to_position(RING_DEPTH, 2));
		knob(RING_ATTACK, 0);
		knob(RING_DECAY, to_position(RING_DECAY, 1));
		note(CLAP_EVENT_NOTE_ON, 69);
		return run(plugin, 3);
	};
	s = ringing();
	expect("the ring sweep starts fast and settles", tone(s, 340, 2.4, 3) > 0.05 && tone(s, 340, 0, 0.2) < 0.02, tone(s, 340, 0, 0.2));
	note(CLAP_EVENT_NOTE_ON, 33);    // a second key while the first is held
	s = run(plugin, 0.2);
	expect("...does not start again while a key is down", tone(s, 340, 0, 0.2) > 0.05, tone(s, 340, 0, 0.2));
	note(CLAP_EVENT_NOTE_OFF, -1);
	run(plugin, 0.5);
	note(CLAP_EVENT_NOTE_ON, 69);
	s = run(plugin, 0.2);
	expect("...and does after all keys were up", tone(s, 340, 0, 0.2) < 0.02, tone(s, 340, 0, 0.2));

	// Gliding. One second per octave, from A3 (220 Hz) to A4 (440 Hz).
	auto glide_from = [&](float steps, int from_key, std::vector<int> keys) {
		plugin->reset(plugin);
		preset("Pure sine");
		knob(GLIDE, to_position(GLIDE, 1));
		knob(GLIDE_STEPS, steps);
		note(CLAP_EVENT_NOTE_ON, from_key);
		const std::vector<float> first = run(plugin, 0.3);
		note(CLAP_EVENT_NOTE_OFF, -1);
		run(plugin, 0.5);
		for (int key : keys) {
			note(CLAP_EVENT_NOTE_ON, key);
		}
		return std::make_pair(first, run(plugin, 1.6));
	};
	auto glided = glide_from(0, 57, { 69 });
	expect("the very first note does not glide", std::fabs(pitch(glided.first, 0.05) - 220) < 1, pitch(glided.first, 0.05));
	s = glided.second;
	expect("the next note starts from the one before", std::fabs(pitch_between(s, 0.02, 0.08) - 227.8) < 4, pitch_between(s, 0.02, 0.08));
	expect("...is half way after half a second", std::fabs(pitch_between(s, 0.47, 0.53) - 311) < 5, pitch_between(s, 0.47, 0.53));
	expect("...and arrives", std::fabs(pitch_between(s, 1.1, 1.5) - 440) < 1, pitch_between(s, 1.1, 1.5));
	const double slide = pitch_between(s, 0.255, 0.285) / pitch_between(s, 0.215, 0.245);
	s = glide_from(1, 57, { 69 }).second;
	const double step = pitch_between(s, 0.255, 0.285) / pitch_between(s, 0.215, 0.245);
	expect("smooth gliding keeps moving", slide > 1.02, slide);
	expect("...steps stay on a semitone, then jump", std::fabs(step - 1) < 0.005, step);
	s = glide_from(0, 69, { 57, 69 }).second;
	expect("notes of one chord glide from the chord before, not from each other", tone(s, 440, 0, 0.1) > 0.1, tone(s, 440, 0, 0.1));
	plugin->reset(plugin);

	const double plain = peak(hold(plugin, {}, 69, 1), 0.3);
	expect("master gain at -6 dB halves the sound", std::fabs(peak(hold(plugin, { { MASTER_GAIN, -6.02f } }, 69, 1), 0.3) / plain - 0.5) < 0.01);
	expect("...and all the way down is silent", peak(hold(plugin, { { MASTER_GAIN, -48 } }, 69, 1), 0.3) == 0);

	// The worst case: everything full, 16 notes, both resonances up, then the other extreme.
	for (double extreme : { 1.0, 0.0 }) {
		for (int i = 0; i < synth::PARAM_COUNT; i++) {
			knob(i, extreme);
		}
		knob(synth::ATTACK, 0);
		knob(synth::SUSTAIN, 1);
		knob(synth::VOLUME, 1);
		knob(synth::MASTER_GAIN, synth::to_position(synth::MASTER_GAIN, 0));    // gain above 0 dB may exceed full scale
		for (int k = 0; k < 16; k++) {
			note(CLAP_EVENT_NOTE_ON, 24 + k * 6);
		}
		midi(0xD0, 127, 0);    // and leaning on the keys
		s = run(plugin, 1);
		bool finite = true;
		for (float x : s) {
			finite = finite && std::isfinite(x);
		}
		expect(extreme > 0 ? "all knobs at full: no broken or clipped sound" : "all knobs at zero: no broken sound", finite && peak(s) <= 1.0f, peak(s));
		note(CLAP_EVENT_NOTE_OFF, -1);
		run(plugin, 0.5);
		plugin->reset(plugin);
	}

	// The later controls. Each voice has its own fixed differences, and notes take turns on the voices.
	auto four_notes = [&](float vary) {
		plugin->reset(plugin);
		preset("Pure sine");
		knob(VARY_PITCH, to_position(VARY_PITCH, vary));
		double low = 1e9, high = 0;
		for (int i = 0; i < 4; i++) {
			note(CLAP_EVENT_NOTE_ON, 69);
			const double hz = pitch(run(plugin, 1));
			low = std::fmin(low, hz);
			high = std::fmax(high, hz);
			note(CLAP_EVENT_NOTE_OFF, -1);
			run(plugin, 0.5);
		}
		return high - low;
	};
	expect("voice differences: the same key lands a little differently on each voice", four_notes(1) > 2);
	expect("...and not at all at zero", four_notes(0) < 0.5);
	s = hold(plugin, { { LFO_PITCH, 100 }, { LFO_SPEED, 1 }, { LFO_SHAPE, 3 } }, 69, 1);
	expect("a square LFO jumps between two pitches", std::fabs(pitch_between(s, 0.1, 0.4) - 466) < 3 && std::fabs(pitch_between(s, 0.6, 0.9) - 415) < 3, pitch_between(s, 0.6, 0.9));
	s = hold(plugin, { { HIT_BEND, 700 } }, 69, 1);
	expect("a hit bends up into the note", pitch_between(s, 0.005, 0.03) < 400 && std::fabs(pitch_between(s, 0.6, 1) - 440) < 1, pitch_between(s, 0.005, 0.03));
	auto leaning = [&](std::vector<std::pair<int, float>> changes, bool press) {
		plugin->reset(plugin);
		preset("Pure sine");
		for (auto &change : changes) {
			knob(change.first, to_position(change.first, change.second));
		}
		note(CLAP_EVENT_NOTE_ON, 69);
		midi(0xD0, press ? 127 : 0, 0);
		return run(plugin, 3);
	};
	const double calm = movement(leaning({ { PRESS_VIBRATO, 100 } }, false), pitch_between);
	const double shaken = movement(leaning({ { PRESS_VIBRATO, 100 } }, true), pitch_between);
	expect("pressing harder adds vibrato", calm < 1.01 && shaken > 1.05, shaken);
	const std::vector<std::pair<int, float>> faster = { { LFO_VOLUME, 1 }, { LFO_SPEED, 2 }, { PRESS_SPEED, 2 } };
	const double without = tone(leaning(faster, false), 448, 1, 3), with_it = tone(leaning(faster, true), 448, 1, 3);
	expect("pressing harder speeds the LFO up (2 to 8 Hz)", with_it > 0.025 && without < 0.005, with_it);
	auto sides = [&](float width) {
		const std::vector<float> left = hold(plugin, { { TREMOLO, 1 }, { TREMOLO_SPEED, 1 }, { TREMOLO_WIDTH, width } }, 69, 2);
		return std::make_pair(loudness(left, 1.2, 1.3), loudness(last_right, 1.2, 1.3));
	};
	expect("tremolo swings both sides together", std::fabs(sides(0).first - sides(0).second) < 0.001);
	expect("...or from side to side", std::fabs(sides(1).first - sides(1).second) > 0.05, sides(1).first - sides(1).second);
	const std::vector<float> straight = hold(plugin, { { SINE, 0 }, { SAW, 1 } }, 69, 1);
	const std::vector<float> bent = hold(plugin, { { SINE, 0 }, { SAW, 1 }, { WAVE_CURVE, 1 } }, 69, 1);
	// The sine adds to the saw's lowest tone. A saw the other way up would cancel it.
	const std::vector<float> with_sine = hold(plugin, { { SINE, 0.3f }, { SAW, 0.8f } }, 69, 1);
	const std::vector<float> saw_alone = hold(plugin, { { SINE, 0 }, { SAW, 0.8f } }, 69, 1);
	expect("adding the sine to the saw makes the low tone stronger", tone(with_sine, 440, 0.3, 1) > 1.2 * tone(saw_alone, 440, 0.3, 1), tone(with_sine, 440, 0.3, 1) / tone(saw_alone, 440, 0.3, 1));
	const std::vector<float> driven = hold(plugin, { { SINE, 0 }, { SAW, 0.8f }, { DRIVE, 1 } }, 69, 1);
	expect("drive changes the tone", std::fabs(tone(driven, 1320, 0.3, 1) / tone(saw_alone, 1320, 0.3, 1) - 1) > 0.05, tone(driven, 1320, 0.3, 1) / tone(saw_alone, 1320, 0.3, 1));
	const std::vector<float> warm = hold(plugin, { { SINE, 0 }, { SAW, 0.8f }, { WARMTH, 1 } }, 69, 1);
	expect("warmth raises the lows against the highs", tone(warm, 440, 0.3, 1) / tone(warm, 8800, 0.3, 1) > 2 * tone(saw_alone, 440, 0.3, 1) / tone(saw_alone, 8800, 0.3, 1));
	// Left and right.
	const std::vector<float> panned = hold(plugin, { { PAN_SWEEP, 1 }, { PAN_SPEED, 1 } }, 69, 2);
	const std::vector<float> panned_right = last_right;
	expect("the pan sweep goes to one side and then the other",
			(loudness(panned, 1.2, 1.3) - loudness(panned_right, 1.2, 1.3)) * (loudness(panned, 1.7, 1.8) - loudness(panned_right, 1.7, 1.8)) < -0.001);
	const std::vector<float> apart_left = hold(plugin, { { VOLUME, 0.7f }, { VOLUME_2, 0.7f }, { OCTAVE_2, 1 }, { PAN_SPREAD, 1 } }, 69, 1);
	expect("layers apart: layer 1 on the left, layer 2 on the right", tone(apart_left, 440, 0.3, 1) > 10 * tone(apart_left, 880, 0.3, 1) && tone(last_right, 880, 0.3, 1) > 10 * tone(last_right, 440, 0.3, 1));
	const std::vector<float> no_bass = hold(plugin, { { SINE, 1 } }, 36, 1);
	const std::vector<float> more_bass = hold(plugin, { { SINE, 1 }, { BASS, 1 } }, 36, 1);
	expect("bass lifts the low notes", loudness(more_bass, 0.3, 1) > 1.8 * loudness(no_bass, 0.3, 1), loudness(more_bass, 0.3, 1) / loudness(no_bass, 0.3, 1));
	expect("the wave curve changes the tone", std::fabs(tone(bent, 440, 0.3, 1) / tone(straight, 440, 0.3, 1) - 1) > 0.05, tone(bent, 440, 0.3, 1) / tone(straight, 440, 0.3, 1));
	s = hold(plugin, { { SINE, 0 }, { TRIANGLE, 1 } }, 69, 1);
	expect("the triangle has odd overtones only", tone(s, 440, 0.3, 1) > 0.05 && tone(s, 880, 0.3, 1) < 0.003 && tone(s, 1320, 0.3, 1) > 0.003, tone(s, 1320, 0.3, 1));
	const double gentle = tone(hold(plugin, { { SINE, 0 }, { SAW, 1 }, { LP_CUTOFF, 500 } }, 69, 1), 3520, 0.3, 1);
	const double steep = tone(hold(plugin, { { SINE, 0 }, { SAW, 1 }, { LP_CUTOFF, 500 }, { SLOPE, 1 } }, 69, 1), 3520, 0.3, 1);
	expect("the steep filter takes away much more of the top", steep < gentle * 0.2, steep / gentle);
	s = hold(plugin, { { FIFTH, 1 } }, 69, 1);
	expect("a fifth up", std::fabs(pitch(s) - 659.3) < 1, pitch(s));
	s = hold(plugin, { { OCTAVE_1, -1 } }, 69, 1);
	expect("layer 1 an octave down", std::fabs(pitch(s) - 220) < 1, pitch(s));
	s = hold(plugin, { { UNISON, 4 }, { UNISON_DETUNE, 50 } }, 69, 3);
	expect("unison voices beat against each other", movement(s, loudness) > 1.5, movement(s, loudness));
	note(CLAP_EVENT_NOTE_ON, 69);
	run(plugin, 0.3);
	note(CLAP_EVENT_NOTE_OFF, 69);
	run(plugin, 0.5);
	expect("...and all of them let go", peak(run(plugin, 0.3)) == 0);
	const double even = loudness(hold(plugin, {}, 93, 1), 0.3, 1);
	const double quieter = loudness(hold(plugin, { { HIGH_LOUD, -1 } }, 93, 1), 0.3, 1);
	expect("high keys can be made quieter", quieter < even * 0.7, quieter / even);
	auto rings = [&](float kind) {
		plugin->reset(plugin);
		preset("Pure sine");
		knob(RELEASE, to_position(RELEASE, 5));
		knob(SUSTAIN_MODE, kind);
		note(CLAP_EVENT_NOTE_ON, 69);
		run(plugin, 0.3);
		note(CLAP_EVENT_NOTE_OFF, 69);
		run(plugin, 0.1);
		note(CLAP_EVENT_NOTE_ON, 60);
		return tone(run(plugin, 0.6), 440, 0.3, 0.6);
	};
	expect("Sustain I: an old note rings on under a new one", rings(0) > 0.05, rings(0));
	expect("Sustain II: the new note ends it", rings(1) < 0.005, rings(1));
	auto held = [&](float kind) {
		plugin->reset(plugin);
		preset("Pure sine");
		knob(SUSTAIN_MODE, kind);
		midi(0xB0, 64, 127);
		note(CLAP_EVENT_NOTE_ON, 69);
		run(plugin, 0.3);
		note(CLAP_EVENT_NOTE_OFF, 69);
		run(plugin, 0.1);
		note(CLAP_EVENT_NOTE_ON, 60);
		const double left_over = tone(run(plugin, 0.6), 440, 0.3, 0.6);
		midi(0xB0, 64, 0);
		return left_over;
	};
	expect("...with the pedal down, Sustain I still holds it", held(0) > 0.05, held(0));
	expect("...and Sustain II ends it", held(1) < 0.005, held(1));
	plugin->reset(plugin);
	preset("Pure sine");
	note(CLAP_EVENT_NOTE_ON, 69);
	midi(0xB0, 11, 64);
	const double half = peak(run(plugin, 1), 0.3);
	midi(0xB0, 11, 127);
	const double whole = peak(run(plugin, 1), 0.3);
	expect("the expression pedal (CC 11) sets the loudness", std::fabs(half / whole - 0.5) < 0.02, half / whole);
	plugin->reset(plugin);

	// Echo and reverb. A short blip, then what is left of it later.
	auto blip = [&](std::vector<std::pair<int, float>> changes) {
		plugin->reset(plugin);
		preset("Pure sine");
		knob(RELEASE, to_position(RELEASE, 0.02f));
		for (auto &change : changes) {
			knob(change.first, to_position(change.first, change.second));
		}
		note(CLAP_EVENT_NOTE_ON, 69);
		std::vector<float> all = run(plugin, 0.1);
		std::vector<float> right = last_right;
		note(CLAP_EVENT_NOTE_OFF, -1);
		const std::vector<float> rest = run(plugin, 2.9);
		all.insert(all.end(), rest.begin(), rest.end());
		right.insert(right.end(), last_right.begin(), last_right.end());
		last_right = right;
		return all;
	};
	s = blip({ { ECHO, 1 }, { ECHO_TIME, 0.5f }, { ECHO_REPEATS, 0.6f } });
	expect("echo: the blip comes back after its time", loudness(s, 0.52, 0.58) > 0.05 && loudness(s, 0.3, 0.45) < 0.001, loudness(s, 0.52, 0.58));
	expect("...and again, quieter", loudness(s, 1.02, 1.08) > 0.01 && loudness(s, 1.02, 1.08) < loudness(s, 0.52, 0.58), loudness(s, 1.02, 1.08));
	s = blip({ { ECHO, 1 }, { ECHO_TIME, 0.5f }, { ECHO_REPEATS, 0.6f }, { ECHO_SIDES, 1 } });
	expect("echo from side to side: first left, then right", loudness(s, 0.52, 0.58) > 4 * loudness(last_right, 0.52, 0.58) && loudness(last_right, 1.02, 1.08) > 4 * loudness(s, 1.02, 1.08), loudness(last_right, 1.02, 1.08));
	s = blip({ { REVERB, 1 }, { REVERB_LENGTH, 4 } });
	expect("reverb: the room rings on", loudness(s, 1, 1.5) > 0.005, loudness(s, 1, 1.5));
	expect("...fading", loudness(s, 2.5, 3) < 0.6 * loudness(s, 0.5, 1), loudness(s, 2.5, 3) / loudness(s, 0.5, 1));
	const std::vector<float> small = blip({ { REVERB, 1 }, { REVERB_LENGTH, 0.3f } });
	expect("a short reverb is gone much sooner", loudness(small, 1, 1.5) < 0.1 * loudness(s, 1, 1.5), loudness(small, 1, 1.5));
	const std::vector<float> cloudy = blip({ { REVERB, 1 }, { REVERB_LENGTH, 4 }, { REVERB_CLOUD, 1 } });
	expect("cloud: the larger room rings on", loudness(cloudy, 1, 1.5) > 0.002, loudness(cloudy, 1, 1.5));
	expect("...fading", loudness(cloudy, 2.5, 3) < 0.7 * loudness(cloudy, 0.5, 1), loudness(cloudy, 2.5, 3) / loudness(cloudy, 0.5, 1));
	const std::vector<float> between = blip({ { REVERB, 1 }, { REVERB_LENGTH, 4 }, { REVERB_CLOUD, 0.5f } });
	expect("...and halfway to it is heard too", loudness(between, 1, 1.5) > 0.003 && peak(between) < 1, loudness(between, 1, 1.5));
	for (const float part : { 0.0f, 1.0f }) {    // the reverb's width, in the plain room and in the cloud
		auto apart = [&](float width) {
			std::vector<float> d = blip({ { REVERB, 1 }, { REVERB_LENGTH, 4 }, { REVERB_CLOUD, part }, { REVERB_WIDTH, width } });
			for (size_t i = 0; i < d.size() && i < last_right.size(); i++) {
				d[i] -= last_right[i];
			}
			return loudness(d, 1, 1.5);
		};
		const double none = apart(0), most = apart(1);
		expect(part ? "cloud: Width all the way down is mono" : "Width all the way down is mono", none < 1e-6, none);
		expect("...and all the way up is wide", most > 0.0005, most);
	}
	s = blip({ { REVERB_CLOUD, 1 } });
	expect("cloud without Mix is silent", peak(std::vector<float>(s.begin() + RATE / 2, s.end())) == 0);
	s = blip({});
	expect("with both off there is nothing after the note", peak(std::vector<float>(s.begin() + RATE / 2, s.end())) == 0);
	// Turned down to nothing while sounding, an effect forgets; turned up again it does not replay the old sound.
	for (const int amount : { int(ECHO), int(REVERB) }) {
		plugin->reset(plugin);
		preset("Pure sine");
		knob(RELEASE, to_position(RELEASE, 0.02f));
		knob(amount, 1);
		knob(ECHO_REPEATS, to_position(ECHO_REPEATS, 0.9f));
		note(CLAP_EVENT_NOTE_ON, 69);
		run(plugin, 0.3);
		note(CLAP_EVENT_NOTE_OFF, -1);
		knob(amount, 0);
		run(plugin, 0.5);
		knob(amount, 1);
		const double replayed = peak(run(plugin, 1));
		expect(amount == ECHO ? "echo turned down and up again does not replay" : "reverb turned down and up again does not replay", replayed < 1e-9, replayed);
	}

	// Everything feeding back as hard as it can, with a loud chord.
	plugin->reset(plugin);
	preset("Sweep brass");
	for (const auto &change : std::vector<std::pair<int, float>>{ { ECHO, 1 }, { ECHO_TIME, 0.05f }, { ECHO_REPEATS, 0.95f }, { REVERB, 1 }, { REVERB_LENGTH, 12 } }) {
		knob(change.first, to_position(change.first, change.second));
	}
	for (int key : { 36, 48, 55, 60, 64, 67 }) {
		note(CLAP_EVENT_NOTE_ON, key);
	}
	const double hottest = peak(run(plugin, 8));
	expect("the most echo and reverb on a loud chord stays under full scale", hottest < 1, hottest);
	note(CLAP_EVENT_NOTE_OFF, -1);
	knob(REVERB_CLOUD, 1);
	const double clouded = peak(run(plugin, 8));
	expect("...and with the cloud", clouded < 1, clouded);
	note(CLAP_EVENT_NOTE_OFF, -1);
	plugin->reset(plugin);
	expect("reset empties the echo, the reverb and the cloud", peak(run(plugin, 0.3)) < 1e-9);

	// Every ready-made sound, as a three note chord: it is heard, and it does not clip.
	for (int p = 0; p < synth::PRESET_COUNT; p++) {
		plugin->reset(plugin);
		preset(synth::PRESETS[p].name);
		for (int key : { 48, 60, 67 }) {
			note(CLAP_EVENT_NOTE_ON, key);
		}
		s = run(plugin, 4);
		const std::string what = std::string(synth::PRESETS[p].name) + " is heard and does not clip";
		expect(what.c_str(), peak(s) > 0.02f && peak(s) < 1.0f, peak(s));
		note(CLAP_EVENT_NOTE_OFF, -1);
		run(plugin, 0.5);
	}
	plugin->reset(plugin);

	preset("Sweep brass");
	for (int k = 0; k < 16; k++) {
		note(CLAP_EVENT_NOTE_ON, 40 + k);
	}
	const auto before = std::chrono::steady_clock::now();
	run(plugin, 2);
	const double share = std::chrono::duration<double>(std::chrono::steady_clock::now() - before).count() / 2.0 * 100.0;
	expect("16 notes use little of one processor core (%)", share < 25, share);
	plugin->reset(plugin);

	preset("Slow swell");
	run(plugin, 0.01);
	clap_ostream_t out = { nullptr, write_some };
	clap_istream_t in = { nullptr, read_some };
	expect("the knobs can be saved", state->save(plugin, &out) && saved.size() == 8 + 4 * synth::PARAM_COUNT + 32, saved.size());
	preset("Pure sine");
	run(plugin, 0.01);
	double value = 0;
	state->load(plugin, &in);
	params->get_value(plugin, synth::LP_CUTOFF, &value);
	expect("...and loaded back", std::fabs(value - synth::to_position(synth::LP_CUTOFF, 400)) < 1e-5, value);

	const uint32_t old_head[2] = { 0x315a5348, 19 };
	float old_knobs[19];
	for (float &k : old_knobs) {
		k = 0.25f;
	}
	saved.assign(reinterpret_cast<const char *>(old_head), sizeof(old_head));
	saved.append(reinterpret_cast<const char *>(old_knobs), sizeof(old_knobs));
	read_at = 0;
	const bool loaded = state->load(plugin, &in);
	params->get_value(plugin, synth::LP_CUTOFF, &value);
	expect("a project from the one-layer version still loads", loaded && std::fabs(value - 0.25) < 1e-5, value);

	plugin->stop_processing(plugin);
	plugin->deactivate(plugin);
	{    // the arpeggiator, following a DAW that plays at 150 beats a minute: a quarter note every 0.4 s
		plugin->reset(plugin);
		preset("Pure sine");
		for (auto &change : { std::pair<int, float>{ synth::ARP_MODE, 1 }, { synth::ARP_RATE, 2 }, { synth::ATTACK, 0.001f }, { synth::RELEASE, 0.005f } }) {
			knob(change.first, synth::to_position(change.first, change.second));
		}
		run(plugin, 0.5);
		clap_event_transport_t playing = {};
		playing.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_IS_PLAYING | CLAP_TRANSPORT_HAS_BEATS_TIMELINE;
		playing.tempo = 150;
		song = &playing;
		note(CLAP_EVENT_NOTE_ON, 67);
		note(CLAP_EVENT_NOTE_ON, 60);
		note(CLAP_EVENT_NOTE_ON, 64);
		const std::vector<float> s = run(plugin, 1.4);
		song = nullptr;
		const double first = pitch_between(s, 0.05, 0.15), second = pitch_between(s, 0.45, 0.55), third = pitch_between(s, 0.85, 0.95);
		expect("the arpeggiator plays the held chord from the bottom up", std::fabs(first - 261.6) < 2 && std::fabs(second - 329.6) < 2 && std::fabs(third - 392) < 2, second);
		expect("...at the DAW's tempo, with a gap after each note", peak(s, 0.23, 0.39) < 0.001 && peak(s, 0.41, 0.5) > 0.01, peak(s, 0.23, 0.39));
		note(CLAP_EVENT_NOTE_OFF, -1);
		run(plugin, 0.2);
		expect("...and stops when the keys are let go", peak(run(plugin, 1)) < 0.001);
	}

	{    // events on the beat, as an app uses them: the next chord is asked for while this one still sounds
		static synth::Synth engine;
		engine.set_sample_rate(RATE);
		for (auto &change : { std::pair<int, float>{ synth::SAW, 0 }, { synth::SQUARE, 0 }, { synth::SINE, 1 }, { synth::SAW_2, 0 }, { synth::SQUARE_2, 0 }, { synth::SINE_2, 0 }, { synth::CHORUS, 0 }, { synth::REVERB, 0 }, { synth::RELEASE, 0.005f }, { synth::RELEASE_2, 0.005f } }) {
			engine.set_param(change.first, synth::to_position(change.first, change.second));
		}
		std::vector<float> s;
		auto listen = [&](double seconds) {
			for (int i = 0; i < seconds * RATE; i++) {
				float left, right;
				engine.next(left, right);
				s.push_back(left);
			}
		};
		engine.set_tempo(120);    // a beat is half a second
		listen(0.5);
		engine.set_beat(0.2);
		engine.note_on_beat(1, 60, 0.8f, 1.0, 1.0);    // starts 0.8 of a beat from now
		engine.note_on_beat(1, 72, 0.8f, 2.0, 1.0);    // the same id again, a beat later
		listen(2);
		expect("a note waits for its beat", peak(s, 0.6, 0.89) < 0.001 && peak(s, 0.92, 1.0) > 0.01, peak(s, 0.92, 1.0));
		expect("...and one queued behind it, with the same id, still comes", std::fabs(pitch_between(s, 1.5, 1.8) - 523.25) < 4, pitch_between(s, 1.5, 1.8));
		expect("...and ends after its length", peak(s, 2.2, 2.5) < 0.001, peak(s, 2.2, 2.5));
	}

	{    // one key held under more notes than there are voices
		static synth::Synth engine;
		engine.set_sample_rate(RATE);
		for (auto &change : { std::pair<int, float>{ synth::CHORUS, 0 }, { synth::REVERB, 0 }, { synth::RELEASE, 2 }, { synth::RELEASE_2, 2 } }) {
			engine.set_param(change.first, synth::to_position(change.first, change.second));
		}
		std::vector<float> s;
		auto listen = [&](double seconds) {
			s.clear();
			for (int i = 0; i < seconds * RATE; i++) {
				float left, right;
				engine.next(left, right);
				s.push_back(left);
			}
		};
		engine.note_on(1, 48, 0.8f);
		for (int i = 0; i < synth::Synth::VOICES + 4; i++) {
			engine.note_on(2 + i, 60 + i, 0.8f);
			listen(0.02);
			engine.note_off(2 + i);
		}
		listen(30);
		expect("a held key is not taken while other notes are only fading", peak(s, 29, 30) > 0.01, peak(s, 29, 30));
	}

	// Neither reverb may set one speaker against the other, however wide: that sounds hollow and metallic. Heard as
	// what rings on after a burst of noise, so that no one pitch decides it.
	for (int cloud = 0; cloud < 2; cloud++) {
		static synth::Synth engines[2];
		synth::Synth &engine = engines[cloud];
		engine.set_sample_rate(RATE);
		for (auto &change : { std::pair<int, float>{ synth::CHORUS, 0 }, { synth::REVERB, 1 }, { synth::REVERB_WIDTH, 1 }, { synth::REVERB_CLOUD, float(cloud) },
				{ synth::SAW, 0 }, { synth::SAW_2, 0 }, { synth::SQUARE, 0 }, { synth::SQUARE_2, 0 }, { synth::SINE, 0 }, { synth::SINE_2, 0 },
				{ synth::NOISE, 1 }, { synth::NOISE_2, 1 }, { synth::RELEASE, 0.01f }, { synth::RELEASE_2, 0.01f } }) {
			engine.set_param(change.first, synth::to_position(change.first, change.second));
		}
		engine.reset();
		engine.note_on(1, 60, 0.8f);
		double ll = 0, rr = 0, lr = 0;
		for (int i = 0; i < 4 * RATE; i++) {
			float left, right;
			if (i == RATE) {
				engine.note_off(1);
			}
			engine.next(left, right);
			if (i > RATE * 11 / 10) {
				ll += left * left;
				rr += right * right;
				lr += left * right;
			}
		}
		const double agreement = lr / std::sqrt(ll * rr + 1e-20);
		// The cloud's own highs-softening leaves a trace of the sound either side of none.
		expect(cloud ? "the cloud never sets the speakers against each other" : "the reverb never sets the speakers against each other",
				agreement > -0.15, agreement);
	}

	// Striking a held key again, softer or harder, must not click; nor may a jump of the volume knob.
	for (int what = 0; what < 2; what++) {
		static synth::Synth engines[2];
		synth::Synth &engine = engines[what];
		engine.set_sample_rate(RATE);
		for (const synth::Preset &sound : synth::PRESETS) {
			for (int i = 0; i < synth::PARAM_COUNT && !std::strcmp(sound.name, "Pure sine"); i++) {
				if (synth::preset_sets(i)) {
					engine.set_param(i, synth::to_position(i, sound.values[i]));
				}
			}
		}
		engine.reset();
		float a = 0, b = 0, held = 0, struck = 0;    // the last two samples, and the sharpest step before and after
		for (int i = 0; i < RATE; i++) {
			if (i == 0) {
				engine.note_on(1, 57, 0.9f);
			}
			if (i == RATE / 2 + 17) {
				if (what == 0) {
					engine.note_on(1, 57, 0.2f);
				} else {
					engine.set_param(synth::MASTER_GAIN, synth::to_position(synth::MASTER_GAIN, -30));
				}
			}
			float left, right;
			engine.next(left, right);
			const float step = std::fabs(left - 2 * b + a);
			a = b;
			b = left;
			if (i > RATE / 4 && i < RATE / 2) {
				held = std::fmax(held, step);
			} else if (i > RATE / 2) {
				struck = std::fmax(struck, step);
			}
		}
		expect(what == 0 ? "striking a held key again does not click" : "a jump of the volume knob does not click", struck < 4 * held, struck / held);
	}

	// A high saw must not leak out-of-tune tones: what its upper harmonics would fold back to is all but silent.
	{
		static synth::Synth engine;
		engine.set_sample_rate(RATE);
		for (int i = 0; i < synth::PARAM_COUNT; i++) {
			for (const synth::Preset &sound : synth::PRESETS) {
				if (!std::strcmp(sound.name, "Pure sine") && synth::preset_sets(i)) {
					engine.set_param(i, synth::to_position(i, sound.values[i]));
				}
			}
		}
		engine.set_param(synth::SINE, 0);
		engine.set_param(synth::SINE_2, 0);
		engine.set_param(synth::SAW, 1);
		engine.set_param(synth::LP_CUTOFF, 1);
		engine.reset();
		const int key = 86, size = 1 << 16;
		engine.note_on(1, key, 0.75f);
		std::vector<double> s(size);
		float left, right;
		for (int i = 0; i < 20000; i++) {
			engine.next(left, right);
		}
		for (int i = 0; i < size; i++) {
			engine.next(left, right);
			const double x = 2 * 3.141592653589793 * i / size;
			s[i] = left * (0.35875 - 0.48829 * std::cos(x) + 0.14128 * std::cos(2 * x) - 0.01168 * std::cos(3 * x));
		}
		auto level = [&](double hz) {    // how strong one frequency is
			const double turn = 2 * 3.141592653589793 * hz / RATE, k = 2 * std::cos(turn);
			double a = 0, b = 0;
			for (double v : s) {
				const double c = v + k * a - b;
				b = a;
				a = c;
			}
			return a * a + b * b - k * a * b;
		};
		const double hz = synth::note_to_hz(key);
		double folded = 0;
		for (int h = 1; h * hz < 2 * RATE; h++) {
			const double at = std::fabs(h * hz - RATE * std::round(h * hz / RATE));
			if (h * hz > RATE / 2 && at < 10000 && std::fabs(at - hz * std::round(at / hz)) > 40) {
				folded += level(at);
			}
		}
		const double under = 10 * std::log10(folded / level(hz) + 1e-20);
		expect("a high saw adds no out-of-tune tones (dB under the note)", under < -50, under);
	}

	plugin->destroy(plugin);
	entry->deinit();
	dlclose(library);
	std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
	return failed ? 1 : 0;
}
