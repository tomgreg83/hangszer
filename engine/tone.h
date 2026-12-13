#pragma once
#include <cmath>

// The sound engine is plain C++. Nothing in this folder may include Godot or plug-in code, so both can use it.
namespace synth {

class Tone {
public:
	void start(float rate, float hz) {
		if (!active) {    // a note that is still sounding carries on smoothly, without a click
			phase = 0.0f;
			level = 0.0f;
		}
		sample_rate = rate;
		frequency = hz;
		active = true;
		releasing = false;
	}

	void release() { releasing = true; }
	bool is_active() const { return active; }

	float next() {
		if (!active) {
			return 0.0f;
		}
		const float fade = 1.0f / (0.01f * sample_rate);    // 10 ms fade in and out, so it does not click
		level = std::fmin(1.0f, std::fmax(0.0f, level + (releasing ? -fade : fade)));
		const float out = std::sin(phase * 6.2831853f) * level * 0.25f;
		phase += frequency / sample_rate;
		phase -= std::floor(phase);
		if (releasing && level <= 0.0f) {
			active = false;
		}
		return out;
	}

private:
	float sample_rate = 44100.0f;
	float frequency = 440.0f;
	float phase = 0.0f;
	float level = 0.0f;
	bool active = false;
	bool releasing = false;
};

}
