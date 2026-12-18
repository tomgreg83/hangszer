# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
# GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
extends Node
## A slow background drone for an app: a few low notes taking turns under a quiet, wandering melody, always in key.
## Add it as a node, call start(), then set_view() when the app changes what it is looking at. At the galactic centre
## two soft arpeggios join in. That is its "wandering" music; set_music("progression") plays chords under a melody that
## walks the scale a step at a time instead. It makes its own two synths: one for the drone, one for the arpeggios (the engine's
## knobs belong to a whole synth, and the arpeggios want a different sound). Needs the compiled SynthStream.
##
## Both arpeggios are timed by the second synth's beat clock, so they stay exactly in step with each other.

signal note_started(midi_note: int, part: String)    # "bass", "harmony", "chord", "melody", "arp", "bell", "gong" or a row of the rhythm
signal stepped(step: int)    # the rhythm has reached this sixteenth of its bar
signal mode_changed(mode: String)    # the progression has moved to another mode, so anything playing along can follow
signal note_glided(from_note: int, to_note: int, seconds: float, part: String)    # a held note starts to slide

const MusicState := preload("music_state.gd")    # beside this file, wherever the two are copied to
const Midi := preload("midi_file.gd")

## Laid over whichever sound is chosen: each note sweeps left and right on its own, the two layers sit apart, and the
## echoes bounce from side to side.
const SPACE := {
	"drone": { "Pan per note": 1.0, "Pan I/II": 0.45, "Auto-Pan Depth": 0.5, "Delay Mix": 0.3, "Delay Feedback": 0.5, "Delay Ping-Pong": 1.0, "Chorus": 0.6 },
	"arp": { "Pan per note": 1.0, "Auto-Pan Depth": 0.7, "Delay Mix": 0.35, "Delay Ping-Pong": 1.0, "Reverb Mix": 0.45 },
}
## The drone's own sound: a ready-made one with these knobs turned (positions, 0 to 1). The filters are opened, so that
## the slow movement in the overtones is heard even on low notes.
const DEEP := "Deep swell"
## The sounds the demo app offers, by kind: a few of each. The engine has more (32 ready-made ones, which the plug-in
## still lists); these are the ones worth choosing from while the foundations are being tuned.
const SOUNDS := {
	"Pads": ["Deep swell", "Sweep pad", "Deep pad", "Wide strings"],
	"Leads": ["Sine lead", "Hollow lead", "Neon lead", "Brass"],
	"Percussion": ["Gong", "Great gong", "Iron bells", "Temple bell"],
	"Instruments": ["Harp", "Flute", "Electric piano", "Glass harp"],
}
const DEEP_FROM := "Slow swell"
const DEEP_KNOBS := {
	"I VCO Saw": 0.9, "I VCO Square": 0.7, "II VCO Saw": 0.7, "II VCO Square": 0.6, "I VCF HPF": 0.0,
	"II VCF HPF": 0.0, "I VCF RES H": 0.0, "II VCF RES H": 0.0, "I VCF LPF": 0.6344, "II VCF LPF": 0.5663,
	"I VCF RES L": 0.38, "II VCF RES L": 0.32, "KBD Follow": 0.25, "I PWM Speed": 0.1348, "I PWM Depth": 0.6,
	"II PWM Speed": 0.2024, "II PWM Depth": 0.6, "Detune CH II": 0.14, "Unison Voices": 0.1429, "Unison Detune": 0.09,
	"LFO Speed": 0.136, "LFO VCF": 0.0833, "Chorus": 0.45, "Chorus Depth": 0.45, "Drift": 0.4, "Bass": 0.45,
	"Pan I/II": 0.35, "Pan per note": 1.0, "Auto-Pan Depth": 0.5, "Reverb Mix": 0.4,
}
## The great gong: a big metal plate with a long, deep boom, ready-made in the engine.
const GONG := "Great gong"
## The layers' own sounds start from this ready-made one, all of it silenced (BLANK) before their knobs are turned.
const LAYER_FROM := "Pure sine"
const BLANK := { "I VCO Saw": 0.0, "I VCO Square": 0.0, "I VCO Sine": 0.0, "I VCO Noise": 0.0, "I VCO Triangle": 0.0, "II VCA Level": 0.0, "I VCA Level": 1.0, "I VCF HPF": 0.0, "I VCF RES H": 0.0, "I VCF RES L": 0.0, "I VCF IL": 1.0, "I VCF AL": 0.0, "I VCF Attack": 0.0, "I VCF Decay": 0.5, "I VCF Release": 0.5, "I VCA Attack": 0.0, "I VCA Sustain": 0.0, "I Initial Level": 1.0, "I Initial Brilliance": 0.0, "KBD Follow": 0.0, "Chorus": 0.0, "Delay Mix": 0.0, "Reverb Mix": 0.0, "Unison Voices": 0.0, "Auto-Pan Depth": 0.0, "Pan per note": 0.0, "Pan I/II": 0.0, "Drift": 0.1, "Ring Modulation": 0.0, "Tremolo": 0.0, "LFO VCF": 0.0, "LFO VCO": 0.0, "LFO VCA": 0.0, "Brilliance": 0.5, "Resonance": 0.0 }
const KIT := {
	"deep": { "I VCO Sine": 1.0, "I VCO Square": 0.5, "I VCO Noise": 0.15, "I VCF LPF": 0.1706, "I VCF RES L": 0.55, "I VCF AL": 0.5, "I VCF Decay": 0.3384, "I VCA Decay": 0.4665, "I VCA Release": 0.4665, "Bass": 0.5 },
	"drum": { "I VCO Square": 0.8, "I VCO Noise": 0.45, "I VCF LPF": 0.2917, "I VCF RES L": 0.6, "I VCF AL": 0.31, "I VCF Decay": 0.3077, "I VCA Decay": 0.4029, "I VCA Release": 0.4029, "Reverb Mix": 0.25 },
	"shaker": { "I VCO Noise": 1.0, "I VCF HPF": 0.826, "I VCF LPF": 0.9135, "I VCA Attack": 0.189, "I VCA Decay": 0.2646, "I VCA Release": 0.2646, "Pan per note": 0.5, "Reverb Mix": 0.15 },
	"pulse": { "I VCO Saw": 0.7, "I VCO Square": 0.4, "I VCF LPF": 0.5927, "I VCF RES L": 0.25, "I VCF AL": 0.3, "I VCF Decay": 0.3621, "I VCA Decay": 0.4286, "I VCA Release": 0.4286, "Delay Mix": 0.3, "Delay Feedback": 0.35, "Delay Ping-Pong": 1.0, "Reverb Mix": 0.25, "Chorus": 0.3 },
	"rumble": { "I VCO Noise": 0.7, "I VCO Saw": 0.9, "I VCO Sine": 0.5, "I VCF LPF": 0.271, "I VCF RES L": 0.25, "I VCA Attack": 0.7539, "I VCA Sustain": 1.0, "I VCA Release": 0.7117, "Reverb Mix": 0.3 },
}
## Clean sounds of the drone's own, for views that bring their own rather than play the panel's: matched by measuring
## against a recording. Used by a view's "sound" (bass and chords) and as "melody_sound".
const OWN := {
	"Soft strings": { "I VCO Saw": 0.8, "II VCA Level": 0.8, "II VCO Saw": 0.5, "II VCO Triangle": 0.6, "I VCF HPF": 0.3201, "II VCF HPF": 0.3201, "I VCF LPF": 0.7347, "II VCF LPF": 0.6805, "II VCF IL": 1, "II VCF AL": 0, "II VCF RES L": 0, "II VCF RES H": 0, "I VCA Attack": 0.6706, "I VCA Decay": 0.6811, "I VCA Sustain": 1, "I VCA Release": 0.7354, "II VCA Attack": 0.7074, "II VCA Decay": 0.6811, "II VCA Sustain": 1, "II VCA Release": 0.7549, "Detune CH II": 0.04, "Chorus": 0.15, "Pan per note": 0.15, "KBD Follow": 0.2667, "Reverb Mix": 0.45, "Reverb Cloud": 1, "Reverb Decay": 0.6505, "LFO Speed": 0.1851, "LFO VCF": 0.0333, "Drift": 0.08 },
	"Soft lead": { "I VCO Saw": 0.45, "I VCO Sine": 0.8, "I VCF HPF": 0.3778, "I VCF LPF": 0.767, "I VCF RES L": 0.1, "I VCA Attack": 0.3862, "I VCA Decay": 0.6379, "I VCA Sustain": 0.8, "I VCA Release": 0.6267, "LFO Speed": 0.6037, "LFO VCO": 0.0645, "KBD Follow": 0.3333, "Delay Mix": 0.22, "Delay Time": 0.5728, "Delay Feedback": 0.3571, "Delay Ping-Pong": 0.5, "Reverb Mix": 0.4, "Reverb Cloud": 1, "Reverb Decay": 0.6109, "Drift": 0.08 },
	"Deep strings": { "I VCO Saw": 0.8, "II VCA Level": 0.75, "II VCO Saw": 0.5, "II VCO Triangle": 0.6, "Feet II": 0.6667, "I VCF HPF": 0.0607, "II VCF HPF": 0.225, "I VCF LPF": 0.5801, "II VCF LPF": 0.5801, "II VCF IL": 1, "II VCF AL": 0, "II VCF RES L": 0, "II VCF RES H": 0, "I VCA Attack": 0.6909, "I VCA Decay": 0.6811, "I VCA Sustain": 1, "I VCA Release": 0.7549, "II VCA Attack": 0.7214, "II VCA Decay": 0.6811, "II VCA Sustain": 1, "II VCA Release": 0.7713, "Detune CH II": 0.04, "Chorus": 0.12, "Pan per note": 0.15, "KBD Follow": 0.2, "Reverb Mix": 0.45, "Reverb Cloud": 1, "Reverb Decay": 0.684, "LFO Speed": 0.2244, "LFO VCF": 0.0583, "Drift": 0.08, "Bass": 0.5 },
	"Far lead": { "I VCO Saw": 0.25, "I VCO Sine": 0.9, "I VCF HPF": 0.3778, "I VCF LPF": 0.625, "I VCA Attack": 0.5649, "I VCA Decay": 0.7117, "I VCA Sustain": 0.85, "I VCA Release": 0.6975, "LFO Speed": 0.5904, "LFO VCO": 0.0577, "KBD Follow": 0.2667, "Delay Mix": 0.3, "Delay Time": 0.6394, "Delay Feedback": 0.4592, "Delay Ping-Pong": 0.5, "Reverb Mix": 0.5, "Reverb Cloud": 1, "Reverb Decay": 0.713, "Drift": 0.08 },
}
## The synths, by the names set_knob() takes. Only "drone" and "arp" existed once; the rest are the added layers.
const PARTS := ["drone", "arp", "pad", "melody", "deep", "drum", "shaker", "pulse", "rumble", "gong"]
## The rows of the rhythm, each a string of sixteen steps a bar: "x" strikes.
const ROWS := ["deep", "drum", "shaker", "pulse"]
## How the notes of a melody phrase may fill one bar, by the beats in it.
const BARS := { 3: [[2.0, 1.0], [3.0], [1.0, 1.0, 1.0], [1.5, 0.5, 1.0]], 4: [[2.0, 2.0], [4.0], [1.0, 1.0, 2.0], [3.0, 1.0]] }
const PATTERNS := {
	"Slow pulse": { "deep": "x.......x.....x.", "drum": "......x.....x...", "shaker": "..x...x...x...x.", "pulse": "x..x..x...x..x.." },
	"Heartbeat": { "deep": "x..x............", "drum": "........x..x....", "shaker": "................", "pulse": "................" },
	"Night drive": { "deep": "x.....x.x.....x.", "drum": "....x.......x...", "shaker": "x.x.x.x.x.x.x.x.", "pulse": "x.xx..x.x.xx..x." },
	"Nothing": { "deep": "................", "drum": "................", "shaker": "................", "pulse": "................" },
}
## What each place adds to the drone, all of it changeable with set_setting() and kept by save_settings().
const SETUP := {
	"home": 0,                   # its own key, as a MIDI home note; 0 takes the drone's
	"music": "",                 # "wandering" or "progression" of its own; "" takes the drone's
	"harmony": 0.6,              # how often the bass is two or three notes instead of one (wandering)
	"pedal": false,              # the bass stays on the home note
	"melody_sound": "Night strings",    # "" plays the melody in the drone's own sound
	"melody_db": -11.0,
	"sound": "",                 # bass and chords: "" plays the panel's sound, or one of OWN or a ready-made one
	"pad_db": -9.0,
	"stretch": 1.0,              # how many times longer than usual the melody's notes are
	"raise": 0,                  # octaves the progression's chords are lifted
	"bass_raise": 0,             # ...and its bass
	"sweep_depth": 1.0,
	"sweep_speed": 1.0,
	"rumble": false,
	"rumble_db": -10.0,
	"gong": false,
	"gong_bars": 8,              # bars between strikes
	"gong_db": -5.0,
	"rhythm": false,
	"rhythm_db": -9.0,
	"tempo": 76.0,
	"bar": 4,                    # beats in a bar: 4, or 3 for a waltz, which uses the first twelve steps
	"after": 16.0,               # seconds before the rhythm comes in
	"echo": 0.3,                 # of the pulse notes, three sixteenths apart
	"deep": "x.......x.....x.",
	"drum": "......x.....x...",
	"shaker": "..x...x...x...x.",
	"pulse": "x..x..x...x..x..",
}
const PLACES := {
	"solar": { "melody_sound": "Glass harp" },
	"interstellar": {},
	"galaxy": { "melody_sound": "Dust choir", "rumble": true },
	"center": { "rhythm": true, "rumble": true, "pedal": true, "gong": true, "pulse": "................" },
	"blue": { "home": 37, "music": "progression", "bar": 3, "sound": "Soft strings", "raise": 1, "bass_raise": 1, "melody_sound": "Soft lead", "melody_db": 1.0 },
	"time": { "home": 33, "music": "progression", "pedal": true, "rhythm": true, "after": 32.0, "echo": 0.4, "rhythm_db": -4.0,
			"sound": "Deep strings", "melody_sound": "Far lead", "melody_db": -7.0, "stretch": 3.0,
			"shaker": "................", "pulse": "x.xx.x.xx.x.x.x.", "raise": 1 },
	"studio": { "sound": "", "melody_sound": "" },    # the app's one place: every voice on the one sound picked on the panel
}
## What set_music() takes.
const MUSIC := ["wandering", "progression", "compositions"]
## What an app or a person is offered. "wandering" (a few bass notes taking turns under a now and then melody note) is
## parked: it still works when asked for, and its code is kept, but nothing offers it and it is not the default.
const MENU := ["progression", "compositions"]
## Compositions music, for "compositions": pieces of music, as MIDI files in the first of MIDI_FOLDERS that has them. Only music
## that is free to use, or that is his own, belongs here. `channels` are the ones of the file that hold the music itself (the others double it in other octaves).
const PIECES := {
	"Composition 1": { "file": "whistle-20261217-180120.mid", "channels": [] },
}
const MIDI_FOLDERS := ["res://midi", "user://midi"]
const COMPOSITION_ID := 9000
const COMPOSITION_LEVEL := { "top": 0.85, "bass": 0.8, "inner": 0.65 }    # how hard each voice is struck, before the file's own touch
const COMPOSITION_PART := { "top": "melody", "bass": "bass", "inner": "chord" }
## Chords are written by name as if the home note were D, and move with it. These are the qualities a name may end in.
const QUALITIES := { "": [0, 4, 7], "m": [0, 3, 7], "dim": [0, 3, 6], "aug": [0, 4, 8], "sus2": [0, 2, 7],
		"sus4": [0, 5, 7], "7": [0, 4, 7, 10], "m7": [0, 3, 7, 10], "maj7": [0, 4, 7, 11] }
