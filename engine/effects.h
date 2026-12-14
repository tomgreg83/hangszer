// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
// GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
#pragma once
// Echo and reverb, the last things the sound passes through. Plain C++: no Godot or plug-in code here.
// Memory is taken when the sample rate is set, never while sound is being made.

#include <algorithm>
#include <cmath>
#include <vector>

namespace synth {

constexpr float ECHO_LONGEST = 4.0f, GAP_LONGEST = 0.2f;    // seconds
constexpr float SILENT = 1e-4f;    // an amount this low is off: a gliding knob may never reach exactly zero

// A stretch of past sound, read back from any distance, between two samples if need be.
struct Line {
	std::vector<float> data;
	int at = 0;

	void resize(int size) {
		data.assign(std::max(size, 4), 0.0f);
		at = 0;
	}
	void clear() { std::fill(data.begin(), data.end(), 0.0f); }
	void write(float x) {
		data[at] = x;
		at = at + 1 == static_cast<int>(data.size()) ? 0 : at + 1;
	}
	// What was written `back` samples ago (1: the latest).
	float read(float back) const {
		const int size = static_cast<int>(data.size());
		float from = at - std::max(1.0f, std::min(back, size - 2.0f));
		from += from < 0 ? size : 0;
		int before = static_cast<int>(from);
		const float part = from - before;
		before -= before >= size ? size : 0;
		const int after = before + 1 == size ? 0 : before + 1;
		return data[before] + (data[after] - data[before]) * part;
	}
	// The same from four samples, for a distance that keeps moving: two would dull the highs more and less as it went.
	float read_smooth(float back) const {
		const int size = static_cast<int>(data.size());
		float from = at - std::max(2.0f, std::min(back, size - 3.0f));
		from += from < 0 ? size : 0;
		int i = static_cast<int>(from);
		const float t = from - i;
		i -= i >= size ? size : 0;
		const float a = data[i == 0 ? size - 1 : i - 1], b = data[i], c = data[i + 1 >= size ? i + 1 - size : i + 1], d = data[i + 2 >= size ? i + 2 - size : i + 2];
		return b + 0.5f * t * (c - a + t * (2.0f * a - 5.0f * b + 4.0f * c - d + t * (3.0f * (b - c) + d - a)));
	}
};

// How far a one-pole low-pass moves towards its input each sample.
inline float smoothing_for(float hz, float rate) { return 1.0f - std::exp(-6.2831853f * std::min(hz, 0.45f * rate) / rate); }

// Repeats that get duller each time round, as on a tape echo. "Sides" sends them from left to right and back.
struct Echo {
	Line left, right;
	float rate = 44100.0f, time = 0.0f, wow = 0.0f, flutter = 0.0f;
	float dull[2] = {}, thin[2] = {};
	bool clean = true;

	void set_sample_rate(float to) {
		rate = to;
		left.resize(static_cast<int>((ECHO_LONGEST + 0.05f) * rate));
		right.resize(static_cast<int>((ECHO_LONGEST + 0.05f) * rate));
		clear();
	}
	void clear() {
		left.clear();
		right.clear();
		dull[0] = dull[1] = thin[0] = thin[1] = wow = flutter = 0.0f;
		clean = true;
	}

