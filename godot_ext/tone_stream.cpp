#include "tone_stream.h"

#include <godot_cpp/classes/audio_server.hpp>
#include <godot_cpp/core/class_db.hpp>

using namespace godot;

void ToneStream::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_frequency", "hz"), &ToneStream::set_frequency);
	ClassDB::bind_method(D_METHOD("get_frequency"), &ToneStream::get_frequency);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "frequency"), "set_frequency", "get_frequency");
}

Ref<AudioStreamPlayback> ToneStream::_instantiate_playback() const {
	Ref<ToneStreamPlayback> playback;
	playback.instantiate();
	playback->stream = Ref<ToneStream>(const_cast<ToneStream *>(this));
	return playback;
}

void ToneStreamPlayback::_start(double from_pos) {
	tone.start(AudioServer::get_singleton()->get_mix_rate(), static_cast<float>(stream->get_frequency()));
	playing = true;
}

int32_t ToneStreamPlayback::_mix(AudioFrame *buffer, float rate_scale, int32_t frames) {
	for (int32_t i = 0; i < frames; i++) {
		const float sample = playing ? tone.next() : 0.0f;
		buffer[i].left = sample;
		buffer[i].right = sample;
	}
	return frames;
}
