// The plug-in side of the engine (CLAP format, which Bitwig loads on Mac, Windows and Linux).
// It only passes notes to the engine and hands the sound back.
#include <clap/clap.h>

#include <cstring>

#include "../engine/voices.h"

namespace {

struct Plugin {
	clap_plugin_t clap;
	synth::Voices voices;
};

Plugin *self_of(const clap_plugin_t *p) {
	return static_cast<Plugin *>(p->plugin_data);
}

const char *const FEATURES[] = { CLAP_PLUGIN_FEATURE_INSTRUMENT, CLAP_PLUGIN_FEATURE_SYNTHESIZER, CLAP_PLUGIN_FEATURE_STEREO, nullptr };

const clap_plugin_descriptor_t DESCRIPTOR = {
	CLAP_VERSION_INIT, "dev.hangszer.testtone", "Hangszer Test Tone", "Hangszer", "", "", "", "0.1.0",
	"A plain sine wave that proves the route from the engine into a DAW.", FEATURES
};

// Audio: one stereo output.
uint32_t audio_count(const clap_plugin_t *, bool is_input) {
	return is_input ? 0 : 1;
}

bool audio_get(const clap_plugin_t *, uint32_t index, bool is_input, clap_audio_port_info_t *info) {
	if (is_input || index != 0) {
		return false;
	}
	info->id = 0;
	std::strncpy(info->name, "Output", sizeof(info->name));
	info->flags = CLAP_AUDIO_PORT_IS_MAIN;
	info->channel_count = 2;
	info->port_type = CLAP_PORT_STEREO;
	info->in_place_pair = CLAP_INVALID_ID;
	return true;
}

const clap_plugin_audio_ports_t AUDIO_PORTS = { audio_count, audio_get };

// Notes: one input.
uint32_t note_count(const clap_plugin_t *, bool is_input) {
	return is_input ? 1 : 0;
}

bool note_get(const clap_plugin_t *, uint32_t index, bool is_input, clap_note_port_info_t *info) {
	if (!is_input || index != 0) {
		return false;
	}
	info->id = 0;
	info->supported_dialects = CLAP_NOTE_DIALECT_CLAP;
	info->preferred_dialect = CLAP_NOTE_DIALECT_CLAP;
	std::strncpy(info->name, "Notes", sizeof(info->name));
	return true;
}

const clap_plugin_note_ports_t NOTE_PORTS = { note_count, note_get };

void handle(Plugin *self, const clap_event_header_t *header) {
	if (header->space_id != CLAP_CORE_EVENT_SPACE_ID) {
		return;
	}
	const auto *note = reinterpret_cast<const clap_event_note_t *>(header);
	switch (header->type) {
		case CLAP_EVENT_NOTE_ON:
			self->voices.note_on(note->key);
			break;
		case CLAP_EVENT_NOTE_OFF:
		case CLAP_EVENT_NOTE_CHOKE:
			self->voices.note_off(note->key);
			break;
	}
}

clap_process_status process(const clap_plugin_t *p, const clap_process_t *block) {
	Plugin *self = self_of(p);
	if (block->audio_outputs_count < 1 || !block->audio_outputs[0].data32) {
		return CLAP_PROCESS_ERROR;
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
		const float sample = self->voices.next();
		for (uint32_t channel = 0; channel < out.channel_count; channel++) {
			out.data32[channel][i] = sample;
		}
	}
	return CLAP_PROCESS_CONTINUE;
}

bool init(const clap_plugin_t *) { return true; }
void destroy(const clap_plugin_t *p) { delete self_of(p); }
bool activate(const clap_plugin_t *p, double rate, uint32_t, uint32_t) {
	self_of(p)->voices.set_sample_rate(static_cast<float>(rate));
	return true;
}
void deactivate(const clap_plugin_t *) {}
bool start_processing(const clap_plugin_t *) { return true; }
void stop_processing(const clap_plugin_t *) {}
void reset(const clap_plugin_t *p) { self_of(p)->voices.reset(); }
void on_main_thread(const clap_plugin_t *) {}

const void *get_extension(const clap_plugin_t *, const char *id) {
	if (!std::strcmp(id, CLAP_EXT_AUDIO_PORTS)) {
		return &AUDIO_PORTS;
	}
	if (!std::strcmp(id, CLAP_EXT_NOTE_PORTS)) {
		return &NOTE_PORTS;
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
