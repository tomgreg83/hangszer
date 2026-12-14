// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
// GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
#pragma once
#include <cmath>

// Keeping time, and picking which held key an arpeggiator plays next. Plain C++: no Godot or plug-in code here.
namespace synth {

// Time in beats (quarter notes), counted by the sound itself, one sample at a time.
struct Clock {
	double beat = 0.0, tempo = 120.0;
	bool grid = false;    // someone else's song is playing (a DAW): steps stay on its beat lines

	void advance(float rate) { beat += tempo / (60.0 * rate); }
	// The first line at or after now, lines being `every` beats apart.
	double line(double every) const { return std::ceil(beat / every - 1e-6) * every; }
};

enum ArpMode { ARP_OFF, ARP_UP, ARP_DOWN, ARP_UP_DOWN, ARP_ORDER, ARP_RANDOM };

// The lengths a step can have, in beats: from a whole note to a thirty-second.
inline constexpr int ARP_RATE_COUNT = 9;
inline constexpr double ARP_STEP_BEATS[ARP_RATE_COUNT] = { 4.0, 2.0, 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
inline constexpr const char *ARP_RATE_NAMES[ARP_RATE_COUNT] = { "1/1", "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32" };

// The keys an arpeggiator has to choose from, in the order they went down.
struct Arp {
	static constexpr int MOST = 32;
	struct Key {
		int id, note;
		float velocity, pressure, bend;
		bool pedalled;    // the key is up, the pedal holds it
	};

	Key keys[MOST] = {};
	int count = 0;
	int step = 0, made = 0;    // where in the pattern it is, and how many notes it has played
	int voice = -1, source = -1;    // the note now sounding, and the key it came from
	double next = 0.0, off = 0.0;    // in beats: when the next step comes, and when this one is let go

	int find(int id) const {
		for (int i = 0; i < count; i++) {
			if (keys[i].id == id) {
				return i;
			}
		}
		return -1;
	}

	void press(int id, int note, float velocity) {
		int at = find(id);
		if (at < 0) {
			if (count == MOST) {
				return;
			}
			at = count++;
		}
		keys[at] = { id, note, velocity, 0.0f, 0.0f, false };
	}

	void remove(int at) {
		for (int i = at; i + 1 < count; i++) {
			keys[i] = keys[i + 1];
		}
		count--;
	}

	// Which key to play at this step, and at what pitch. `chance` is a random number 0..1.
	void choose(int mode, int octaves, float chance, int &key, int &note) const {
		int order[MOST];
		for (int i = 0; i < count; i++) {
			int at = i;
			while (mode != ARP_ORDER && at > 0 && keys[order[at - 1]].note > keys[i].note) {
				order[at] = order[at - 1];
				at--;
			}
			order[at] = i;
		}
		const int length = count * octaves;
		int at = step % length;
		if (mode == ARP_DOWN) {
			at = length - 1 - at;
		} else if (mode == ARP_UP_DOWN && length > 1) {
			const int there_and_back = 2 * length - 2;    // the two ends are not played twice
			at = step % there_and_back;
			at = at < length ? at : there_and_back - at;
		} else if (mode == ARP_RANDOM) {
			at = static_cast<int>(chance * length);
			at = at < length ? at : length - 1;
		}
		key = order[at % count];
		note = keys[key].note + 12 * (at / count);
	}
};

}