const NOTE_NAMES := ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"]
## The shapes a knob can move in.
const WAVES := ["sine", "triangle", "rise", "fall", "square", "random"]
## The settings that belong to the whole drone rather than to one view, saved with the rest.
const SAVED := ["music", "own_home", "pace", "arp_bpm", "drone_sound", "arp_sound", "drone_db", "arp_db", "bell_db",
		"melody", "gliding", "glide_length", "phaser", "phaser_speed", "phaser_strength", "piece", "slow", "voices", "transpose", "piece_in_key"]

## One per thing the app can be looking at. `bass` and `melody` are steps of the mode (0 = home), `bright` is in
## octaves of the Brilliance knob, `room` is added to Reverb Mix, `arp` is how loud the arpeggios are (0 to 1). `phase`
## is the phaser's sweeps a second, `glide` how likely a change of note is to slide, `glide_seconds` how long it takes.
## For the progression: `tempo` in beats a minute, `chord_beats` how long a chord lasts, and `chords`, the modes this
## place drifts between with the chords each draws from at random. The first chord of a list is its home.
## `waves` are knobs that keep moving while this view is up: [synth, knob, shape, how far, seconds for one swing].
const VIEWS := {
	"solar": { "title": "Solar system", "mode": "dorian", "bass": [0, -1, -4], "bass_seconds": 24.0, "gap": 7.0,
			"tempo": 54.0, "chord_beats": 8, "chords": { "dorian": ["Dm", "G", "C"],
					"mixolydian": ["D", "C", "G", "Am"], "ionian": ["D", "G", "A", "Bm"] },
			"melody_from": 14, "melody_to": 23, "bright": 0.0, "room": 0.0, "arp": 0.0,
			"phase": 0.08, "glide": 0.2, "glide_seconds": 0.25,
			"waves": [["drone", "I VCF LPF", "sine", 0.13, 14.0], ["drone", "II VCF LPF", "sine", 0.15, 23.0],
					["drone", "II VCA Level", "sine", 0.25, 19.0], ["drone", "I VCF RES L", "sine", 0.08, 31.0]] },
	"interstellar": { "title": "Interstellar", "mode": "lydian", "bass": [0, 1, -3], "bass_seconds": 30.0, "gap": 10.0,
			"tempo": 50.0, "chord_beats": 8, "chords": { "lydian": ["D", "E", "C#m"], "ionian": ["D", "G", "A", "Bm"] },
			"melody_from": 16, "melody_to": 27, "bright": 0.35, "room": 0.12, "arp": 0.0,
			"phase": 0.05, "glide": 0.3, "glide_seconds": 0.35,
			"waves": [["drone", "I VCF LPF", "sine", 0.13, 26.0], ["drone", "II VCF LPF", "triangle", 0.14, 41.0],
					["drone", "II VCA Level", "sine", 0.25, 33.0], ["drone", "II PWM Depth", "sine", 0.1, 19.0]] },
	"galaxy": { "title": "Galaxy and beyond", "mode": "aeolian", "bass": [0, -2, -4], "bass_seconds": 34.0, "gap": 13.0,
			"tempo": 46.0, "chord_beats": 8, "chords": { "aeolian": ["Dm", "Bb", "Gm", "Am"], "dorian": ["Dm", "G", "C"] },
			"melody_from": 11, "melody_to": 21, "bright": -0.4, "room": 0.2, "arp": 0.0,
			"phase": 0.035, "glide": 0.4, "glide_seconds": 0.45,
			"waves": [["drone", "I VCF LPF", "sine", 0.1, 47.0], ["drone", "II VCF LPF", "sine", 0.12, 71.0],
					["drone", "II VCA Level", "sine", 0.25, 43.0], ["drone", "Drift", "random", 0.25, 11.0],
					["drone", "Delay Mix", "triangle", 0.12, 53.0]] },
	"center": { "title": "Galactic centre", "mode": "phrygian", "bass": [0, -2, 1], "bass_seconds": 20.0, "gap": 12.0,
			"tempo": 76.0, "chord_beats": 16, "chords": { "phrygian": ["Dm", "Eb", "Cm"], "locrian": ["Ddim", "Eb", "Gm", "Cm"] },
			"melody_from": 14, "melody_to": 21, "bright": 0.1, "room": 0.05, "arp": 1.0,
			"phase": 0.14, "glide": 0.1, "glide_seconds": 0.2,
			"waves": [["drone", "I VCF LPF", "sine", 0.12, 11.0], ["drone", "II VCF LPF", "sine", 0.14, 17.0],
					["drone", "I VCF RES L", "sine", 0.07, 13.0], ["drone", "II VCA Level", "sine", 0.2, 13.0],
					["arp", "I VCF LPF", "triangle", 0.15, 13.0], ["arp", "Delay Feedback", "sine", 0.1, 29.0]] },
	# Two drones to go to, not tied to a place in the sky. Chords are written as if home were D, like everywhere.
	"blue": { "title": "Blue memory", "mode": "ionian", "bass": [0, -2, -3], "bass_seconds": 24.0, "gap": 8.0,
			"tempo": 72.0, "chord_beats": 6, "chords": { "ionian": ["D", "G", "Bm", "F#m", "A", "Dsus2", "Dsus4"] },
			"melody_from": 18, "melody_to": 28, "bright": 0.35, "room": 0.2, "arp": 0.0,
			"phase": 0.04, "glide": 0.2, "glide_seconds": 0.25,
			"waves": [["drone", "I VCF LPF", "sine", 0.1, 10.0], ["drone", "II VCF LPF", "sine", 0.12, 23.0],
					["drone", "II VCA Level", "sine", 0.2, 31.0]] },
	"time": { "title": "Time", "mode": "aeolian", "bass": [0, -2, -4], "bass_seconds": 30.0, "gap": 12.0,
			"tempo": 76.0, "chord_beats": 16, "chords": { "aeolian": ["Dm", "Dsus2", "Dsus4"], "ionian": ["D", "Dsus4", "Dsus2"] },
			"melody_from": 21, "melody_to": 28, "bright": 0.2, "room": 0.1, "arp": 0.0,
			"phase": 0.05, "glide": 0.15, "glide_seconds": 0.25,
			"waves": [["drone", "I VCF LPF", "sine", 0.1, 6.3], ["drone", "II VCF LPF", "sine", 0.13, 25.3],
					["drone", "II VCA Level", "sine", 0.2, 50.5]] },
	# The demo app's one place, which is not a place in the sky: whatever music is chosen, on the one sound picked on the
	# panel, with a reverb that comes and goes. The views above belong to the astronomy app.
	"studio": { "title": "Studio", "mode": "aeolian", "bass": [0, -2, -4], "bass_seconds": 30.0, "gap": 12.0,
			"tempo": 60.0, "chord_beats": 8, "chords": { "aeolian": ["Dm", "Bb", "Gm", "Am"], "dorian": ["Dm", "G", "C"] },
			"melody_from": 21, "melody_to": 28, "bright": 0.2, "room": 0.3, "arp": 0.0,
			"phase": 0.04, "glide": 0.15, "glide_seconds": 0.25,
			"waves": [["drone", "I VCF LPF", "sine", 0.1, 17.0], ["drone", "II VCF LPF", "sine", 0.12, 29.0],
					["drone", "Reverb Mix", "sine", 0.15, 37.0]] },
}
const BUS := "Ambient drone"             # the audio bus with the phaser on it
const BASS_ID := 1000
const MELODY_ID := 2000
const ARP_ID := 3000
const BELL_ID := 4000
const CHORD_ID := 5000
const HARMONY_ID := 6000
const RHYTHM_ID := 7000
const RUMBLE_ID := 8000
const GONG_ID := 8500
## The bell's deep room, laid over its sound.
const BELL_ROOM := { "Reverb Mix": 0.6, "Reverb Decay": 0.72 }
## Ready-made sounds that are complete as they are: SPACE is not laid over them.
const WHOLE := ["Bright bell", "Temple bell", "Bright strings", "Sweep pad"]
const ARP_STEP := 0.5                    # in beats
const ARP_SHAPES := [[0, 1, 2, 3, 4, 3, 2, 1], [0, 2, 1, 3, 2, 4, 3, 1], [0, 1, 2, 4, 3, 2, 4, 1]]

