// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
// GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
#pragma once
#include "params.h"

// Plain C++, like the rest of this folder.
namespace synth {

// Ready-made sounds (presets), in real values: layer 1, layer 2, then the shared controls, in the order of the list in params.h.
// After those come the touch controls of layer 1 and of layer 2, then the master ones, ring and glide.
// Choosing a sound does not move the master gain. After its place come the controls added later, on a line of their own.
// The first one is what the synth starts with.
struct Preset {
	const char *name;
	float values[PARAM_COUNT];
};

inline const Preset PRESETS[] = {
	{ "Sweep brass", {
			0.8f, 0.3f, 0.35f, 0.2f, 0, 30, 0.1f, 700, 0.45f, -2, 3, 0.9f, 2.5f, 1.2f, 0.08f, 1.0f, 0.8f, 1.2f, 0.7f,
			0.8f, 0.4f, 0.3f, 0, 0, 60, 0.1f, 900, 0.35f, -2, 3, 1.3f, 3, 1.4f, 0.12f, 1.2f, 0.8f, 1.4f, 0.55f,
			9, 0, 0.6f, 0.4f, 0.9f, 0.5f, 5, 0, 0, 0, 0.8f, 0.5f,
			1.5f, 0.7f, 1.5f, 0.3f, 1.2f, 0.7f, 1.2f, 0.3f, 0.75f, 0.3f, 0, 0, 2,
			0, 100, 0, 0.005f, 1, 0, 0,
			0,    // master gain, then the later controls
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
			0, 0.4f, 0.35f, 0.5f, 0, 0, 0.2f, 3, 0.7f, 0.02f, 0.47f, 0.25f, 0.4f, 0.2f, 0.3f, 0, 0.3f, 0, 0, 0, 0, 4, 1, 0.5f, 0, 0.6f } },    // echo and reverb
	{ "Slow swell", {
			0.8f, 0.5f, 0.25f, 0.3f, 0, 80, 0.2f, 400, 0.65f, -3, 4, 3.5f, 5, 3, 1.5f, 2, 0.9f, 3, 0.7f,
			0.7f, 0.3f, 0.4f, 0.4f, 0, 40, 0.1f, 300, 0.55f, -2, 3.5f, 5, 6, 3, 2.5f, 2, 0.9f, 3.5f, 0.6f,
			12, -1, 0.25f, 0.5f, 0.4f, 0.6f, 0.2f, 0, 0.3f, 0, 0.9f, 0.4f,
			1, 0.5f, 2, 0.5f, 1, 0.5f, 2, 0.5f, 0.7f, 0.4f, 0, 0, 2,
			0, 100, 0, 0.005f, 1, 0, 0,
			0,    // master gain, then the later controls
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
			0, 0.4f, 0.35f, 0.5f, 0, 0, 0.3f, 4.5f, 0.7f, 0.02f, 0.47f, 0.25f, 0.4f, 0.2f, 0.3f, 0, 0.3f, 0, 0, 0, 0, 4, 1, 0.5f, 0, 0.6f } },    // echo and reverb
	{ "Hollow lead", {
			0, 1, 0.5f, 0.4f, 0, 100, 0, 2500, 0.55f, 0, 1.5f, 0.01f, 0.4f, 0.3f, 0.005f, 0.5f, 0.7f, 0.2f, 0.7f,
			0, 0.8f, 0.25f, 0, 0, 200, 0, 3500, 0.3f, 0, 1, 0.01f, 0.5f, 0.3f, 0.005f, 0.5f, 0.6f, 0.2f, 0.3f,
			6, 1, 1.5f, 0.3f, 2, 0.3f, 5.5f, 12, 0, 0, 0.5f, 0.8f,
			2, 0.6f, 1.5f, 0.2f, 2, 0.6f, 1.5f, 0.2f, 0.75f, 0.2f, 0, 0, 2,
			0, 100, 0, 0.005f, 1, 0, 0,
			0,    // master gain, then the later controls
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
			0.2f, 0.3f, 0.45f, 0.6f, 0.15f, 0.3f, 0.12f, 2.5f, 0.7f, 0.02f, 0.47f, 0.25f, 0.4f, 0.2f, 0.3f, 0, 0.3f, 0, 0, 0, 0, 4, 1, 0.5f, 0, 0.6f } },    // echo and reverb
	{ "Wind", {
			0, 0, 0.5f, 0, 1, 200, 0.6f, 900, 0.8413f, -2, 2, 4, 6, 4, 2, 3, 0.8f, 4, 0.7f,
			0, 0, 0.5f, 0, 1, 500, 0.5f, 2200, 0.8826f, -1, 1.5f, 6, 7, 5, 3, 3, 0.8f, 5, 0.4f,
			0, 0, 1, 0, 1, 0, 0.12f, 0, 0.8f, 0.3f, 0.8f, 0.2f,
			1, 0.7f, 2, 0.5f, 1, 0.7f, 2, 0.5f, 0.75f, 0.3f, 0, 0, 2,
			0, 100, 0, 0.005f, 1, 0, 0,
			0,    // master gain, then the later controls
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
			0, 0.4f, 0.35f, 0.5f, 0, 0, 0.3f, 4, 0.7f, 0.02f, 0.47f, 0.25f, 0.4f, 0.2f, 0.3f, 0, 0.3f, 0, 0, 0, 0, 4, 1, 0.5f, 0, 0.6f } },    // echo and reverb
	{ "Gong", {
			0, 0, 0.5f, 1, 0, 20, 0, 6000, 0.2f, 0, 0, 0.005f, 0.02f, 0.02f, 0.002f, 4, 0, 3, 0.8f,
			0.4f, 0, 0.5f, 0, 0, 20, 0, 3000, 0.2f, 0, 2, 0.005f, 1.5f, 1, 0.002f, 2.5f, 0, 2, 0.5f,
			7, 0, 1, 0, 1, 0, 5, 0, 0, 0, 0.4f, 0.5f,
			1, 0.7f, 0, 0, 1, 0.7f, 0, 0, 0.75f, 0.2f, 0, 0, 2,
			0.8f, 280, 1, 0.005f, 1.5f, 0, 0,
			0,    // master gain, then the later controls
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
			0, 0.4f, 0.35f, 0.5f, 0, 0, 0.3f, 4, 0.7f, 0.02f, 0.47f, 0.25f, 0.4f, 0.2f, 0.3f, 0, 0.3f, 0, 0, 0, 0, 4, 1, 0.5f, 0, 0.6f } },    // echo and reverb
	{ "Pure sine", {
			0, 0, 0.5f, 1, 0, 20, 0, 16000, 0, 0, 0, 0.005f, 0.02f, 0.02f, 0.01f, 0.02f, 1, 0.05f, 0.7f,
			0, 0, 0.5f, 1, 0, 20, 0, 16000, 0, 0, 0, 0.005f, 0.02f, 0.02f, 0.01f, 0.02f, 1, 0.05f, 0,
			0, 0, 1, 0, 1, 0, 5, 0, 0, 0, 0, 0.6f,
			0, 0.7f, 0, 0, 0, 0.7f, 0, 0, 0.75f, 0, 0, 0, 2,
			0, 100, 0, 0.005f, 1, 0, 0,
			0,    // master gain, then the later controls
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
			0, 0.4f, 0.35f, 0.5f, 0, 0, 0, 2.5f, 0.5f, 0.02f, 0.35f, 0, 0, 0, 0, 0, 0.3f, 0, 0, 0, 0, 4, 1, 0.5f, 0, 0.6f } },    // echo and reverb
	// From the factory patch charts in the CS-80 owner's manual (pages 28-30), slider positions turned into our values.
	// Flute and Electric piano are one patch each, so their second layer is a silent copy.
	{ "Strings", {
			0.8f, 0, 0.5f, 0, 0, 203.5f, 0.8f, 5437, 0.8f, -1.225f, 1.921f, 0.0631f, 0.158f, 0.0398f, 0.0631f, 10, 0.6f, 0.0398f, 0.4f,
			0.8f, 0, 0.5f, 0, 0, 203.5f, 0, 20000, 0, 0, 0, 0.005f, 0.02f, 0.02f, 0.002f, 10, 0.95f, 0.0398f, 0.4f,
			7, 0, 0.05f, 0, 0.05f, 0, 5, 0, 0, 0, 0.7f, 0.45f,
			2, 1, 0, 0, 0, 0.2f, 0, 1, 0.75f, 0.3f, 0, 0, 2,
			0, 100, 0, 0.005f, 1, 0, 0,
			0,    // master gain, then the later controls
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
			0, 0.4f, 0.35f, 0.5f, 0, 0, 0.3f, 3, 0.7f, 0.02f, 0.47f, 0.25f, 0.4f, 0.2f, 0.3f, 0, 0.3f, 0, 0, 0, 0, 4, 1, 0.5f, 0, 0.6f } },    // echo and reverb
	{ "Brass", {
			0.8f, 0, 0.5f, 0, 0, 20, 0, 892.2f, 0.4f, -1.225f, 2.826f, 0.251f, 0.891f, 0.0398f, 0.0316f, 10, 0.95f, 0.0398f, 0.7f,
			0.8f, 0, 0.5f, 0, 0, 20, 0, 5437, 0.2f, -1.4f, 1.649f, 0.251f, 0.631f, 0.0794f, 0.126f, 0.631f, 0.8f, 0.02f, 0.7f,
			7, 0, 0.05f, 0, 0.05f, 0, 5, 0, 0, 0, 0.8f, 0.5f,
			0.8f, 0.95f, 2, 0.65f, 1.2f, 0, 2.4f, 1, 0.75f, 0.3f, 0, 0, 2,
			0, 100, 0, 0.005f, 1, 0, 0,
			0,    // master gain, then the later controls
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
			0.1f, 0.25f, 0.5f, 0.6f, 0.15f, 1, 0.15f, 2.5f, 0.7f, 0.02f, 0.47f, 0.25f, 0.4f, 0.2f, 0.3f, 0, 0.3f, 0, 0, 0, 0, 4, 1, 0.5f, 0, 0.6f } },    // echo and reverb
	{ "Flute", {
			0.76f, 0, 0.5f, 0, 0, 20, 0, 892.2f, 0.9652f, 0, 0, 0.005f, 0.02f, 0.02f, 0.0447f, 7.08f, 0.95f, 0.0398f, 0.3f,
			0.76f, 0, 0.5f, 0, 0, 20, 0, 892.2f, 0.9652f, 0, 0, 0.005f, 0.02f, 0.02f, 0.0447f, 7.08f, 0.95f, 0.0398f, 0,
			7, 0, 0.05f, 0, 0.05f, 0, 5, 0, 0, 0, 0.4f, 0.5f,
			0.8f, 0.7f, 0.8f, 0.95f, 0.8f, 0.7f, 0.8f, 0.95f, 0.75f, 0.3f, 0, 0, 2,
			0, 100, 0, 0.005f, 1, 0, 0,
			0,    // master gain, then the later controls
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
			0.12f, 0.3f, 0.35f, 0.6f, 0.15f, 0.3f, 0.25f, 3, 0.7f, 0.02f, 0.47f, 0.25f, 0.4f, 0.2f, 0.3f, 0, 0.3f, 0, 0, 0, 0, 4, 1, 0.5f, 0, 0.6f } },    // echo and reverb
	{ "Electric piano", {
			0, 0.76f, 0.34f, 0, 0, 20, 0, 231.5f, 0.15f, -0.9625f, 1.921f, 0.005f, 0.447f, 0.0282f, 0.002f, 0.158f, 0.4f, 0.158f, 0.525f,
			0, 0.76f, 0.34f, 0, 0, 20, 0, 231.5f, 0.15f, -0.9625f, 1.921f, 0.005f, 0.447f, 0.0282f, 0.002f, 0.158f, 0.4f, 0.158f, 0,
			7, 0, 0.05f, 0, 0.05f, 0, 5, 0, 0, 0, 0.6f, 0.6f,
			1, 0.95f, 0, 0, 1, 0.95f, 0, 0, 0.75f, 0.3f, 0, 0, 2,
			0, 100, 0, 0.005f, 1, 0, 0,
			0,    // master gain, then the later controls
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
			0, 0.4f, 0.35f, 0.5f, 0, 0, 0.18f, 2.5f, 0.7f, 0.02f, 0.47f, 0.25f, 0.4f, 0.2f, 0.3f, 0, 0.3f, 0, 0, 0, 0, 4, 1, 0.5f, 0, 0.6f } },    // echo and reverb
	{ "Organ", {
			0.8f, 0, 0.5f, 0, 0, 82.79f, 0.9652f, 570.3f, 0.9652f, 0, 0, 0.005f, 0.02f, 0.02f, 0.002f, 0.02f, 0.95f, 0.02f, 0.3f,
			0, 0.8f, 0.5f, 0, 0, 20, 0, 892.2f, 0.9652f, 0, 0, 0.005f, 0.02f, 0.02f, 0.002f, 0.112f, 0.4f, 0.02f, 0.3f,
			7, 0, 0.05f, 0, 0.05f, 0, 5, 0, 0, 0, 0.7f, 0.8f,
			0, 0, 0, 0, 0, 0, 0, 0, 0.75f, 0.3f, 0, 0, 2,
			0, 100, 0, 0.005f, 1, 0, 0,
			0,    // master gain, then the later controls
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
			0, 0.4f, 0.35f, 0.5f, 0, 0, 0.2f, 2.5f, 0.7f, 0.02f, 0.47f, 0.25f, 0.4f, 0.2f, 0.3f, 0, 0.3f, 0, 0, 0, 0, 4, 1, 0.5f, 0, 0.6f } },    // echo and reverb
#include "presets_own.inc"
#if __has_include("presets_local.inc")    // more presets that stay on one computer: the file is not in git
#include "presets_local.inc"
#endif
};
inline constexpr int PRESET_COUNT = sizeof(PRESETS) / sizeof(PRESETS[0]);

inline float default_position(int id) { return to_position(id, PRESETS[0].values[id]); }

}
