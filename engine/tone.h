#pragma once
#include <cmath>

// The sound engine is plain C++. Nothing in this folder may include Godot, so a plug-in can use the same code.
namespace synth {

class Tone {
public:
	void start(float rate, float hz) {
		sample_rate = rate;
		frequency = hz;
		phase = 0.0f;
		level = 0.0f;
	}

	float next() {
		level = std::fmin(1.0f, level + 1.0f / (0.01f * sample_rate));    // 10 ms fade in, so it does not click
		const float out = std::sin(phase * 6.2831853f) * level * 0.25f;
		phase += frequency / sample_rate;
		phase -= std::floor(phase);
		return out;
	}

private:
	float sample_rate = 44100.0f;
	float frequency = 440.0f;
	float phase = 0.0f;
	float level = 0.0f;
};

}
