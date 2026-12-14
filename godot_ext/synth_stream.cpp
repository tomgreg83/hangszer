// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
// GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
#include "synth_stream.h"

#include <godot_cpp/classes/audio_server.hpp>
#include <godot_cpp/core/class_db.hpp>

using namespace godot;

SynthStream::SynthStream() {
	for (int i = 0; i < synth::PARAM_COUNT; i++) {
		knobs[i] = synth::default_position(i);
	}
}

void SynthStream::push(const Event &event) {
	const unsigned at = written.load();
	if (at - read.load() >= QUEUE) {
		return;    // nothing is playing to take them out
	}
	queue[at % QUEUE] = event;
	written.store(at + 1);
}

bool SynthStream::pop(Event &event) {
	const unsigned at = read.load();
	if (at == written.load()) {
		return false;
	}
	event = queue[at % QUEUE];
	read.store(at + 1);
	return true;
}

Dictionary SynthStream::get_param_info(int index) const {
	Dictionary info;
	ERR_FAIL_INDEX_V(index, synth::PARAM_COUNT, info);
	info["name"] = synth::PARAMS[index].name;
	info["section"] = synth::PARAMS[index].section;
	return info;
}

String SynthStream::get_param_text(int index, double position) const {
	ERR_FAIL_INDEX_V(index, synth::PARAM_COUNT, String());
	char text[64];
	synth::to_text(index, static_cast<float>(position), text, sizeof(text));
	return String(text);
}

void SynthStream::set_param(int index, double position) {
	ERR_FAIL_INDEX(index, synth::PARAM_COUNT);
	knobs[index] = synth::clamp01(static_cast<float>(position));
}

double SynthStream::get_param(int index) const {
	ERR_FAIL_INDEX_V(index, synth::PARAM_COUNT, 0.0);
	return knobs[index];
}

PackedStringArray SynthStream::get_preset_names() const {
	PackedStringArray names;
	for (const synth::Preset &preset : synth::PRESETS) {
		names.push_back(preset.name);
	}
	return names;
}

void SynthStream::load_preset(const String &name) {
	for (const synth::Preset &preset : synth::PRESETS) {
		if (name == preset.name) {
			for (int i = 0; i < synth::PARAM_COUNT; i++) {
				if (synth::preset_sets(i)) {
					knobs[i] = synth::to_position(i, preset.values[i]);
				}
			}
		}
	}
}

Ref<AudioStreamPlayback> SynthStream::_instantiate_playback() const {
	Ref<SynthStreamPlayback> playback;
	playback.instantiate();
	playback->stream = Ref<SynthStream>(const_cast<SynthStream *>(this));
	return playback;
}

void SynthStream::_bind_methods() {
	ClassDB::bind_method(D_METHOD("note_on", "id", "midi_note", "velocity"), &SynthStream::note_on);
	ClassDB::bind_method(D_METHOD("note_off", "id"), &SynthStream::note_off);
	ClassDB::bind_method(D_METHOD("move_note", "id", "midi_note"), &SynthStream::move_note);
	ClassDB::bind_method(D_METHOD("note_on_beat", "id", "midi_note", "velocity", "grid", "length"), &SynthStream::note_on_beat, DEFVAL(0.0));
	ClassDB::bind_method(D_METHOD("set_tempo", "bpm"), &SynthStream::set_tempo);
	ClassDB::bind_method(D_METHOD("get_tempo"), &SynthStream::get_tempo);
	ClassDB::bind_method(D_METHOD("get_beat"), &SynthStream::get_beat);
	ClassDB::bind_method(D_METHOD("set_beat", "beat"), &SynthStream::set_beat);
	ClassDB::bind_method(D_METHOD("set_pressure", "id", "amount"), &SynthStream::set_pressure);
	ClassDB::bind_method(D_METHOD("set_note_bend", "id", "semitones"), &SynthStream::set_note_bend);
	ClassDB::bind_method(D_METHOD("set_pitch_wheel", "amount"), &SynthStream::set_pitch_wheel);
	ClassDB::bind_method(D_METHOD("set_sustain", "down"), &SynthStream::set_sustain);
	ClassDB::bind_method(D_METHOD("set_expression", "amount"), &SynthStream::set_expression);
	ClassDB::bind_method(D_METHOD("get_param_count"), &SynthStream::get_param_count);
	ClassDB::bind_method(D_METHOD("get_param_info", "index"), &SynthStream::get_param_info);
	ClassDB::bind_method(D_METHOD("get_param_text", "index", "position"), &SynthStream::get_param_text);
	ClassDB::bind_method(D_METHOD("set_param", "index", "position"), &SynthStream::set_param);
	ClassDB::bind_method(D_METHOD("get_param", "index"), &SynthStream::get_param);
	ClassDB::bind_method(D_METHOD("get_preset_names"), &SynthStream::get_preset_names);
	ClassDB::bind_method(D_METHOD("load_preset", "name"), &SynthStream::load_preset);
}

void SynthStreamPlayback::_start(double from_pos) {
	engine.reset();
	engine.set_sample_rate(AudioServer::get_singleton()->get_mix_rate());
	playing = true;
}

int32_t SynthStreamPlayback::_mix(AudioFrame *buffer, float rate_scale, int32_t frames) {
	for (int i = 0; i < synth::PARAM_COUNT; i++) {
		engine.set_param(i, stream->knob(i));
	}
	engine.set_tempo(stream->get_tempo());
	SynthStream::Event event;
	while (stream->pop(event)) {
		switch (event.type) {
			case SynthStream::Event::ON:
				engine.note_on(event.id, event.note, event.value);
				break;
			case SynthStream::Event::OFF:
				engine.note_off(event.id);
				break;
			case SynthStream::Event::MOVE:
				engine.move_note(event.id, event.note);
				break;
			case SynthStream::Event::PRESSURE:
				engine.set_pressure(event.id, event.value);
				break;
			case SynthStream::Event::BEND:
				engine.set_tuning(event.id, event.value);
				break;
			case SynthStream::Event::WHEEL:
				engine.set_wheel(event.value);
				break;
			case SynthStream::Event::SUSTAIN:
				engine.set_sustain(event.value > 0.5f);
				break;
			case SynthStream::Event::EXPRESSION:
				engine.set_expression(event.value);
				break;
			case SynthStream::Event::ON_BEAT:
				engine.note_on_beat(event.id, event.note, event.value, event.grid, event.length);
				break;
			case SynthStream::Event::BEAT:
				engine.set_beat(event.grid);
				break;
		}
	}
	for (int32_t i = 0; i < frames; i++) {
		float left = 0.0f, right = 0.0f;
		if (playing) {
			engine.next(left, right);
		}
		buffer[i].left = left;
		buffer[i].right = right;
	}
	stream->report_beat(engine.beat());
	return frames;
}