	void next(float &l, float &r, float amount, float seconds, float repeats, float tone, float wobble, float sides) {
		if (amount < SILENT) {    // off: nothing is kept, so turning it up later does not bring back old sound
			if (!clean) {
				clear();
			}
			return;
		}
		time = clean ? seconds : time + (seconds - time) * smoothing_for(1.0f, rate);    // turning Time bends the pitch
		clean = false;
		wow += 0.7f / rate;
		wow -= std::floor(wow);
		flutter += 5.3f / rate;
		flutter -= std::floor(flutter);
		const float sway = wobble * (0.003f * std::sin(wow * 6.2831853f) + 0.0003f * std::sin(flutter * 6.2831853f));
		const float back = (time + sway) * rate;
		const float dulling = smoothing_for(600.0f * std::pow(27.0f, tone), rate), thinning = smoothing_for(90.0f, rate);
		float heard[2] = { left.read(back), right.read(back) };
		for (int side = 0; side < 2; side++) {
			dull[side] += (heard[side] - dull[side]) * dulling;
			thin[side] += (dull[side] - thin[side]) * thinning;
			heard[side] = dull[side] - thin[side];
		}
		const float mono = 0.5f * (l + r);
		// Rounded off on the way in, so that many repeats pile up softly.
		left.write(std::tanh(l + (mono - l) * sides + repeats * (heard[0] + (heard[1] - heard[0]) * sides)) + 1e-18f);    // the tiny number keeps silence cheap
		right.write(std::tanh(r * (1.0f - sides) + repeats * (heard[1] + (heard[0] - heard[1]) * sides)) + 1e-18f);
		l = l * (1.0f - 0.3f * amount) + heard[0] * amount;
		r = r * (1.0f - 0.3f * amount) + heard[1] * amount;
	}
};

// Eight echoes of unrelated lengths, each feeding all the others: thousands of reflections that blur into a room.
struct Reverb {
	static constexpr int LINES = 8;
	Line line[LINES], gap[2], smear[2][2];
	float rate = 44100.0f, length[LINES] = {}, keep[LINES] = {}, dull[LINES] = {};
	float kept_for = -1.0f, sway = 0.0f;
	bool clean = true;

	void set_sample_rate(float to) {
		rate = to;
		const float ms[LINES] = { 29.7f, 37.1f, 41.1f, 43.7f, 47.9f, 53.3f, 59.9f, 67.1f };
		for (int i = 0; i < LINES; i++) {
			length[i] = std::floor(ms[i] * 0.001f * rate);
			line[i].resize(static_cast<int>(length[i]) + 64);
		}
		const float smear_ms[2][2] = { { 5.1f, 8.9f }, { 5.7f, 9.7f } };
		for (int side = 0; side < 2; side++) {
			gap[side].resize(static_cast<int>((GAP_LONGEST + 0.01f) * rate));
			for (int stage = 0; stage < 2; stage++) {
				smear[side][stage].resize(static_cast<int>(smear_ms[side][stage] * 0.001f * rate) + 2);
			}
		}
		kept_for = -1.0f;
		clear();
	}
	void clear() {
		for (Line &l : line) {
			l.clear();
		}
		for (int side = 0; side < 2; side++) {
			gap[side].clear();
			smear[side][0].clear();
			smear[side][1].clear();
		}
		std::fill(dull, dull + LINES, 0.0f);
		sway = 0.0f;
		clean = true;
	}