@export_group("Music")
@export_enum("progression", "compositions", "wandering") var music := "progression"
@export_group("Compositions music")
## One of PIECES. Changing it starts it again from the beginning.
@export var piece := "Composition 1"
## How many times slower than written. Everything stays in step: notes and gaps are stretched alike.
@export_range(1.0, 8.0) var slow := 4.0
## How many voices sound at once (1 to 4): the top line, then the bass, then up to two inner ones.
@export_range(1, 4) var voices := 2
## Moves the piece up or down by semitones, to fit a key. Added to what "the drone's" key does.
@export_range(-24, 24) var transpose := 0:
	set(value):
		transpose = value
		_key_moved()
## "its own": the piece sounds in the key it was written in. "the drone's": it moves the shortest way to the drone's home
## note, which is `home_note`, keeping its mode.
@export_enum("its own", "the drone's") var piece_in_key := "its own":
	set(value):
		piece_in_key = value
		_key_moved()
@export_group("Key")
## MIDI note of the lowest home note. Every view shares it, so a change of view only moves a few notes. 38 = D2.
@export var home_note := 38
@export_group("Pace")
## Above 1 everything happens sooner.
@export_range(0.25, 4.0) var pace := 1.0
@export var arp_bpm := 76.0
@export_range(0.5, 20.0) var view_change_seconds := 8.0
@export_group("Sound")
@export var drone_sound := DEEP
@export var arp_sound := "Glass harp"
@export var drone_db := -9.0
@export var arp_db := -14.0
@export var melody := true
@export var bell_sound := "Bright bell"
@export var bell_db := -10.0
@export_group("Glide")
## Whether a change of note slides from the old one.
@export_enum("as the view likes", "always", "never") var gliding := 0
## Makes every slide longer or shorter. None is ever under a second.
@export_range(0.5, 10.0) var glide_length := 1.0
@export_group("Phaser")
@export var phaser := true
@export_range(0.25, 4.0) var phaser_speed := 1.0
@export_range(0.1, 0.9) var phaser_strength := 0.45
@export_group("")
## Off in tests, which pull the sound out themselves.
@export var play_out_loud := true

var views: Dictionary = VIEWS.duplicate(true)    # this drone's own copy, so that a mode can be changed
var setups := {}                         # view -> SETUP with PLACES laid over it, then whatever was changed
var view := "solar"
var playing := false
var drone: AudioStream                   # the two synths
var arp: AudioStream
var drone_player: AudioStreamPlayer
var arp_player: AudioStreamPlayer
var bell: AudioStream                    # a third synth: the bell is rung by a modulator that works on a whole synth
var bell_player: AudioStreamPlayer
var bass_note := 0
var melody_note := 0
var chord_name := ""                     # the progression's chord now, "Dm" or "Bb": for a display

