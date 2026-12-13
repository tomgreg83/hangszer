// The plug-in side of the engine (CLAP format, which Bitwig loads on Mac, Windows and Linux).
// It only passes notes and knob moves to the engine and hands the sound back.
#include <clap/clap.h>

#include <atomic>
#include <cstdio>
#include <cstring>

#include "../engine/synth.h"

namespace {

struct Plugin {
	clap_plugin_t clap;
	synth::Synth engine;
	std::atomic<float> knobs[synth::PARAM_COUNT];    // 0..1; read by the host's screen while audio runs
};

Plugin *self_of(const clap_plugin_t *p) { return static_cast<Plugin *>(p->plugin_data); }

const char *const FEATURES[] = { CLAP_PLUGIN_FEATURE_INSTRUMENT, CLAP_PLUGIN_FEATURE_SYNTHESIZER, CLAP_PLUGIN_FEATURE_STEREO, nullptr };

const clap_plugin_descriptor_t DESCRIPTOR = {
	CLAP_VERSION_INIT, "dev.hangszer.synth", "Hangszer Synth", "Hangszer", "", "", "", "0.2.0",
	"One layer: saw, square, sine and noise through two resonant filters with a sweep.", FEATURES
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
	info->supported_dialects = CLAP_NOTE_DIALECT_CLAP;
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

void handle(Plugin *self, const clap_event_header_t *header) {
	if (header->space_id != CLAP_CORE_EVENT_SPACE_ID) {
		return;
	}
	const auto *note = reinterpret_cast<const clap_event_note_t *>(header);
	switch (header->type) {
		case CLAP_EVENT_NOTE_ON:
			self->engine.note_on(note->key, note->key, static_cast<float>(note->velocity));
			break;
		case CLAP_EVENT_NOTE_OFF:
		case CLAP_EVENT_NOTE_CHOKE:
			self->engine.note_off(note->key);    // key -1 means every note
			break;
		case CLAP_EVENT_PARAM_VALUE: {
			const auto *change = reinterpret_cast<const clap_event_param_value_t *>(header);
			set_knob(self, change->param_id, static_cast<float>(change->value));
			break;
		}
	}
}

clap_process_status process(const clap_plugin_t *p, const clap_process_t *block) {
	Plugin *self = self_of(p);
	if (block->audio_outputs_count < 1 || !block->audio_outputs[0].data32) {
		return CLAP_PROCESS_ERROR;
	}
	for (int i = 0; i < synth::PARAM_COUNT; i++) {
		self->engine.set_param(i, self->knobs[i]);
	}
	const clap_audio_buffer_t &out = block->audio_outputs[0];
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
		const float sample = self->engine.next();
		for (uint32_t channel = 0; channel < out.channel_count; channel++) {
			out.data32[channel][i] = sample;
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

void params_flush(const clap_plugin_t *p, const clap_input_events_t *in, const clap_output_events_t *) {
	for (uint32_t i = 0; i < in->size(in); i++) {
		handle(self_of(p), in->get(in, i));
	}
}

const clap_plugin_params_t PARAMS_EXT = { params_count, params_info, params_value, params_to_text, params_from_text, params_flush };

// Saving the knobs inside a DAW project.
const uint32_t STATE_MARK = 0x315a5348;    // "HSZ1"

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
	return write_all(stream, head, sizeof(head)) && write_all(stream, knobs, sizeof(knobs));
}

bool state_load(const clap_plugin_t *p, const clap_istream_t *stream) {
	uint32_t head[2];
	if (!read_all(stream, head, sizeof(head)) || head[0] != STATE_MARK) {
		return false;
	}
	// A project saved with fewer knobs keeps the defaults for the newer ones.
	for (uint32_t i = 0; i < head[1] && i < synth::PARAM_COUNT; i++) {
		float knob;
		if (!read_all(stream, &knob, sizeof(knob))) {
			return false;
		}
		self_of(p)->knobs[i] = synth::clamp01(knob);
	}
	return true;
}

const clap_plugin_state_t STATE = { state_save, state_load };

// Pages of up to 8 knobs, which Bitwig shows on the device.
const char *const PAGE_NAMES[] = { "Source", "Filter", "Sweep", "Volume" };
const int PAGES[4][8] = {
	{ synth::SAW, synth::SQUARE, synth::PULSE_WIDTH, synth::SINE, synth::NOISE, -1, -1, synth::VOLUME },
	{ synth::HP_CUTOFF, synth::HP_RESONANCE, synth::LP_CUTOFF, synth::LP_RESONANCE, synth::SWEEP_START, synth::SWEEP_PEAK, synth::SWEEP_ATTACK, synth::SWEEP_DECAY },
	{ synth::SWEEP_START, synth::SWEEP_PEAK, synth::SWEEP_ATTACK, synth::SWEEP_DECAY, synth::SWEEP_RELEASE, -1, -1, -1 },
	{ synth::ATTACK, synth::DECAY, synth::SUSTAIN, synth::RELEASE, synth::VOLUME, -1, -1, -1 },
};

uint32_t pages_count(const clap_plugin_t *) { return 4; }

bool pages_get(const clap_plugin_t *, uint32_t index, clap_remote_controls_page_t *page) {
	if (index >= 4) {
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

bool init(const clap_plugin_t *) { return true; }
void destroy(const clap_plugin_t *p) { delete self_of(p); }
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

const clap_plugin_t *create_plugin(const clap_plugin_factory_t *, const clap_host_t *, const char *id) {
	if (std::strcmp(id, DESCRIPTOR.id)) {
		return nullptr;
	}
	Plugin *self = new Plugin();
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
