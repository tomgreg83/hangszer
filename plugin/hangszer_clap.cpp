// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
// GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
// The plug-in side of the engine (CLAP format, which Bitwig loads on Mac, Windows and Linux).
// It only passes notes and knob moves to the engine and hands the sound back.
#include <clap/clap.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "../engine/synth.h"
#include "panel.h"
#include "panel_layout.h"

namespace {

// Something the person did on the panel, waiting to be passed on to the host (for undo, automation and saving).
struct Move {
	uint16_t type;
	uint32_t id;
	float value;
};

constexpr unsigned MOVES = 1024;

struct Plugin {
	clap_plugin_t clap;
	const clap_host_t *host = nullptr;
	synth::Synth engine;
	std::atomic<float> knobs[synth::PARAM_COUNT];    // 0..1; read by the host's screen while audio runs
	std::array<Move, MOVES> moves{};
	std::atomic<unsigned> moved{ 0 }, passed{ 0 };
	int preset = 0;    // the preset last picked, -1: not known. The knobs start as preset 0. Main thread only.
	void *view = nullptr;
	double sharpness = 1.0;    // pixels per point, as the host says (not used on a Mac)
	clap_id timer = CLAP_INVALID_ID;    // Linux: the host's timer that runs the panel
	int32_t note_ids[128];    // the host's number for the note on each key, in case it only names that
};

Plugin *self_of(const clap_plugin_t *p) { return static_cast<Plugin *>(p->plugin_data); }

const char *const FEATURES[] = { CLAP_PLUGIN_FEATURE_INSTRUMENT, CLAP_PLUGIN_FEATURE_SYNTHESIZER, CLAP_PLUGIN_FEATURE_STEREO, nullptr };

const clap_plugin_descriptor_t DESCRIPTOR = {
	CLAP_VERSION_INIT, "dev.hangszer.synth", "GT83", "GT83", "", "", "", "0.10.0",
	"Two layers with resonant filters and sweeps, touch response, LFO movement, ring modulator, gliding and stereo chorus.", FEATURES
};

// Audio: one stereo output.
uint32_t audio_count(const clap_plugin_t *, bool is_input) { return is_input ? 0 : 1; }

bool audio_get(const clap_plugin_t *, uint32_t index, bool is_input, clap_audio_port_info_t *info) {
	if (is_input || index != 0) {
		return false;
	}
	info->id = 0;
	std::snprintf(info->name, sizeof(info->name), "Output");
	info->flags = CLAP_AUDIO_PORT_IS_MAIN;
	info->channel_count = 2;
	info->port_type = CLAP_PORT_STEREO;
	info->in_place_pair = CLAP_INVALID_ID;
	return true;
}

const clap_plugin_audio_ports_t AUDIO_PORTS = { audio_count, audio_get };

// Notes: one input.
uint32_t note_count(const clap_plugin_t *, bool is_input) { return is_input ? 1 : 0; }

bool note_get(const clap_plugin_t *, uint32_t index, bool is_input, clap_note_port_info_t *info) {
	if (!is_input || index != 0) {
		return false;
	}
	info->id = 0;
	info->supported_dialects = CLAP_NOTE_DIALECT_CLAP | CLAP_NOTE_DIALECT_MIDI;    // MIDI: wheel, pedal, pressure
	info->preferred_dialect = CLAP_NOTE_DIALECT_CLAP;
	std::snprintf(info->name, sizeof(info->name), "Notes");
	return true;
}

const clap_plugin_note_ports_t NOTE_PORTS = { note_count, note_get };

void set_knob(Plugin *self, uint32_t id, float position) {
	if (id < synth::PARAM_COUNT) {
		self->knobs[id] = synth::clamp01(position);
		self->engine.set_param(id, position);
	}
}

// Pressure and bending of a single note, which Bitwig lets you draw on it. A key below 0 means every note.
void handle_expression(Plugin *self, const clap_event_note_expression_t *event) {
	int key = event->key;
	if (key < 0 && event->note_id >= 0) {    // only the note's number is given: find its key
		for (int k = 0; k < 128 && key < 0; k++) {
			key = self->note_ids[k] == event->note_id ? k : -1;
		}
		if (key < 0) {
			return;
		}
	}
	if (event->expression_id == CLAP_NOTE_EXPRESSION_PRESSURE) {
		self->engine.set_pressure(key, static_cast<float>(event->value));
	} else if (event->expression_id == CLAP_NOTE_EXPRESSION_TUNING) {
		self->engine.set_tuning(key, static_cast<float>(event->value));
	}
}

// What a keyboard sends beyond notes: pitch wheel, pedal, pressure. (Notes too, from hosts that send them this way.)
void handle_midi(Plugin *self, const uint8_t *data) {
	const int kind = data[0] & 0xF0, first = data[1] & 0x7F, second = data[2] & 0x7F;
	switch (kind) {
		case 0x90:
			if (second > 0) {
				self->engine.note_on(first, first, second / 127.0f);
				break;
			}
			[[fallthrough]];    // a "note on" with no speed means let go
		case 0x80:
			self->engine.note_off(first);
			break;
		case 0xA0:
			self->engine.set_pressure(first, second / 127.0f);
			break;
		case 0xD0:
			self->engine.set_pressure(-1, first / 127.0f);
			break;
		case 0xE0: {
			const int amount = (first | second << 7) - 8192;
			self->engine.set_wheel(amount / (amount < 0 ? 8192.0f : 8191.0f));
			break;
		}
		case 0xB0:
			if (first == 64) {    // sustain pedal
				self->engine.set_sustain(second >= 64);
			} else if (first == 11) {    // expression pedal
				self->engine.set_expression(second / 127.0f);
			} else if (first == 120) {    // all sound off
				self->engine.note_off(-1);
			} else if (first == 121) {    // reset controllers
				self->engine.set_wheel(0);
				self->engine.set_pressure(-1, 0);
				self->engine.set_sustain(false);
				self->engine.set_expression(1);
			} else if (first == 123) {    // all notes off
				self->engine.note_off(-1);
			}
			break;
	}
}

// The DAW's tempo and place in the song: the engine's clock follows them. Stopped, or with no DAW to say, it runs on.
void follow(Plugin *self, const clap_event_transport_t *transport) {
	if (!transport) {
		return;
	}
	if (transport->flags & CLAP_TRANSPORT_HAS_TEMPO) {
		self->engine.set_tempo(transport->tempo);
	}
	const bool playing = (transport->flags & CLAP_TRANSPORT_IS_PLAYING) && (transport->flags & CLAP_TRANSPORT_HAS_BEATS_TIMELINE);
	self->engine.sync(static_cast<double>(transport->song_pos_beats) / CLAP_BEATTIME_FACTOR, playing);
}

void handle(Plugin *self, const clap_event_header_t *header) {
	if (header->space_id != CLAP_CORE_EVENT_SPACE_ID) {
		return;
	}
	const auto *note = reinterpret_cast<const clap_event_note_t *>(header);
	switch (header->type) {
		case CLAP_EVENT_NOTE_ON:
			if (note->key >= 0 && note->key < 128) {
				self->note_ids[note->key] = note->note_id;
			}
			self->engine.note_on(note->key, note->key, static_cast<float>(note->velocity));
			break;
		case CLAP_EVENT_NOTE_OFF:
			self->engine.note_off(note->key);    // key -1 means every note
			break;
		case CLAP_EVENT_NOTE_CHOKE:
			self->engine.note_off(note->key, true);    // the pedal does not hold a choked note
			break;
		case CLAP_EVENT_NOTE_EXPRESSION:
			handle_expression(self, reinterpret_cast<const clap_event_note_expression_t *>(header));
			break;
		case CLAP_EVENT_TRANSPORT:
			follow(self, reinterpret_cast<const clap_event_transport_t *>(header));
			break;
		case CLAP_EVENT_MIDI:
			handle_midi(self, reinterpret_cast<const clap_event_midi_t *>(header)->data);
			break;
		case CLAP_EVENT_PARAM_VALUE: {
			const auto *change = reinterpret_cast<const clap_event_param_value_t *>(header);
			set_knob(self, change->param_id, static_cast<float>(change->value));
			break;
		}
	}
}

// Tells the host what was done on the panel.
void pass_on(Plugin *self, const clap_output_events_t *out) {
	for (unsigned at = self->passed.load(); at != self->moved.load(); self->passed.store(++at)) {
		const Move &move = self->moves[at % MOVES];
		if (move.type == CLAP_EVENT_PARAM_VALUE) {
			clap_event_param_value_t event = {};
			event.header = { sizeof(event), 0, CLAP_CORE_EVENT_SPACE_ID, move.type, 0 };
			event.param_id = move.id;
			event.note_id = -1;
			event.port_index = -1;
			event.channel = -1;
			event.key = -1;
			event.value = move.value;
			out->try_push(out, &event.header);
		} else {
			clap_event_param_gesture_t event = {};
			event.header = { sizeof(event), 0, CLAP_CORE_EVENT_SPACE_ID, move.type, 0 };
			event.param_id = move.id;
			out->try_push(out, &event.header);
		}
	}
}

clap_process_status process(const clap_plugin_t *p, const clap_process_t *block) {
	Plugin *self = self_of(p);
	if (block->audio_outputs_count < 1 || !block->audio_outputs[0].data32) {
		return CLAP_PROCESS_ERROR;
	}
	pass_on(self, block->out_events);
	for (int i = 0; i < synth::PARAM_COUNT; i++) {
		self->engine.set_param(i, self->knobs[i]);
	}
	const clap_audio_buffer_t &out = block->audio_outputs[0];
	follow(self, block->transport);
	const uint32_t events = block->in_events->size(block->in_events);
	uint32_t next_event = 0;
	for (uint32_t i = 0; i < block->frames_count; i++) {
		// Each note starts and stops on its exact sample, not at the start of the block.
		while (next_event < events) {
			const clap_event_header_t *header = block->in_events->get(block->in_events, next_event);
			if (header->time > i) {
				break;
			}
			handle(self, header);
			next_event++;
		}
		float left, right;
		self->engine.next(left, right);
		if (out.channel_count >= 2) {
			out.data32[0][i] = left;
			out.data32[1][i] = right;
		} else if (out.channel_count == 1) {
			out.data32[0][i] = 0.5f * (left + right);
		}
	}
	return CLAP_PROCESS_CONTINUE;
}

// Knobs.
uint32_t params_count(const clap_plugin_t *) { return synth::PARAM_COUNT; }

bool params_info(const clap_plugin_t *, uint32_t index, clap_param_info_t *info) {
	if (index >= synth::PARAM_COUNT) {
		return false;
	}
	*info = {};
	info->id = index;
	info->flags = CLAP_PARAM_IS_AUTOMATABLE;
	if (synth::is_switch(index)) {
		info->flags |= CLAP_PARAM_IS_STEPPED;
	}
	std::snprintf(info->name, sizeof(info->name), "%s", synth::PARAMS[index].name);
	std::snprintf(info->module, sizeof(info->module), "%s", synth::PARAMS[index].section);
	info->min_value = 0.0;
	info->max_value = 1.0;
	info->default_value = synth::default_position(index);
	return true;
}

bool params_value(const clap_plugin_t *p, clap_id id, double *out) {
	if (id >= synth::PARAM_COUNT) {
		return false;
	}
	*out = self_of(p)->knobs[id];
	return true;
}

bool params_to_text(const clap_plugin_t *, clap_id id, double value, char *out, uint32_t size) {
	if (id >= synth::PARAM_COUNT) {
		return false;
	}
	synth::to_text(id, static_cast<float>(value), out, size);
	return true;
}

bool params_from_text(const clap_plugin_t *, clap_id, const char *, double *) { return false; }

void params_flush(const clap_plugin_t *p, const clap_input_events_t *in, const clap_output_events_t *out) {
	pass_on(self_of(p), out);
	for (uint32_t i = 0; i < in->size(in); i++) {
		handle(self_of(p), in->get(in, i));
	}
}

const clap_plugin_params_t PARAMS_EXT = { params_count, params_info, params_value, params_to_text, params_from_text, params_flush };

// Saving the knobs inside a DAW project, followed by the name of the preset last picked.
const uint32_t STATE_MARK = 0x315a5348;    // "HSZ1"
const int NAME_SIZE = 32;

bool write_all(const clap_ostream_t *stream, const void *data, uint64_t size) {
	const char *from = static_cast<const char *>(data);
	while (size > 0) {
		const int64_t done = stream->write(stream, from, size);
		if (done <= 0) {
			return false;
		}
		from += done;
		size -= done;
	}
	return true;
}

bool read_all(const clap_istream_t *stream, void *data, uint64_t size) {
	char *to = static_cast<char *>(data);
	while (size > 0) {
		const int64_t done = stream->read(stream, to, size);
		if (done <= 0) {
			return false;
		}
		to += done;
		size -= done;
	}
	return true;
}

bool state_save(const clap_plugin_t *p, const clap_ostream_t *stream) {
	const uint32_t head[2] = { STATE_MARK, synth::PARAM_COUNT };
	float knobs[synth::PARAM_COUNT];
	for (int i = 0; i < synth::PARAM_COUNT; i++) {
		knobs[i] = self_of(p)->knobs[i];
	}
	char name[NAME_SIZE] = {};
	if (self_of(p)->preset >= 0) {
		std::snprintf(name, sizeof(name), "%s", synth::PRESETS[self_of(p)->preset].name);
	}
	return write_all(stream, head, sizeof(head)) && write_all(stream, knobs, sizeof(knobs)) && write_all(stream, name, sizeof(name));
}

bool state_load(const clap_plugin_t *p, const clap_istream_t *stream) {
	uint32_t head[2];
	if (!read_all(stream, head, sizeof(head)) || head[0] != STATE_MARK) {
		return false;
	}
	// A project saved with fewer knobs keeps the defaults for the newer ones.
	for (uint32_t i = 0; i < head[1]; i++) {
		float knob;
		if (!read_all(stream, &knob, sizeof(knob))) {
			return false;
		}
		if (i < synth::PARAM_COUNT) {
			self_of(p)->knobs[i] = synth::clamp01(knob);
		}
	}
	// By name, as the list differs between builds.
	self_of(p)->preset = -1;
	char name[NAME_SIZE];
	if (read_all(stream, name, sizeof(name))) {
		name[NAME_SIZE - 1] = 0;
		for (int i = 0; i < synth::PRESET_COUNT; i++) {
			if (!std::strcmp(name, synth::PRESETS[i].name)) {
				self_of(p)->preset = i;
			}
		}
	}
	return true;
}

const clap_plugin_state_t STATE = { state_save, state_load };

// Pages of up to 8 knobs, which Bitwig shows on the device.
using namespace synth;
const int PAGE_COUNT = 19;
const char *const PAGE_NAMES[PAGE_COUNT] = { "I VCO", "I VCF", "I VCF EG + VCA", "II VCO", "II VCF", "II VCF EG + VCA", "Sub Osc + Chorus", "Touch Response", "Master", "Ring + Portamento", "Voice Variation", "Touch + LFO", "Tremolo + Feet", "VCO + Keyboard", "Delay", "Reverb", "Analog", "Pan", "Arpeggiator" };
const int PAGES[PAGE_COUNT][8] = {
	{ SAW, SQUARE, PULSE_WIDTH, SINE, NOISE, PWM_SPEED, PWM_DEPTH, VOLUME },
	{ HP_CUTOFF, HP_RESONANCE, LP_CUTOFF, LP_RESONANCE, SWEEP_START, SWEEP_PEAK, SWEEP_ATTACK, SWEEP_DECAY },
	{ ATTACK, DECAY, SUSTAIN, RELEASE, SWEEP_RELEASE, -1, -1, -1 },
	{ SAW_2, SQUARE_2, PULSE_WIDTH_2, SINE_2, NOISE_2, PWM_SPEED_2, PWM_DEPTH_2, VOLUME_2 },
	{ HP_CUTOFF_2, HP_RESONANCE_2, LP_CUTOFF_2, LP_RESONANCE_2, SWEEP_START_2, SWEEP_PEAK_2, SWEEP_ATTACK_2, SWEEP_DECAY_2 },
	{ ATTACK_2, DECAY_2, SUSTAIN_2, RELEASE_2, SWEEP_RELEASE_2, DETUNE, OCTAVE_2, VOLUME_2 },
	{ LFO_SPEED, LFO_PITCH, LFO_FILTER, LFO_VOLUME, CHORUS, CHORUS_SPEED, DETUNE, -1 },
	{ HIT_BRIGHT, HIT_LOUD, PRESS_BRIGHT, PRESS_LOUD, HIT_BRIGHT_2, HIT_LOUD_2, PRESS_BRIGHT_2, PRESS_LOUD_2 },
	{ BRILLIANCE, RESONANCE, KEY_FOLLOW, SPREAD, BEND_RANGE, MASTER_GAIN, -1, -1 },
	{ RING_MIX, RING_SPEED, RING_DEPTH, RING_ATTACK, RING_DECAY, GLIDE, GLIDE_STEPS, -1 },
	{ VARY_PITCH, VARY_WIDTH, VARY_CUTOFF, VARY_RESO, VARY_TIMES, VARY_TOUCH, UNISON, UNISON_DETUNE },
	{ HIT_BEND, PRESS_SPEED, PRESS_VIBRATO, PRESS_WAH, LFO_SHAPE, LFO_OWN, SUSTAIN_MODE, PEDAL_WAH },
	{ TREMOLO, TREMOLO_SPEED, TREMOLO_WIDTH, OCTAVE_1, FIFTH, FIFTH_2, WAVE_CURVE, -1 },
	{ TRIANGLE, TRIANGLE_2, SLOPE, SLOPE_2, LOW_BRIGHT, HIGH_BRIGHT, LOW_LOUD, HIGH_LOUD },
	{ ECHO, ECHO_TIME, ECHO_REPEATS, ECHO_TONE, ECHO_WOBBLE, ECHO_SIDES, -1, -1 },
	{ REVERB, REVERB_LENGTH, REVERB_TONE, REVERB_GAP, REVERB_CLOUD, REVERB_WIDTH, -1, -1 },
	{ DRIVE, BASS, WARMTH, DRIFT, CHORUS_DEPTH, -1, -1, -1 },
	{ PAN_SWEEP, PAN_SPEED, PAN_SPREAD, PAN_OWN, PRESS_PAN, -1, -1, -1 },
	{ ARP_MODE, ARP_RATE, ARP_OCTAVES, ARP_GATE, -1, -1, -1, -1 },
};

uint32_t pages_count(const clap_plugin_t *) { return PAGE_COUNT; }

bool pages_get(const clap_plugin_t *, uint32_t index, clap_remote_controls_page_t *page) {
	if (index >= PAGE_COUNT) {
		return false;
	}
	*page = {};
	page->page_id = index;
	std::snprintf(page->section_name, sizeof(page->section_name), "Synth");
	std::snprintf(page->page_name, sizeof(page->page_name), "%s", PAGE_NAMES[index]);
	for (int i = 0; i < 8; i++) {
		page->param_ids[i] = PAGES[index][i] < 0 ? CLAP_INVALID_ID : PAGES[index][i];
	}
	return true;
}

const clap_plugin_remote_controls_t REMOTE_CONTROLS = { pages_count, pages_get };

// The panel.
void record(Plugin *self, uint16_t type, int id, float value) {
	const unsigned at = self->moved.load();
	if (at - self->passed.load() < MOVES) {
		self->moves[at % MOVES] = { type, static_cast<uint32_t>(id), value };
		self->moved.store(at + 1);
	}
	// Ask the host to collect it, in case no sound is running.
	if (self->host && self->host->get_extension) {
		const auto *ext = static_cast<const clap_host_params_t *>(self->host->get_extension(self->host, CLAP_EXT_PARAMS));
		if (ext && ext->request_flush) {
			ext->request_flush(self->host);
		}
	}
}

float panel_get(void *context, int id) { return static_cast<Plugin *>(context)->knobs[id]; }
void panel_grab(void *context, int id) { record(static_cast<Plugin *>(context), CLAP_EVENT_PARAM_GESTURE_BEGIN, id, 0); }
void panel_release(void *context, int id) { record(static_cast<Plugin *>(context), CLAP_EVENT_PARAM_GESTURE_END, id, 0); }
int panel_preset(void *context) { return static_cast<Plugin *>(context)->preset; }
void panel_pick(void *context, int index) { static_cast<Plugin *>(context)->preset = index; }
void panel_turn(void *context, int id, float position) {
	Plugin *self = static_cast<Plugin *>(context);
	self->knobs[id] = synth::clamp01(position);
	record(self, CLAP_EVENT_PARAM_VALUE, id, synth::clamp01(position));
}

#if defined(__APPLE__)
const char *const WINDOW_API = CLAP_WINDOW_API_COCOA;
#elif defined(_WIN32)
const char *const WINDOW_API = CLAP_WINDOW_API_WIN32;
#else
const char *const WINDOW_API = CLAP_WINDOW_API_X11;
#define PANEL_NEEDS_TIMER    // X11 does not call us back: the host's timer does
#endif

bool gui_supported(const clap_plugin_t *, const char *api, bool floating) { return !floating && !std::strcmp(api, WINDOW_API); }
bool gui_preferred(const clap_plugin_t *, const char **api, bool *floating) {
	*api = WINDOW_API;
	*floating = false;
	return true;
}

const clap_host_timer_support_t *host_timers(const Plugin *self) {
	if (!self->host || !self->host->get_extension) {
		return nullptr;
	}
	return static_cast<const clap_host_timer_support_t *>(self->host->get_extension(self->host, CLAP_EXT_TIMER_SUPPORT));
}

bool gui_create(const clap_plugin_t *p, const char *api, bool floating) {
	Plugin *self = self_of(p);
	if (!gui_supported(p, api, floating)) {
		return false;
	}
	if (!self->view) {
		self->view = panel::create({ self, panel_get, panel_grab, panel_turn, panel_release, panel_preset, panel_pick });
#ifdef PANEL_NEEDS_TIMER
		const clap_host_timer_support_t *timers = host_timers(self);
		if (!timers || !timers->register_timer(self->host, 30, &self->timer)) {
			panel::destroy(self->view);
			self->view = nullptr;
		}
#endif
	}
	return self->view != nullptr;
}
void gui_destroy(const clap_plugin_t *p) {
	Plugin *self = self_of(p);
	if (self->timer != CLAP_INVALID_ID) {
		const clap_host_timer_support_t *timers = host_timers(self);
		if (timers) {
			timers->unregister_timer(self->host, self->timer);
		}
		self->timer = CLAP_INVALID_ID;
	}
	if (self->view) {
		panel::destroy(self->view);
		self->view = nullptr;
	}
}
bool gui_scale(const clap_plugin_t *p, double scale) {
#ifdef __APPLE__
	return false;    // a Mac handles sharp screens by itself
#else
	self_of(p)->sharpness = scale < 1.0 ? 1.0 : (scale > 3.0 ? 3.0 : scale);
	return true;
#endif
}
bool gui_size(const clap_plugin_t *p, uint32_t *width, uint32_t *height) {
	const panel::Layout layout = panel::make_layout();
	*width = static_cast<uint32_t>(layout.width * self_of(p)->sharpness + 0.5);
	*height = static_cast<uint32_t>(layout.height * self_of(p)->sharpness + 0.5);
	return true;
}
bool gui_resizable(const clap_plugin_t *) { return false; }
bool gui_hints(const clap_plugin_t *, clap_gui_resize_hints_t *) { return false; }
bool gui_adjust(const clap_plugin_t *p, uint32_t *width, uint32_t *height) { return gui_size(p, width, height); }
bool gui_resize(const clap_plugin_t *p, uint32_t width, uint32_t height) {
	uint32_t w, h;
	gui_size(p, &w, &h);
	return width == w && height == h;
}
bool gui_parent(const clap_plugin_t *p, const clap_window_t *window) {
	Plugin *self = self_of(p);
	if (!self->view) {
		return false;
	}
#if defined(__APPLE__)
	void *parent = window->cocoa;
#elif defined(_WIN32)
	void *parent = window->win32;
#else
	void *parent = reinterpret_cast<void *>(static_cast<uintptr_t>(window->x11));
#endif
	panel::attach(self->view, parent, self->sharpness);
	return true;
}
bool gui_transient(const clap_plugin_t *, const clap_window_t *) { return false; }
void gui_title(const clap_plugin_t *, const char *) {}
bool gui_show(const clap_plugin_t *p) {
	if (self_of(p)->view) {
		panel::show(self_of(p)->view, true);
	}
	return self_of(p)->view != nullptr;
}
bool gui_hide(const clap_plugin_t *p) {
	if (self_of(p)->view) {
		panel::show(self_of(p)->view, false);
	}
	return self_of(p)->view != nullptr;
}

const clap_plugin_gui_t GUI = { gui_supported, gui_preferred, gui_create, gui_destroy, gui_scale, gui_size, gui_resizable, gui_hints, gui_adjust, gui_resize, gui_parent, gui_transient, gui_title, gui_show, gui_hide };

void on_timer(const clap_plugin_t *p, clap_id) {
	if (self_of(p)->view) {
		panel::idle(self_of(p)->view);
	}
}
const clap_plugin_timer_support_t TIMER = { on_timer };

bool init(const clap_plugin_t *) { return true; }
void destroy(const clap_plugin_t *p) {
	gui_destroy(p);
	delete self_of(p);
}
bool activate(const clap_plugin_t *p, double rate, uint32_t, uint32_t) {
	self_of(p)->engine.set_sample_rate(static_cast<float>(rate));
	return true;
}
void deactivate(const clap_plugin_t *) {}
bool start_processing(const clap_plugin_t *) { return true; }
void stop_processing(const clap_plugin_t *) {}
void reset(const clap_plugin_t *p) { self_of(p)->engine.reset(); }
void on_main_thread(const clap_plugin_t *) {}

const void *get_extension(const clap_plugin_t *, const char *id) {
	if (!std::strcmp(id, CLAP_EXT_AUDIO_PORTS)) {
		return &AUDIO_PORTS;
	}
	if (!std::strcmp(id, CLAP_EXT_NOTE_PORTS)) {
		return &NOTE_PORTS;
	}
	if (!std::strcmp(id, CLAP_EXT_PARAMS)) {
		return &PARAMS_EXT;
	}
	if (!std::strcmp(id, CLAP_EXT_GUI)) {
		return &GUI;
	}
	if (!std::strcmp(id, CLAP_EXT_TIMER_SUPPORT)) {
		return &TIMER;
	}
	if (!std::strcmp(id, CLAP_EXT_STATE)) {
		return &STATE;
	}
	if (!std::strcmp(id, CLAP_EXT_REMOTE_CONTROLS) || !std::strcmp(id, CLAP_EXT_REMOTE_CONTROLS_COMPAT)) {
		return &REMOTE_CONTROLS;
	}
	return nullptr;
}

uint32_t plugin_count(const clap_plugin_factory_t *) { return 1; }

const clap_plugin_descriptor_t *plugin_descriptor(const clap_plugin_factory_t *, uint32_t index) {
	return index == 0 ? &DESCRIPTOR : nullptr;
}

const clap_plugin_t *create_plugin(const clap_plugin_factory_t *, const clap_host_t *host, const char *id) {
	if (std::strcmp(id, DESCRIPTOR.id)) {
		return nullptr;
	}
	Plugin *self = new Plugin();
	self->host = host;
	for (int32_t &id : self->note_ids) {
		id = -1;
	}
	for (int i = 0; i < synth::PARAM_COUNT; i++) {
		self->knobs[i] = synth::default_position(i);
	}
	self->clap = { &DESCRIPTOR, self, init, destroy, activate, deactivate, start_processing, stop_processing, reset, process, get_extension, on_main_thread };
	return &self->clap;
}

const clap_plugin_factory_t FACTORY = { plugin_count, plugin_descriptor, create_plugin };

bool entry_init(const char *) { return true; }
void entry_deinit() {}
const void *entry_get_factory(const char *id) {
	return std::strcmp(id, CLAP_PLUGIN_FACTORY_ID) ? nullptr : &FACTORY;
}

}

extern "C" CLAP_EXPORT const clap_plugin_entry_t clap_entry = { CLAP_VERSION_INIT, entry_init, entry_deinit, entry_get_factory };