var _random := RandomNumberGenerator.new()
var _knob := {}                          # knob name -> its number
var own_home := 38                       # the key picked for every view that has none of its own
var _phrase := []                        # the melody's phrase: [step, beats] a note
var _phrase_at := 0
var _phrase_times := 0                   # chords left before a new one
var _phrase_bar := 0
var _phrase_beats := 0
var _synths := {}                        # part -> its SynthStream
var _players := {}                       # part -> its AudioStreamPlayer
var _base := {}                          # part -> knob name -> where it rests: from the sound, set_knob() or glide_knob()
var _glide := {}                         # part -> knob name -> [where to, how much a second]
var _sway := {}                          # part -> knob name -> [how far, seconds for one swing, shape], asked for by the app
var _wave_time := 0.0                    # the views' waves run on their own clock, which "sweep_speed" hurries
var _harmony := []                       # [note id, note] held over the bass
var _count_harmony := 0
var _pad_sound := "?"                    # what the low notes' own synth is loaded with
var _melody_synth: AudioStream           # where the held melody note is sounding
var _melody_sound := "?"                 # what the melody's own synth is loaded with
var _rumble_id := 0
var _rumble_note := 0
var _rhythm_age := 0.0                   # seconds since this view came up
var _rhythm_in := 0.0                    # how far the rhythm has faded in, 0 to 1
var _step := -1
var _gong_left := 0.0                    # seconds
var _pulse_at := 0
var _waves := {}                         # a view's wave, as written in VIEWS -> how much of it is in, 0 to 1
var _now := { "bright": 0.0, "room": 0.0, "arp": 0.0, "phase": 0.08 }
var _bass_id := 0                        # the held voices, 0 when there is none
var _bass_key := 0                       # ...and the key each was struck with: a slide only bends it
var _melody_id := 0
var _melody_key := 0
var _melody_open := false                # held on, to slide into the next note
var _moved := false                      # the view, mode or key has just changed
var _count_melody := 0
var _slides := {}                        # voice id -> { from, to, at, long, bend, sent }, bends in semitones
var _phaser: AudioEffectPhaser
var _time := 0.0
var _bass_index := -1
var _bass_left := 0.0
var _melody_left := 0.0
var _melody_held := 0.0
var _releases := []                      # [seconds left, note id, synth]
var _count_bell := 0
var _count := 0
var _arp_step := -1
var _arp_shape := 0
var _mode := "dorian"                    # the mode the progression is in
var _chord := ""                         # its chord, as written in `chords`; "" before the first one
var _tones := []                         # that chord's notes, in semitones above home, the root first
var _beats_left := 0.0                   # of this chord
var _since_home := 0
var _mode_left := 0                      # chords until it may drift to another mode
var _pad := []                           # the held chord notes: [note id, key struck, note now]
var _degree := 0                         # where the walking melody is, in steps of the scale
var _direction := 1
var _count_pad := 0
var _piece_notes := {}                   # piece -> its notes, read once
var _piece_keys := {}                    # piece -> its key, found once
var _composition := []                         # the notes being played, split into voices; see midi_file.gd
var _composition_key := []                     # [piece, voices] they were made for
var _composition_clock := 0.0                  # where the piece is, in seconds of the file as written
var _composition_next := 0
var _composition_held := []                    # [clock when it ends, note id, synth]
var _composition_count := 0
var _composition_wait := 0.0                   # seconds of quiet before the piece starts again
var _composition_lead := []                    # the melody note that may still slide on: [note id, note struck, its entry in _composition_held]
var _composition_lead_open := false
var composition_error := ""                    # why there is no music, or ""


func _ready() -> void:
	own_home = home_note
	for place in VIEWS:
		setups[place] = SETUP.duplicate(true)
		setups[place].merge(PLACES.get(place, {}), true)
	_make_bus()
	for part in PARTS:
		_synths[part] = ClassDB.instantiate("SynthStream")
		_base[part] = {}
		_glide[part] = {}
		_sway[part] = {}
	drone = _synths.drone
	arp = _synths.arp
	bell = ClassDB.instantiate("SynthStream")
	for part in PARTS:
		_players[part] = _player(_synths[part])
		if part != "drone" and part != "arp":
			_players[part].bus = "Master"    # the phaser stays off them: it would turn drums and bells to tin
	drone_player = _players.drone
	arp_player = _players.arp
	bell_player = _player(bell)
	for i in drone.get_param_count():
		_knob[drone.get_param_info(i).name] = i
	set_bell_sound(bell_sound)
	set_drone_sound(drone_sound)
	set_arp_sound(arp_sound)
	for part in KIT:
		_load_layer(part, KIT[part])
	_synths.gong.load_preset(GONG)
	_keep("gong")
	_random.randomize()


func _load_layer(part: String, knobs: Dictionary) -> void:
	var synth: AudioStream = _synths[part]
	synth.load_preset(LAYER_FROM)
	for list in [BLANK, knobs]:
		for knob in list:
			synth.set_param(_knob[knob], list[knob])
	_keep(part)


## Remembers where a synth's knobs rest.
func _keep(part: String) -> void:
	_glide[part].clear()
	for knob in _knob:
		_base[part][knob] = _synths[part].get_param(_knob[knob])


## A synth and its player, by the name of its part: for tests and meters.
func layer(part: String) -> Array:
	return [_synths[part], _players[part]]


## One of a view's settings (see SETUP).
func get_setting(key: String, of_view := view):
	return setups[of_view][key]


func set_setting(key: String, value, of_view := view) -> void:
	if not setups.has(of_view) or not SETUP.has(key):
		return
	if key == "sound" and of_view == view and value != setups[view].sound:
		_let_go_low()
		_bass_left = 0.0
		_beats_left = 0.0
	setups[of_view][key] = value
	if of_view != view:
		return
	match key:
		"rhythm":
			_rhythm_age = setups[view].after    # switched on by hand: it starts at once
		"harmony", "pedal":
			_bass_left = minf(_bass_left, 1.0)
		"melody_sound":
			_end_melody()
		"gong":
			_gong_left = 0.0


## Everything that makes this drone what it is, as plain values: what save_settings() writes.
func settings() -> Dictionary:
	var all := { "places": setups.duplicate(true), "knobs": _base.duplicate(true) }
	for key in SAVED:
		all[key] = get(key)
	return all


## Takes what settings() gave, or any part of it. What it does not name stays as it is.
func apply_settings(all: Dictionary) -> void:
	for key in SAVED:
		if all.has(key) and (typeof(all[key]) == typeof(get(key)) or (all[key] is float and get(key) is int)):
			set(key, type_convert(all[key], typeof(get(key))))
	for place in all.get("places", {}):
		if setups.has(place):
			for key in all.places[place]:
				if SETUP.has(key):
					setups[place][key] = type_convert(all.places[place][key], typeof(SETUP[key]))
	for part in all.get("knobs", {}):
		if _base.has(part):
			for knob in all.knobs[part]:
				if _knob.has(knob):
					set_knob(knob, all.knobs[part][knob], part)
	home_note = _home_of(view)
	_move_now()
	_melody_sound = "?"
	_pad_sound = "?"


func save_settings(path: String) -> Error:
	var file := FileAccess.open(path, FileAccess.WRITE)
	if file == null:
		return FileAccess.get_open_error()
	file.store_string(JSON.stringify(settings(), "\t"))
	return OK


## False if there is no such file, or it does not hold drone settings.
func load_settings(path: String) -> bool:
	var all = JSON.parse_string(FileAccess.get_file_as_string(path)) if FileAccess.file_exists(path) else null
	if not all is Dictionary or not all.get("places") is Dictionary:
		return false
	apply_settings(all)
	return true


func _player(stream: AudioStream) -> AudioStreamPlayer:
	var player := AudioStreamPlayer.new()
	player.stream = stream
	player.bus = BUS
	add_child(player)
	return player


## The phaser is Godot's own, on a bus of the drone's, so it sweeps everything the drone and arpeggios play.
func _make_bus() -> void:
	var at := AudioServer.get_bus_index(BUS)
	if at < 0:
		at = AudioServer.bus_count
		AudioServer.add_bus()
		AudioServer.set_bus_name(at, BUS)
		AudioServer.add_bus_effect(at, AudioEffectPhaser.new())
	_phaser = AudioServer.get_bus_effect(at, 0)
	_phaser.range_min_hz = 200.0
	_phaser.range_max_hz = 1800.0
	_phaser.depth = 1.0


func set_drone_sound(sound: String) -> void:
	drone_sound = sound
	_load("drone", drone, sound)


func set_arp_sound(sound: String) -> void:
	arp_sound = sound
	_load("arp", arp, sound)


func set_bell_sound(sound: String) -> void:
	bell_sound = sound
	bell.load_preset(sound)
	for knob in BELL_ROOM:
		bell.set_param(_knob[knob], BELL_ROOM[knob])


func _load(part: String, synth: AudioStream, sound: String) -> void:
	if OWN.has(sound):
		_load_layer(part, OWN[sound])
		return
	var own := sound == DEEP
	synth.load_preset(DEEP_FROM if own else sound)
	var turned: Dictionary = DEEP_KNOBS if own else {} if WHOLE.has(sound) else SPACE.get(part, {})
	for knob in turned:
		synth.set_param(_knob[knob], turned[knob])
	_glide[part].clear()
	for knob in _knob:
		_base[part][knob] = synth.get_param(_knob[knob])


# Every knob of the engine, by its name ("Brilliance", "I VCF LPF", "Delay Feedback"...; the full list is in ENGINE.md).
# Positions are 0 to 1. `part` is "drone" or "arp". These are what an app uses to make the sound follow its data.

func knob_names() -> Array:
	return _knob.keys()


func get_knob(knob: String, part := "drone") -> float:
	return _base[part][knob]


func set_knob(knob: String, position: float, part := "drone") -> void:
	_glide[part].erase(knob)
	_base[part][knob] = clampf(position, 0.0, 1.0)
	_put(part, knob, _time)


## Moves a knob to a new position over some seconds.
func glide_knob(knob: String, position: float, seconds: float, part := "drone") -> void:
	var to := clampf(position, 0.0, 1.0)
	_glide[part][knob] = [to, absf(to - _base[part][knob]) / maxf(seconds, 0.01)]