	void next(float &l, float &r, float amount, float seconds, float tone, float before, float width) {
		if (amount < SILENT) {
			if (!clean) {
				clear();
			}
			return;
		}
		clean = false;
		if (seconds != kept_for) {    // how much of each echo is left, so that the whole fades out in `seconds`
			kept_for = seconds;
			for (int i = 0; i < LINES; i++) {
				keep[i] = std::pow(10.0f, -3.0f * length[i] / (seconds * rate));
			}
		}
		float in[2] = { l, r };
		for (int side = 0; side < 2; side++) {
			gap[side].write(in[side] + 1e-18f);
			in[side] = gap[side].read(1.0f + before * rate);
			for (Line &stage : smear[side]) {    // blurs the attack before it reaches the room
				const float old = stage.read(static_cast<float>(stage.data.size()) - 2.0f);
				const float passed = in[side] + 0.6f * old;
				stage.write(passed);
				in[side] = old - 0.6f * passed;
			}
		}
		sway += 0.6f / rate;
		sway -= std::floor(sway);
		const float drift = 8.0f * std::sin(sway * 6.2831853f);    // two lengths move a little, against ringing
		const float dulling = smoothing_for(1000.0f * std::pow(16.0f, tone), rate);
		float out[LINES], mixed[LINES];
		for (int i = 0; i < LINES; i++) {
			out[i] = line[i].read(length[i] + (i == 3 ? drift : i == 6 ? -drift : 0.0f));
			dull[i] += (out[i] - dull[i]) * dulling;
			mixed[i] = dull[i] * keep[i];
		}
		for (int half = 1; half < LINES; half *= 2) {    // every one into every other, without adding loudness
			for (int i = 0; i < LINES; i += 2 * half) {
				for (int j = i; j < i + half; j++) {
					const float a = mixed[j], b = mixed[j + half];
					mixed[j] = a + b;
					mixed[j + half] = a - b;
				}
			}
		}
		for (int i = 0; i < LINES; i++) {
			line[i].write(mixed[i] * 0.35355339f + in[i % 2] * 0.5f);
		}
		// Left and right hear all eight, added with patterns that share nothing. How much of their difference is kept
		// is the width: none is mono, all of it leaves the two sides unrelated. More difference than that would set
		// one speaker against the other, which sounds hollow and metallic. Equally loud at every width.
		const float a = 0.42f * (out[0] - out[1] + out[2] - out[3] + out[4] - out[5] + out[6] - out[7]);
		const float b = 0.42f * (out[0] + out[1] - out[2] - out[3] + out[4] + out[5] - out[6] - out[7]);
		const float loud = 1.0f / std::sqrt(0.5f * (1.0f + width * width));
		const float middle = 0.5f * loud * (a + b), side = 0.5f * loud * width * (a - b);
		const float wet_l = middle + side, wet_r = middle - side;
		l = l * (1.0f - 0.3f * amount) + wet_l * amount;
		r = r * (1.0f - 0.3f * amount) + wet_r * amount;
	}
};


// The reverb's other kind. Three late copies that sway slowly and shimmer quickly turn each tone into a small cloud of
// pitches; then a large room of sixteen echoes, every one drifting at its own speed.
struct Cloud {
	static constexpr int LINES = 16, VOICES = 3, STEP = 32;    // the movement is worked out every STEP samples
	Line late[2], gap[2], smear[2][4], line[LINES];
	float rate = 44100.0f, length[LINES] = {}, keep[LINES] = {}, dull[LINES] = {}, thin[LINES] = {}, soft[2] = {}, blur[2][4] = {};
	float at[2][VOICES] = {}, at_step[2][VOICES] = {}, drift[LINES] = {}, drift_step[LINES] = {};
	float slow = 0.0f, quick = 0.0f, turning[LINES] = {};
	float kept_for = -1.0f, spread = 0.15f;
	int tick = 0;
	bool clean = true;

	void set_sample_rate(float to) {
		rate = to;
		for (int i = 0; i < LINES; i++) {    // 31 to 105 ms, none a multiple of another
			length[i] = (31.0f * std::pow(3.4f, i / 15.0f) + 0.37f * ((i * 7) % 5)) * 0.001f * rate;
			line[i].resize(static_cast<int>(length[i] + 0.002f * rate) + 8);
		}
		const float smear_ms[2][4] = { { 4.3f, 7.1f, 11.9f, 17.3f }, { 4.9f, 7.9f, 12.7f, 18.1f } };
		for (int side = 0; side < 2; side++) {
			late[side].resize(static_cast<int>(0.025f * rate) + 8);
			gap[side].resize(static_cast<int>((GAP_LONGEST + 0.01f) * rate));
			for (int k = 0; k < 4; k++) {
				blur[side][k] = smear_ms[side][k] * 0.001f * rate;
				smear[side][k].resize(static_cast<int>(blur[side][k]) + 4);
			}
		}
		kept_for = -1.0f;
		clear();
	}
	void clear() {
		for (Line &l : line) {
			l.clear();
		}
		for (int side = 0; side < 2; side++) {
			late[side].clear();
			gap[side].clear();
			for (Line &stage : smear[side]) {
				stage.clear();
			}
			soft[side] = 0.0f;
		}
		std::fill(dull, dull + LINES, 0.0f);
		std::fill(thin, thin + LINES, 0.0f);
		slow = quick = 0.0f;
		for (int i = 0; i < LINES; i++) {
			turning[i] = i * 0.37f - std::floor(i * 0.37f);
		}
		tick = 0;
		move(true);
		clean = true;
	}

