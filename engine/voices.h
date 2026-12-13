#pragma once
#include <array>
#include "tone.h"

namespace synth {

// MIDI note 69 = A4 = 440 Hz. An octave (12 notes) doubles it.
inline float note_to_hz(int note) {
	return 440.0f * std::pow(2.0f, (note - 69) / 12.0f);
}

// Several notes at once. When all voices are busy, the oldest one is taken over.
class Voices {
public:
	static constexpr int COUNT = 16;

	void set_sample_rate(float rate) { sample_rate = rate; }

	void note_on(int note) {
		int pick = -1;
		for (int i = 0; i < COUNT; i++) {
			if (tones[i].is_active() && notes[i] == note) {
				pick = i;
			}
		}
		for (int i = 0; i < COUNT && pick < 0; i++) {
			if (!tones[i].is_active()) {
				pick = i;
			}
		}
		if (pick < 0) {
			pick = 0;
			for (int i = 1; i < COUNT; i++) {
				if (started[i] < started[pick]) {
					pick = i;
				}
			}
		}
		notes[pick] = note;
		started[pick] = ++counter;
		tones[pick].start(sample_rate, note_to_hz(note));
	}

	// A note below 0 releases everything.
	void note_off(int note) {
		for (int i = 0; i < COUNT; i++) {
			if (note < 0 || notes[i] == note) {
				tones[i].release();
			}
		}
	}

	void reset() { tones = {}; }

	float next() {
		float sum = 0.0f;
		for (Tone &tone : tones) {
			sum += tone.next();
		}
		return sum;
	}

private:
	std::array<Tone, COUNT> tones{};
	std::array<int, COUNT> notes{};
	std::array<unsigned, COUNT> started{};
	unsigned counter = 0;
	float sample_rate = 44100.0f;
};

}