## Keeps a knob moving either side of where it rests, in one of the WAVES shapes. A depth of 0 stops it.
func sway_knob(knob: String, depth: float, seconds := 40.0, shape := "sine", part := "drone") -> void:
	if depth > 0.0:
		_sway[part][knob] = [depth, maxf(seconds, 0.1), shape]
	else:
		_sway[part].erase(knob)
		_put(part, knob, _time)


## [how far, seconds for one swing, shape]
func get_sway(knob: String, part := "drone") -> Array:
	return _sway[part].get(knob, [0.0, 40.0, "sine"])


## Where a wave of one of the WAVES shapes is at time `t`, from -1 to 1.
static func wave(shape: String, t: float, seconds: float) -> float:
	var turn := fposmod(t / seconds, 1.0)
	match shape:
		"triangle":
			return 1.0 - 4.0 * absf(fposmod(turn + 0.25, 1.0) - 0.5)
		"rise":
			return 2.0 * turn - 1.0
		"fall":
			return 1.0 - 2.0 * turn
		"square":
			return 1.0 if turn < 0.5 else -1.0
		"random":                        # drifts smoothly from one chance value to the next
			var at := floori(t / seconds)
			return lerpf(rand_from_seed(at + 1)[0] / 4294967295.0, rand_from_seed(at + 2)[0] / 4294967295.0, smoothstep(0.0, 1.0, turn)) * 2.0 - 1.0
	return sin(turn * TAU)


## Plays a melody note now rather than when its turn comes: for something the app wants noticed.
func note_now() -> void:
	_melody_left = 0.0


## The same numbers every run, for tests.
func set_seed(number: int) -> void:
	_random.seed = number


func start() -> void:
	if playing:
		return
	playing = true
	_now = { "bright": views[view].bright, "room": views[view].room, "arp": views[view].arp, "phase": views[view].phase }
	_shape_sound(0.0)
	if play_out_loud:
		drone_player.play()
		arp_player.play()
		bell_player.play()
		for part in ["pad", "melody", "gong"]:
			_players[part].play()
	_rhythm_age = 0.0
	_rhythm_in = 0.0
	_step = -1
	_gong_left = 12.0
	_bass_index = -1
	_bass_left = 0.0
	_bass_id = 0
	bass_note = 0
	_melody_left = 6.0 / pace
	_melody_held = 0.0
	_melody_id = 0
	_moved = false
	_slides.clear()
	_arp_step = -1
	_mode = views[view].mode
	_restart_progression()
	_beats_left = 0.0
	_degree = views[view].melody_from + 3
	_composition_key = []


## Lets every note die away. The players keep running so the tails are heard.
func stop() -> void:
	if not playing:
		return
	playing = false
	_stop_composition()
	_release_harmony()
	_stop_rumble()
	_rhythm_in = 0.0
	if _bass_id != 0:
		_low().note_off(_bass_id)
		_bass_id = 0
	_end_melody()
	_release_pad()
	for held in _releases:
		held[2].note_off(held[1])
	_releases.clear()


## "solar", "interstellar", "galaxy" or "center". The mode and the bass change at once, the colour over some seconds.
func set_view(name: String) -> void:
	if not views.has(name) or name == view:
		return
	if setups[name].sound != setups[view].sound:
		_let_go_low()
	var was := _music()
	view = name
	home_note = _home_of(view)
	_bass_index = -1
	_rhythm_age = 0.0
	_mode = views[view].mode
	if _music() != was:
		_release_pad()
		_release_harmony()
		_bass_left = 0.0
		_beats_left = 0.0
	_move_now()
	_stop_composition()
	_composition_key = []    # a piece starts again from its beginning
	if _music() != was:
		_bass_left = 0.0
	mode_changed.emit(playing_mode())    # whatever plays along takes the new place's mode and key


## Changes the mode a view is played in. If that view is up, the music moves over at once.
func set_mode(mode: String, of_view := view) -> void:
	if not MusicState.MODES.has(mode) or not views.has(of_view):
		return
	views[of_view].mode = mode
	if of_view == view:
		_mode = mode
		_move_now()


## The mode being played now: the view's own, or wherever the progression has drifted.
func playing_mode() -> String:
	if _music() == "compositions" and not piece_key().is_empty():
		return piece_key().mode
	return _mode if _music() == "progression" else views[view].mode


## The music of the view that is up.
func _music() -> String:
	return setups[view].music if setups[view].music != "" else music


func _home_of(of_view: String) -> int:
	return setups[of_view].home if setups[of_view].home != 0 else own_home


## "progression" or "compositions" (or the parked "wandering"). What was playing lets go and the other starts at once.
func set_music(name: String) -> void:
	if not MUSIC.has(name) or name == _music():
		return
	if setups[view].music != "":    # this view has its own: change that
		setups[view].music = name
	else:
		music = name
	_stop_composition()
	_composition_key = []
	_release_pad()
	_release_harmony()
	_bass_index = -1
	_mode = views[view].mode
	_move_now()
	_bass_left = 0.0
	_beats_left = 0.0
	mode_changed.emit(playing_mode())


## Changes the key: the lowest home note, as a MIDI number.
func set_home(note: int) -> void:
	if setups[view].home != 0:    # this view has its own key: change that
		setups[view].home = note
	else:
		own_home = note
	home_note = note
	_move_now()


## The bass moves on shortly, sliding there, and the melody starts again, since its notes may not belong any more.
func _move_now() -> void:
	_moved = true
	_bass_left = minf(_bass_left, 1.5)
	_end_melody()
	_melody_left = 5.0 / pace
	_restart_progression()


## The next chord is the home one of the mode, shortly.
func _restart_progression() -> void:
	_chord = ""
	chord_name = ""
	_beats_left = minf(_beats_left, 1.5 * views[view].tempo * pace / 60.0)
	_mode_left = _random.randi_range(4, 7)


func _end_melody() -> void:
	if _melody_id != 0:
		_melody_synth.note_off(_melody_id)
	_melody_id = 0
	_melody_open = false
	_melody_held = 0.0


func _will_glide() -> bool:
	return gliding == 1 or (gliding == 0 and _random.randf() < views[view].glide)


## Slides a held voice to another note. The key stays the one that was struck; only its bend moves, along an S curve.
func _slide(id: int, key: int, note: int, part: String, length := -1.0) -> void:
	var seconds := maxf(0.08, views[view].glide_seconds * glide_length / pace) if length < 0.0 else length
	var from: float = _slides[id].bend if _slides.has(id) else 0.0
	var synth: AudioStream = _melody_synth if part == "melody" else _low()
	_slides[id] = { "from": from, "to": float(note - key), "at": 0.0, "long": seconds, "bend": from, "sent": 0.0, "synth": synth }
	note_glided.emit(key + roundi(from), note, seconds, part)


func _move_slides(delta: float) -> void:
	for id in _slides:
		var slide: Dictionary = _slides[id]
		if slide.at >= slide.long:
			continue
		slide.at = minf(slide.at + delta, slide.long)
		slide.bend = lerpf(slide.from, slide.to, smoothstep(0.0, 1.0, slide.at / slide.long))
		slide.sent += delta
		if slide.sent >= 0.015 or slide.at >= slide.long:    # no faster than the synth can take them in
			slide.synth.set_note_bend(id, slide.bend)
			slide.sent = 0.0


func _process(delta: float) -> void:
	advance(delta)


## Moves the music on by `delta` seconds.
func advance(delta: float) -> void:
	_time += delta
	_wave_time += delta * setups[view].sweep_speed
	var target: Dictionary = views[view]
	for part in _now:
		_now[part] = move_toward(_now[part], target[part], delta * pace / view_change_seconds * (1.0 if part != "room" else 0.2))
	var waves: Array = views[view].waves
	for entry in waves:
		if not _waves.has(entry):
			_waves[entry] = 0.0
	for entry in _waves:
		_waves[entry] = move_toward(_waves[entry], 1.0 if waves.has(entry) else 0.0, delta * pace / view_change_seconds)
	for part in _glide:
		for knob in _glide[part].keys():
			var glide: Array = _glide[part][knob]
			_base[part][knob] = move_toward(_base[part][knob], glide[0], glide[1] * delta)
			if _base[part][knob] == glide[0]:
				_put(part, knob, _time)
				_glide[part].erase(knob)
	_shape_sound(_time)
	for entry in _waves.keys():          # a wave that has faded out has left its knob at rest, and can go
		if _waves[entry] == 0.0 and not waves.has(entry):
			_waves.erase(entry)
	drone_player.volume_db = drone_db
	bell_player.volume_db = bell_db
	var here: Dictionary = setups[view]
	_players.melody.volume_db = here.melody_db
	_players.pad.volume_db = here.pad_db
	_players.rumble.volume_db = here.rumble_db
	_players.gong.volume_db = here.gong_db
	for row in ROWS:
		_players[row].volume_db = here.rhythm_db + linear_to_db(maxf(_rhythm_in, 0.001))
	arp_player.volume_db = arp_db + linear_to_db(maxf(_now.arp, 0.001))
	_phaser.rate_hz = _now.phase * phaser_speed
	_phaser.feedback = phaser_strength
	var bus := AudioServer.get_bus_index(BUS)
	if AudioServer.is_bus_effect_enabled(bus, 0) != phaser:
		AudioServer.set_bus_effect_enabled(bus, 0, phaser)
	for held in _releases.duplicate():    # stopped or not: a bell rung on its own has to be let go too
		held[0] -= delta
		if held[0] <= 0.0:
			held[2].note_off(held[1])
			_releases.erase(held)
	if not playing:
		return

	_move_slides(delta)
	_load_melody()
	_move_rumble()
	_move_rhythm(delta)
	_move_gong(delta)
	if _melody_held > 0.0:
		_melody_held -= delta
		if _melody_held <= 0.0:
			_end_melody()
	var kind := _music()
	if kind != "compositions" and not _composition_held.is_empty():
		_stop_composition()
	if kind == "compositions":
		_move_composition(delta)
	elif kind == "progression":
		var beats: float = delta * views[view].tempo * pace / 60.0
		_beats_left -= beats
		if _beats_left <= 0.0:
			_next_chord()
		_melody_left -= beats
		if _melody_left <= 0.0 and _chord != "":
			_next_step()
	else:
		_bass_left -= delta
		if _bass_left <= 0.0:
			_next_bass()
		_melody_left -= delta
		if _melody_left <= 0.0:
			_next_melody()
	if views[view].arp > 0.0:
		_next_arp()
	else:
		_arp_step = -1