	void next(float &l, float &r, float amount, float seconds, float tone, float before, float width) {
		if (amount < SILENT) {
			if (!clean) {
				clear();
			}
			return;
		}
		clean = false;
		spread = std::min(1.5f * width, 1.0f);    // beyond 1 the two speakers would get opposite sound
		if (seconds != kept_for) {
			kept_for = seconds;
			for (int i = 0; i < LINES; i++) {
				keep[i] = std::pow(10.0f, -3.0f * length[i] / (seconds * rate));
			}
		}
		if (tick == 0) {
			move(false);
		}
		tick = (tick + 1) % STEP;

		const float dry[2] = { l, r };
		const float full = std::min(1.0f, 4.0f * amount);    // the shimmer eases in with Mix, rather than all at once
		float voiced[2], fed[2];
		for (int side = 0; side < 2; side++) {
			late[side].write(dry[side] + 1e-18f);
			float sum = 0.0f;
			for (int v = 0; v < VOICES; v++) {
				at[side][v] += at_step[side][v];
				sum += late[side].read_smooth(at[side][v]);
			}
			voiced[side] = dry[side] + (0.45f * dry[side] + 0.42f * sum - dry[side]) * full;
			gap[side].write(voiced[side] + 1e-18f);
			float s = gap[side].read(before * rate);
			for (int k = 0; k < 4; k++) {
				const float old = smear[side][k].read(blur[side][k]);
				const float passed = s + 0.62f * old;
				smear[side][k].write(passed);
				s = old - 0.62f * passed;
			}
			fed[side] = s;
		}

		const float dulling = smoothing_for(1000.0f * std::pow(16.0f, tone), rate), thinning = smoothing_for(90.0f, rate);
		float out[LINES], mixed[LINES];
		for (int i = 0; i < LINES; i++) {
			drift[i] += drift_step[i];
			out[i] = line[i].read_smooth(length[i] + drift[i]);
			dull[i] += (out[i] - dull[i]) * dulling;
			thin[i] += (dull[i] - thin[i]) * thinning;
			mixed[i] = (dull[i] - thin[i]) * keep[i];
		}
		for (int half = 1; half < LINES; half *= 2) {    // every one into every other, without adding loudness
			for (int i = 0; i < LINES; i += 2 * half) {
				for (int j = i; j < i + half; j++) {
					const float a = mixed[j], b = mixed[j + half];
					mixed[j] = a + b;
					mixed[j + half] = a - b;
				}
			}
		}
		for (int i = 0; i < LINES; i++) {
			line[i].write(mixed[i] * 0.25f + fed[i & 1] * 0.35f);
		}

		float a = 0.0f, b = 0.0f;
		for (int i = 0; i < LINES; i++) {
			a += out[i] * ((i & 2) ? -1.0f : 1.0f);
			b += out[i] * ((i & 4) ? -1.0f : 1.0f);
		}
		const float middle = 0.15f * (a + b), side_part = 0.15f * (a - b) * spread;
		const float wet[2] = { middle + side_part, middle - side_part };
		const float softening = smoothing_for(3500.0f, rate);
		float heard[2];
		for (int c = 0; c < 2; c++) {
			const float whole = voiced[c] * (1.0f - 0.5f * amount) + wet[c] * amount;
			soft[c] += (whole - soft[c]) * softening;
			heard[c] = whole + (soft[c] - whole) * 0.4f * full;    // the top taken down a little
		}
		l = heard[0];
		r = heard[1];
	}

private:
	// Where every moving length should be STEP samples from now, and how far to go each sample to get there.
	void move(bool at_once) {
		const float passed = at_once ? 0.0f : STEP / rate;
		slow += 0.63f * passed;
		slow -= std::floor(slow);
		quick += 4.2f * passed;
		quick -= std::floor(quick);
		for (int side = 0; side < 2; side++) {
			for (int v = 0; v < VOICES; v++) {
				const float turn = v / 3.0f + side * 0.17f * spread;
				const float ms = 11.0f + 1.7f * v + 1.8f * std::sin(6.2831853f * (slow + turn)) + 0.3f * std::sin(6.2831853f * (quick + turn));
				const float to = ms * 0.001f * rate;
				at_step[side][v] = at_once ? 0.0f : (to - at[side][v]) / STEP;
				at[side][v] = at_once ? to : at[side][v];
			}
		}
		for (int i = 0; i < LINES; i++) {
			const float speed = 0.31f + 0.29f * i + (i % 3) * 0.11f;
			turning[i] += speed * passed;
			turning[i] -= std::floor(turning[i]);
			const float to = std::sin(6.2831853f * turning[i]) * 0.0011f * rate / (1.0f + speed);
			drift_step[i] = at_once ? 0.0f : (to - drift[i]) / STEP;
			drift[i] = at_once ? to : drift[i];
		}
	}
};

}
