// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
// GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
#pragma once
#include <array>
#include <atomic>

#include <godot_cpp/classes/audio_frame.hpp>
#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/classes/audio_stream_playback.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>

#include "../engine/synth.h"

// Godot side of the engine: give a SynthStream to an AudioStreamPlayer, start the player once, then send it notes.
// Knobs are numbers 0..1. The game runs on one thread and the sound on another, so notes go through a small queue.
class SynthStream : public godot::AudioStream {
	GDCLASS(SynthStream, godot::AudioStream)

public:
	struct Event {
		enum Type { ON, OFF, MOVE, PRESSURE, BEND, WHEEL, SUSTAIN, EXPRESSION, ON_BEAT, BEAT } type;
		int id, note;
		float value;    // velocity, or the amount for the playing controls
		double grid = 0.0, length = 0.0;    // in beats. For BEAT, `grid` is the beat to move to
	};

	SynthStream();

	// `id` names the key being held (any number); use the same one to let it go or move it.
	void note_on(int id, int midi_note, double velocity) { push({ Event::ON, id, midi_note, static_cast<float>(velocity) }); }
	void note_off(int id) { push({ Event::OFF, id, 0, 0.0f }); }
	void move_note(int id, int midi_note) { push({ Event::MOVE, id, midi_note, 0.0f }); }

	// Time. The tempo is in beats a minute; the engine counts the beats from the sound itself.
	void note_on_beat(int id, int midi_note, double velocity, double grid, double length) { push({ Event::ON_BEAT, id, midi_note, static_cast<float>(velocity), grid, length }); }
	void set_tempo(double bpm) { tempo = bpm; }
	double get_tempo() const { return tempo; }
	double get_beat() const { return heard_beat; }    // as far as the sound has been made
	void set_beat(double beat) { push({ Event::BEAT, 0, 0, 0.0f, beat, 0.0 }); }
	void report_beat(double beat) { heard_beat = beat; }

	// The playing controls. Set a note's pressure and bend after its note_on, which starts them at nothing.
	// An id below 0 means the whole keyboard (pressure) or every sounding note (bend).
	void set_pressure(int id, double amount) { push({ Event::PRESSURE, id, 0, static_cast<float>(amount) }); }
	void set_note_bend(int id, double semitones) { push({ Event::BEND, id, 0, static_cast<float>(semitones) }); }
	void set_pitch_wheel(double amount) { push({ Event::WHEEL, 0, 0, static_cast<float>(amount) }); }    // -1..1, times "Bend range"
	void set_sustain(bool down) { push({ Event::SUSTAIN, 0, 0, down ? 1.0f : 0.0f }); }
	void set_expression(double amount) { push({ Event::EXPRESSION, 0, 0, static_cast<float>(amount) }); }    // starts at 1

	int get_param_count() const { return synth::PARAM_COUNT; }
	godot::Dictionary get_param_info(int index) const;    // name, section
	godot::String get_param_text(int index, double position) const;
	void set_param(int index, double position);
	double get_param(int index) const;
	godot::PackedStringArray get_preset_names() const;
	void load_preset(const godot::String &name);

	godot::Ref<godot::AudioStreamPlayback> _instantiate_playback() const override;

	bool pop(Event &event);
	float knob(int index) const { return knobs[index]; }

protected:
	static void _bind_methods();

private:
	static constexpr unsigned QUEUE = 256;
	std::array<std::atomic<float>, synth::PARAM_COUNT> knobs;
	std::array<Event, QUEUE> queue{};
	std::atomic<unsigned> written{ 0 }, read{ 0 };
	std::atomic<double> tempo{ 120.0 }, heard_beat{ 0.0 };

	void push(const Event &event);
};

class SynthStreamPlayback : public godot::AudioStreamPlayback {
	GDCLASS(SynthStreamPlayback, godot::AudioStreamPlayback)

public:
	godot::Ref<SynthStream> stream;
	void _start(double from_pos) override;
	void _stop() override { playing = false; }
	bool _is_playing() const override { return playing; }
	int32_t _mix(godot::AudioFrame *buffer, float rate_scale, int32_t frames) override;

protected:
	static void _bind_methods() {}

private:
	synth::Synth engine;
	std::atomic<bool> playing{ false };
};