## The slow swaying that keeps a long drone from standing still (waves whose lengths do not line up), the colour of the
## view, and whatever the app has asked knobs to do.
const ALWAYS_MOVING := ["Brilliance", "Reverb Mix", "Auto-Pan Depth", "Auto-Pan Speed"]


func _shape_sound(t: float) -> void:
	for part in _base:
		var moving := {}
		for entry in _waves:
			if entry[0] == part:
				moving[entry[1]] = true
		for knob in _sway[part]:
			moving[knob] = true
		for knob in _glide[part]:
			moving[knob] = true
		if part == "drone":
			for knob in ALWAYS_MOVING:
				moving[knob] = true
		for knob in moving:
			_put(part, knob, t)


func _put(part: String, knob: String, t: float) -> void:
	if not _base[part].has(knob):    # a sound is loaded into this part only when it is first wanted
		return
	var position: float = _base[part][knob]
	if part == "drone":
		match knob:
			"Brilliance":
				position += (_now.bright + 0.2 * sin(t * TAU / 41.0) + 0.1 * sin(t * TAU / 67.0)) / 12.0
			"Reverb Mix":
				position += _now.room
			"Auto-Pan Depth":
				position += 0.2 * sin(t * TAU / 53.0)
			"Auto-Pan Speed":            # the sweeps speed up and slow down by chance, so no two pass alike
				position += 0.12 * wave("random", t, 13.0)
	if _sway[part].has(knob):                # asked for by the app: it takes the place of the view's own wave
		var sway: Array = _sway[part][knob]
		position += sway[0] * wave(sway[2], t, sway[1])
	else:
		for entry in _waves:
			if entry[0] == part and entry[1] == knob:
				position += _waves[entry] * entry[3] * setups[view].sweep_depth * wave(entry[2], _wave_time, entry[4])
	_synths[part].set_param(_knob[knob], clampf(position, 0.0, 1.0))


func _next_bass() -> void:
	var here: Dictionary = views[view]
	_bass_index = (_bass_index + 1) % here.bass.size()
	var degree: int = 0 if setups[view].pedal else here.bass[_bass_index]
	var next := MusicState.degree_to_note(home_note, here.mode, degree)
	_bass_left = here.bass_seconds / pace
	if next != bass_note or _bass_id == 0 or _moved:
		bass_note = next
		_move_bass()
	_voice_bass(here.mode, degree)


## Over the bass, sometimes nothing, sometimes its fifth or octave, sometimes that and the third above: all of them
## notes of the mode.
func _voice_bass(mode: String, degree: int) -> void:
	_release_harmony()
	var chance: float = setups[view].harmony
	var roll := _random.randf()
	if roll >= chance:
		return
	var fifth := MusicState.degree_to_note(home_note, mode, degree + 4)
	var above: Array = [fifth if fifth - bass_note == 7 and _random.randf() < 0.7 else bass_note + 12]
	if roll < chance * 0.4:
		above.append(MusicState.degree_to_note(home_note, mode, degree + 9))    # the third, an octave up
	for note in above:
		_count_harmony += 1
		var id := HARMONY_ID + _count_harmony % 8
		_low().note_on(id, note, 0.45)
		_harmony.append([id, note])
		note_started.emit(note, "harmony")


func _release_harmony() -> void:
	for held in _harmony:
		_releases.append([2.5 / pace, held[0], _low()])
	_harmony.clear()


## Takes the held bass to `bass_note`: by sliding, or by striking a new one while the old one dies away.
func _move_bass() -> void:
	if _bass_id != 0 and gliding != 2 and (_moved or _will_glide()):    # a change of view is always swept into
		_slide(_bass_id, _bass_key, bass_note, "bass")
	else:
		if _bass_id != 0:
			_releases.append([3.5 / pace, _bass_id, _low()])    # the old one lets go a little later, so the two melt
		_count += 1
		_bass_id = BASS_ID + _count % 8
		_bass_key = bass_note
		_slides.erase(_bass_id)
		_low().note_on(_bass_id, bass_note, 0.8)
	_moved = false
	note_started.emit(bass_note, "bass")


## Notes of the current mode that sit well over the bass: never a semitone or a tritone above it, in any octave.
func _fits(note: int) -> bool:
	var above := posmod(note - bass_note, 12)
	return above != 1 and above != 6


func _next_melody() -> void:
	var here: Dictionary = views[view]
	_melody_left = here.gap * _random.randf_range(0.75, 1.35) / pace
	if not melody or bass_note == 0 or _random.randf() < 0.18:    # now and then, silence
		_end_melody()
		return
	var choices: Array[int] = []
	var near: Array[int] = []
	for degree in range(here.melody_from, here.melody_to + 1):
		var note := MusicState.degree_to_note(home_note, here.mode, degree)
		if note != melody_note and _fits(note):
			choices.append(note)
			if absi(note - melody_note) <= 5:
				near.append(note)
	if choices.is_empty():
		_end_melody()
		return
	if not near.is_empty() and _random.randf() < 0.85:    # mostly small steps: that is what makes it a tune
		choices = near
	melody_note = choices[_random.randi() % choices.size()]
	_strike_melody(_melody_left * 0.9)


## Takes the melody to `melody_note`, to be held for `seconds`, or longer if it is going to slide on.
func _strike_melody(seconds: float) -> void:
	if _melody_open and gliding != 2:
		_slide(_melody_id, _melody_key, melody_note, "melody")
	else:
		_end_melody()
		_count_melody += 1
		_melody_id = MELODY_ID + _count_melody % 6    # a few in turn, so a slide does not bend an old note's tail
		_melody_key = melody_note
		_slides.erase(_melody_id)
		_melody_synth = _lead_synth()
		_melody_synth.note_on(_melody_id, melody_note, 0.55)
	_melody_open = _will_glide()
	_melody_held = INF if _melody_open else seconds
	note_started.emit(melody_note, "melody")


# The progression: each chord's root in the bass, its other notes held above, each moving as little as it can to the
# next chord, and a melody that goes up and down the scale one step at a time.

## The chords of a mode: this view's own, or another view's if this one never goes there.
func _chords_in(mode: String) -> Array:
	if views[view].chords.has(mode):
		return views[view].chords[mode]
	for other in views.values():
		if other.chords.has(mode):
			return other.chords[mode]
	return ["Dm", "G", "C"]    # "chromatic" has no chords of its own


