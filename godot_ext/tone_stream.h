#pragma once
#include <atomic>

#include <godot_cpp/classes/audio_frame.hpp>
#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/classes/audio_stream_playback.hpp>

#include "../engine/tone.h"

// Godot side of the engine: a sound that any AudioStreamPlayer can play.
class ToneStream : public godot::AudioStream {
	GDCLASS(ToneStream, godot::AudioStream)

public:
	void set_frequency(double hz) { frequency = static_cast<float>(hz); }
	double get_frequency() const { return frequency; }
	godot::Ref<godot::AudioStreamPlayback> _instantiate_playback() const override;

protected:
	static void _bind_methods();

private:
	std::atomic<float> frequency{ 440.0f };
};

class ToneStreamPlayback : public godot::AudioStreamPlayback {
	GDCLASS(ToneStreamPlayback, godot::AudioStreamPlayback)

public:
	godot::Ref<ToneStream> stream;
	void _start(double from_pos) override;
	void _stop() override { playing = false; }
	bool _is_playing() const override { return playing; }
	int32_t _mix(godot::AudioFrame *buffer, float rate_scale, int32_t frames) override;

protected:
	static void _bind_methods() {}

private:
	synth::Tone tone;
	std::atomic<bool> playing{ false };    // _mix runs on the audio thread
};