## A chord name as [semitones above the home note, the intervals of its quality].
static func read_chord(name: String) -> Array:
	var root: int = { "C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11 }[name[0]]
	var length := 1
	if name.length() > 1 and name[1] in ["#", "b"]:
		root += 1 if name[1] == "#" else -1
		length = 2
	return [posmod(root - 2, 12), QUALITIES[name.substr(length)]]


func _next_chord() -> void:
	var here: Dictionary = views[view]
	var starting := _chord == ""
	_mode_left -= 1
	if _mode_left <= 0 and not starting:    # drift to another of this place's modes, arriving on its home chord
		var others: Array = here.chords.keys().filter(func(m): return m != _mode)
		if not others.is_empty():
			_mode = others[_random.randi() % others.size()]
			starting = true
			mode_changed.emit(_mode)
		_mode_left = _random.randi_range(4, 7)
	var pool := _chords_in(_mode)
	if starting or (_since_home >= 3 and _chord != pool[0]):
		_chord = pool[0]
	else:
		var others := pool.filter(func(c): return c != _chord)
		_chord = others[_random.randi() % others.size()]
	_since_home = 0 if _chord == pool[0] else _since_home + 1
	_beats_left = here.chord_beats
	_melody_left = 0.0    # the melody lands with the chord

	var read := read_chord(_chord)
	var root: int = read[0]
	_tones = read[1].map(func(step): return posmod(root + step, 12))
	chord_name = NOTE_NAMES[posmod(home_note + root, 12)] + _chord.substr(2 if _chord.length() > 1 and _chord[1] in ["#", "b"] else 1)
	bass_note = home_note + (root if root <= 7 else root - 12) + 12 * setups[view].bass_raise
	_move_bass()

	var above: Array = []
	for step in read[1].slice(1):
		above.append(posmod(home_note + root + (0 if step == 6 else step), 12))    # never a tritone over the bass
	while _pad.size() > above.size():
		var gone: Array = _pad.pop_back()
		_releases.append([1.0 / pace, gone[0], _low()])
	var from := []
	for i in above.size():
		from.append(_pad[i][2] if i < _pad.size() else home_note + 14 + 4 * i + 12 * setups[view].raise)
	var notes: Array = _lead(from, above)[1]
	for i in notes.size():
		_move_pad(i, notes[i])
	_moved = false


## Which of the pitches (0 = C) each held note should take, and in which octave, to move the least altogether.
## Returns [semitones moved, the new notes].
func _lead(from: Array, pitches: Array) -> Array:
	var best := [INF, []]
	for pitch in pitches:
		var note := 0
		var low: int = home_note + 10 + 12 * setups[view].raise
		for candidate in range(low, low + 17):
			if candidate % 12 == pitch and (note == 0 or absi(candidate - from[0]) < absi(note - from[0])):
				note = candidate
		var rest := pitches.duplicate()
		rest.erase(pitch)
		var then := _lead(from.slice(1), rest) if not rest.is_empty() else [0, []]
		if absi(note - from[0]) + then[0] < best[0]:
			best = [absi(note - from[0]) + then[0], [note] + then[1]]
	return best


func _move_pad(i: int, note: int) -> void:
	if i < _pad.size() and _pad[i][2] == note:
		return    # a note both chords share is left to ring
	if i < _pad.size() and gliding != 2 and (_moved or _will_glide()):
		_slide(_pad[i][0], _pad[i][1], note, "chord")
		_pad[i][2] = note
	else:
		if i < _pad.size():
			_releases.append([3.5 / pace, _pad[i][0], _low()])
		_count_pad += 1
		var id := CHORD_ID + _count_pad % 12
		_slides.erase(id)
		_low().note_on(id, note, 0.45)
		if i < _pad.size():
			_pad[i] = [id, note, note]
		else:
			_pad.append([id, note, note])
	note_started.emit(note, "chord")


func _release_pad() -> void:
	for held in _pad:
		_low().note_off(held[0])
	_pad.clear()


## The scale under the chord: the mode's, with a step moved to meet any chord note that is not in it.
func _scale() -> Array:
	var steps: Array = MusicState.MODES["dorian" if _mode == "chromatic" else _mode].duplicate()
	for tone in _tones:
		if not steps.has(tone):
			for i in range(1, steps.size()):
				if absi(steps[i] - tone) == 1 and not _tones.has(steps[i]):
					steps[i] = tone
					break
	return steps


func _step_note(steps: Array, degree: int) -> int:
	return home_note + floori(degree / 7.0) * 12 + steps[posmod(degree, 7)]


## The melody's next note. It keeps one short phrase, played again over each new chord, so that the ear knows it: on the
## chord it takes the nearest note of it, then steps along the scale as the phrase says. Now and then the phrase ends
## another way, and after some chords a new one takes its place.
func _next_step() -> void:
	var here: Dictionary = views[view]
	var into: float = here.chord_beats - _beats_left
	var landing := into < 0.5
	if not melody:
		_end_melody()
		_melody_left = minf(2.0, _beats_left)
		return
	if landing:
		_phrase_at = 0
		_phrase_times -= 1
		if _phrase_times <= 0 or _phrase_beats != here.chord_beats or _phrase_bar != setups[view].bar:
			_new_phrase()
	if _phrase_at >= _phrase.size():    # the phrase is over before the chord is: a breath
		_end_melody()
		_melody_left = _beats_left
		return
	var cell: Array = _phrase[_phrase_at]
	_phrase_at += 1
	var move: int = cell[0]
	if _phrase_at == _phrase.size() and _phrase_times % 4 == 1:
		move = -move                     # the same phrase, ending the other way
	var steps := _scale()
	_degree = clampi(_degree, here.melody_from, here.melody_to)
	if _degree >= here.melody_to:
		_direction = -1
	elif _degree <= here.melody_from:
		_direction = 1
	elif landing and _random.randf() < 0.3:
		_direction = -_direction
	if landing:
		for turn in [_direction, 0, -_direction, 2 * _direction, -2 * _direction]:
			if _tones.has(posmod(_step_note(steps, _degree + turn) - home_note, 12)):
				_degree += turn
				break
	else:
		_degree += move * _direction
	var note := _step_note(steps, _degree)
	var beats: float = cell[1] if _fits(note) else minf(cell[1], 1.0)
	_melody_left = minf(beats, _beats_left)
	var seconds: float = _melody_left * 60.0 / (here.tempo * pace) * 0.95
	if note == melody_note and _melody_id != 0:
		_melody_held = INF if _melody_open else seconds
		return
	melody_note = note
	_strike_melody(seconds)


## A phrase as long as a chord: for each note, a step up (1), down (-1) or none (0), and its beats, bar by bar.
func _new_phrase() -> void:
	_phrase = []
	_phrase_bar = setups[view].bar
	_phrase_beats = views[view].chord_beats
	_phrase_times = _random.randi_range(6, 10)
	var shapes: Array = BARS[_phrase_bar]
	var first: Array = shapes[_random.randi() % shapes.size()]
	var stretch: float = setups[view].stretch
	for bar in ceili(_phrase_beats / (_phrase_bar * stretch)):
		var shape: Array = first if bar % 2 == 0 else shapes[_random.randi() % shapes.size()]
		for beats in shape:
			_phrase.append([[1, 1, 1, -1, -1, 0][_random.randi() % 6], beats * stretch])


## Call this when something is selected in the app: one bell strike in a deep room. The bell never rings on its own. With
## no key, it is the bass note (or the home note before there is one); pass a key to give different things their own notes.
## The bell sounds two octaves above the key.
func ring_bell(key := 0) -> void:
	if key == 0:
		key = bass_note if bass_note != 0 else home_note
	_count_bell += 1
	var id := BELL_ID + _count_bell % 8
	if play_out_loud and not bell_player.playing:    # it can be rung before the drone has ever started
		bell_player.play()
	bell.note_on(id, key, 0.8)
	_releases.append([3.0, id, bell])
	note_started.emit(key + 24, "bell")


## The chord on the current bass note, spread upwards from the middle of the keyboard.
func _arp_notes() -> Array[int]:
	if _music() == "progression" and _tones.size() > 2:    # the same spread, of the chord's own notes
		var third: int = posmod(_tones[1] - _tones[0], 12)
		var fifth: int = posmod(_tones[2] - _tones[0], 12)
		if fifth == 6:
			fifth = third
		var low := bass_note + 12
		var spread: Array[int] = [low, low + fifth, low + 12, low + 12 + third, low + 12 + fifth]
		return spread
	var mode: String = views[view].mode
	var root: int = 0 if setups[view].pedal else views[view].bass[maxi(_bass_index, 0)]
	var notes: Array[int] = []
	for degree in [0, 4, 7, 9, 11]:
		var note := MusicState.degree_to_note(home_note, mode, root + 7 + degree)
		notes.append(note if _fits(note) else note - 2)
	return notes


func _next_arp() -> void:
	arp.set_tempo(arp_bpm * pace)
	var step := int(floor(arp.get_beat() / ARP_STEP))
	if step == _arp_step or bass_note == 0:
		return
	_arp_step = step
	var next := step + 1                 # the note asked for now starts on the next step
	if next % 64 == 0:
		_arp_shape = _random.randi() % ARP_SHAPES.size()
	var notes := _arp_notes()
	var first: int = notes[ARP_SHAPES[_arp_shape][next % 8]]
	arp.note_on_beat(ARP_ID + next % 16, first, 0.55 if next % 8 == 0 else 0.4, ARP_STEP, ARP_STEP * 0.8)
	note_started.emit(first, "arp")
	if next % 3 == 0:                    # the second layer: higher, three steps to the note, so the two weave
		@warning_ignore("integer_division")
		var second: int = notes[[4, 2, 3, 1][next / 3 % 4]] + 12
		arp.note_on_beat(ARP_ID + 100 + next % 16, second, 0.3, ARP_STEP, ARP_STEP * 2.0)
		note_started.emit(second, "arp")


# Compositions music: a MIDI file, slowed down and cut to a few voices, played on the same synths as the other music.

## The first MIDI_FOLDERS that has this file, or "".
func _find_midi(file: String) -> String:
	for folder in MIDI_FOLDERS:
		if FileAccess.file_exists(folder.path_join(file)):
			return folder.path_join(file)
	return ""


## Reads the piece and splits it into voices. Sets `composition_error` if there is nothing to play.
## The notes of a piece, read once. Sets `composition_error` and gives [] if there is no file.
func _notes_of(name: String) -> Array:
	if not _piece_notes.has(name):
		var entry = PIECES.get(name)
		var path := _find_midi(entry.file) if entry else ""
		if path == "":
			composition_error = "No MIDI file for %s: put %s in a midi folder" % [name, entry.file if entry else "its file"]
			return []
		_piece_notes[name] = Midi.read(path, entry.channels)
	return _piece_notes[name]


## The key of the piece picked (see Midi.detect_key), or {} if it cannot be read.
func piece_key() -> Dictionary:
	if not _piece_keys.has(piece):
		var notes := _notes_of(piece)
		if notes.is_empty():
			return {}
		_piece_keys[piece] = Midi.detect_key(notes)
	return _piece_keys[piece]


## The note the key being played is on, 0 (C) to 11: the piece's, moved if it follows the drone, or the drone's home note.
func playing_key() -> int:
	var key := piece_key() if _music() == "compositions" else {}
	return posmod(key.tonic + _key_shift(key) + transpose, 12) if not key.is_empty() else posmod(home_note, 12)


## Semitones the piece is moved to be in the drone's key: the shortest way, up or down.
func _key_shift(key: Dictionary) -> int:
	if key.is_empty() or piece_in_key != "the drone's":
		return 0
	var up := posmod(home_note - key.tonic, 12)
	return up if up <= 6 else up - 12


## Whatever plays along (the keys) should hear that the key has moved.
func _key_moved() -> void:
	if playing and _music() == "compositions":
		mode_changed.emit(playing_mode())


func _prepare_composition() -> void:
	_composition_key = [piece, voices]
	_composition = []
	composition_error = ""
	var notes := _notes_of(piece)
	if notes.is_empty():
		return
	_composition = Midi.split(notes, voices)
	if _composition.is_empty():
		composition_error = "%s has no notes to play" % piece


func _move_composition(delta: float) -> void:
	if _composition_key != [piece, voices]:
		var same_piece: bool = not _composition_key.is_empty() and _composition_key[0] == piece
		_stop_composition()
		_prepare_composition()
		if same_piece:    # another number of voices: carry on where it is
			_composition_next = _composition.size()
			for i in _composition.size():
				if _composition[i].start >= _composition_clock:
					_composition_next = i
					break
		else:
			_composition_clock = 0.0
			_composition_next = 0
		_composition_wait = 0.0
		mode_changed.emit(playing_mode())
	if _composition.is_empty():
		return
	if _composition_wait > 0.0:
		_composition_wait -= delta
		if _composition_wait <= 0.0:
			_composition_clock = 0.0
			_composition_next = 0
		return
	_composition_clock += delta * pace / slow
	for held in _composition_held.duplicate():
		if _composition_clock >= held[0]:
			held[2].note_off(held[1])
			_slides.erase(held[1])
			_composition_held.erase(held)
	while _composition_next < _composition.size() and _composition[_composition_next].start <= _composition_clock:
		_strike_composition(_composition[_composition_next])
		_composition_next += 1
	if _composition_next >= _composition.size() and _composition_held.is_empty():
		_composition_wait = 8.0 / pace    # the piece is over: a pause, then again


func _strike_composition(n: Dictionary) -> void:
	var note: int = n.note + transpose + _key_shift(piece_key())
	if note < 0 or note > 127:
		return
	var seconds: float = clampf(n.glide * slow / pace * 0.5, 0.4, 3.0)    # half the time since the last note, slowed
	if n.role == "top" and not _composition_lead.is_empty() and _composition_lead_open and gliding != 2:
		_slide(_composition_lead[0], _composition_lead[1], note, "melody", seconds)    # the held note slides on to this one
		_composition_lead[2][0] = n.end + (0.4 if n.legato else 0.0)
		_composition_lead_open = n.legato
		note_started.emit(note, "melody")
		return
	var synth: AudioStream = _lead_synth() if n.role == "top" else _low()
	_composition_count += 1
	var id := COMPOSITION_ID + _composition_count % 200
	_slides.erase(id)
	synth.note_on(id, note, (0.7 + 0.3 * n.velocity) * COMPOSITION_LEVEL[n.role])
	var held := [n.end + (0.4 if n.legato and gliding != 2 else 0.0), id, synth]    # a note that leads on is held a little longer
	_composition_held.append(held)
	if n.role == "top":
		_melody_synth = synth
		_composition_lead = [id, note, held]
		_composition_lead_open = n.legato
	if n.role == "bass":
		bass_note = note
	note_started.emit(note, COMPOSITION_PART[n.role])


func _stop_composition() -> void:
	for held in _composition_held:
		held[2].note_off(held[1])
		_slides.erase(held[1])
	_composition_held.clear()
	_composition_lead = []
	_composition_lead_open = false


# The added layers.

## The synth the bass and chords are on: the drone's, or one of the view's own, loaded when it is first wanted.
func _low() -> AudioStream:
	var sound: String = setups[view].sound
	if sound == "":
		return drone
	if sound != _pad_sound:
		_pad_sound = sound
		_load("pad", _synths.pad, sound)
	return _synths.pad


## Before the low notes move to another synth: what is held is let go where it sounds.
func _let_go_low() -> void:
	_release_harmony()
	_release_pad()
	if _bass_id != 0:
		_releases.append([1.0, _bass_id, _low()])
		_slides.erase(_bass_id)
		_bass_id = 0

func _lead_synth() -> AudioStream:
	return drone if setups[view].melody_sound == "" else _synths.melody


## Loads the melody's instrument when the view's choice has changed.
func _load_melody() -> void:
	var sound: String = setups[view].melody_sound
	if sound == _melody_sound or sound == "":
		return
	_melody_sound = sound
	_load("melody", _synths.melody, sound)


## A very low note that swells and stays, an octave under the bass.
func _move_rumble() -> void:
	var note := bass_note - 12 if setups[view].rumble and bass_note > 0 else 0
	if note == _rumble_note:
		return
	_stop_rumble()
	if note == 0:
		return
	if play_out_loud and not _players.rumble.playing:
		_players.rumble.play()
	_rumble_note = note
	_rumble_id = RUMBLE_ID + _count % 8
	_synths.rumble.note_on(_rumble_id, note, 0.7)
	note_started.emit(note, "rumble")


func _stop_rumble() -> void:
	if _rumble_note != 0:
		_synths.rumble.note_off(_rumble_id)
	_rumble_note = 0


## The rhythm, on the engine's own beat clock: each sixteenth is asked for one step ahead and placed by the engine to
## the sample, so a slow frame cannot make it stumble. The deep drum's clock leads and the others are set to it.
func _move_rhythm(delta: float) -> void:
	var here: Dictionary = setups[view]
	_rhythm_age += delta
	var wanted := 1.0 if here.rhythm and _rhythm_age >= here.after else 0.0
	_rhythm_in = move_toward(_rhythm_in, wanted, delta * pace / (8.0 if wanted > 0.0 else 3.0))
	if _rhythm_in <= 0.0 and wanted == 0.0:
		_step = -1
		if play_out_loud and not here.rhythm:
			for row in ROWS:
				if _players[row].playing:
					_players[row].stop()
		return
	var tempo: float = here.tempo * pace
	var lead: AudioStream = _synths.deep
	for row in ROWS:
		if play_out_loud and not _players[row].playing:
			_players[row].play()
		_synths[row].set_tempo(tempo)
		if absf(_synths[row].get_beat() - lead.get_beat()) > 0.02:
			_synths[row].set_beat(lead.get_beat())
	var echo := 0.75 * 60.0 / tempo    # three sixteenths
	_synths.pulse.set_param(_knob["Delay Time"], clampf(log(echo / 0.02) / log(200.0), 0.0, 1.0))
	_synths.pulse.set_param(_knob["Delay Mix"], here.echo)
	var step := int(floor(lead.get_beat() * 4.0))
	if step == _step:
		return
	_step = step
	var bar: int = here.bar * 4          # sixteenths in a bar
	stepped.emit(posmod(step, bar))
	var next := posmod(step + 1, bar)
	for row in ROWS:
		var pattern: String = here[row]
		if next >= pattern.length() or pattern[next] != "x":
			continue
		var note := _rhythm_note(row)
		var strong := next % 4 == (2 if row == "shaker" else 0)
		var velocity: float = (0.9 if strong else 0.6) * _random.randf_range(0.93, 1.07)    # no two hits quite alike
		_synths[row].note_on_beat(RHYTHM_ID + next, note, clampf(velocity, 0.0, 1.0), 0.25, 0.2)
		note_started.emit(note, row)


func _rhythm_note(row: String) -> int:
	match row:
		"deep":
			return home_note - 5
		"drum":
			return home_note
		"shaker":
			return home_note + 24
	_pulse_at += 1    # the pulse walks up and down the notes of the scale that sit over the bass
	var mode := playing_mode()
	var steps: Array = MusicState.MODES["dorian" if mode == "chromatic" else mode]
	var degree: int = maxi(0, steps.find(posmod(bass_note - home_note, 12)))
	var shape := [0, 4, 7, 4, 9, 7, 4, 2]
	return MusicState.degree_to_note(home_note + 12, mode, degree + shape[_pulse_at % shape.size()])


func _move_gong(delta: float) -> void:
	var here: Dictionary = setups[view]
	if not here.gong:
		return
	_gong_left -= delta
	if _gong_left <= 0.0:
		strike_gong()
		_gong_left = maxf(1, here.gong_bars) * here.bar * 60.0 / (here.tempo * pace)


## One strike of the great gong, on the home note: by itself every few bars, or whenever the app wants it.
func strike_gong() -> void:
	if play_out_loud and not _players.gong.playing:
		_players.gong.play()
	_count_bell += 1
	var id := GONG_ID + _count_bell % 8
	_synths.gong.note_on(id, home_note, 0.9)
	_releases.append([0.6, id, _synths.gong])
	note_started.emit(home_note, "gong")
