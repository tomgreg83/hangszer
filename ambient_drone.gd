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

signal note_started(midi_note: int, part: String)    # "bass", "chord", "melody", "arp" or "bell": for visuals
signal mode_changed(mode: String)    # the progression has moved to another mode, so anything playing along can follow
signal note_glided(from_note: int, to_note: int, seconds: float, part: String)    # a held note starts to slide

const MusicState := preload("music_state.gd")    # beside this file, wherever the two are copied to

## Laid over whichever sound is chosen: each note sweeps left and right on its own, the two layers sit apart, and the
## echoes bounce from side to side.
const SPACE := {
	"drone": { "Pan per note": 1.0, "Pan I/II": 0.45, "Auto-Pan Depth": 0.5, "Delay Mix": 0.3, "Delay Feedback": 0.5, "Delay Ping-Pong": 1.0, "Chorus": 0.6 },
	"arp": { "Pan per note": 1.0, "Auto-Pan Depth": 0.7, "Delay Mix": 0.35, "Delay Ping-Pong": 1.0, "Reverb Mix": 0.45 },
}
## The drone's own sound: a ready-made one with these knobs turned (positions, 0 to 1). The filters are opened, so that
## the slow movement in the overtones is heard even on low notes.
const DEEP := "Deep swell"
const DEEP_FROM := "Slow swell"
const DEEP_KNOBS := {
	"I VCO Saw": 0.9, "I VCO Square": 0.7, "II VCO Saw": 0.7, "II VCO Square": 0.6, "I VCF HPF": 0.0,
	"II VCF HPF": 0.0, "I VCF RES H": 0.0, "II VCF RES H": 0.0, "I VCF LPF": 0.6344, "II VCF LPF": 0.5663,
	"I VCF RES L": 0.72, "II VCF RES L": 0.62, "KBD Follow": 0.25, "I PWM Speed": 0.1348, "I PWM Depth": 0.9,
	"II PWM Speed": 0.2024, "II PWM Depth": 0.9, "Detune CH II": 0.14, "Unison Voices": 0.1429, "Unison Detune": 0.09,
	"LFO Speed": 0.136, "LFO VCF": 0.0833, "Chorus": 0.7, "Chorus Depth": 0.55, "Drift": 0.4, "Bass": 0.45,
	"Pan I/II": 0.35, "Pan per note": 1.0, "Auto-Pan Depth": 0.5, "Reverb Mix": 0.4,
}
## What set_music() takes.
const MUSIC := ["wandering", "progression"]
## Chords are written by name as if the home note were D, and move with it. These are the qualities a name may end in.
const QUALITIES := { "": [0, 4, 7], "m": [0, 3, 7], "dim": [0, 3, 6], "aug": [0, 4, 8], "sus2": [0, 2, 7],
		"sus4": [0, 5, 7], "7": [0, 4, 7, 10], "m7": [0, 3, 7, 10], "maj7": [0, 4, 7, 11] }
const NOTE_NAMES := ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"]
## The shapes a knob can move in.
const WAVES := ["sine", "triangle", "rise", "fall", "square", "random"]

## One per thing the app can be looking at. `bass` and `melody` are steps of the mode (0 = home), `bright` is in
## octaves of the Brilliance knob, `room` is added to Reverb Mix, `arp` is how loud the arpeggios are (0 to 1). `phase`
## is the phaser's sweeps a second, `bells` the seconds between bell strikes
## (0 for none), `glide` how likely a change of note is to slide, `glide_seconds` how long it takes.
## For the progression: `tempo` in beats a minute, `chord_beats` how long a chord lasts, and `chords`, the modes this
## place drifts between with the chords each draws from at random. The first chord of a list is its home.
## `waves` are knobs that keep moving while this view is up: [synth, knob, shape, how far, seconds for one swing].
const VIEWS := {
	"solar": { "title": "Solar system", "mode": "dorian", "bass": [0, -1, -4], "bass_seconds": 24.0, "gap": 7.0,
			"tempo": 54.0, "chord_beats": 8, "chords": { "dorian": ["Dm", "G", "C"],
					"mixolydian": ["D", "C", "G", "Am"], "ionian": ["D", "G", "A", "Bm"] },
			"melody_from": 14, "melody_to": 23, "bright": 0.0, "room": 0.0, "arp": 0.0,
			"phase": 0.08, "glide": 0.4, "glide_seconds": 1.8, "bells": 75.0,
			"waves": [["drone", "I VCF LPF", "sine", 0.13, 14.0], ["drone", "II VCF LPF", "sine", 0.15, 23.0],
					["drone", "II VCA Level", "sine", 0.25, 19.0], ["drone", "I VCF RES L", "sine", 0.08, 31.0]] },
	"interstellar": { "title": "Interstellar", "mode": "lydian", "bass": [0, 1, -3], "bass_seconds": 30.0, "gap": 10.0,
			"tempo": 50.0, "chord_beats": 8, "chords": { "lydian": ["D", "E", "C#m"], "ionian": ["D", "G", "A", "Bm"] },
			"melody_from": 16, "melody_to": 27, "bright": 0.35, "room": 0.12, "arp": 0.0,
			"phase": 0.05, "glide": 0.65, "glide_seconds": 2.6, "bells": 55.0,
			"waves": [["drone", "I VCF LPF", "sine", 0.13, 26.0], ["drone", "II VCF LPF", "triangle", 0.14, 41.0],
					["drone", "II VCA Level", "sine", 0.25, 33.0], ["drone", "II PWM Depth", "sine", 0.1, 19.0]] },
	"galaxy": { "title": "Galaxy and beyond", "mode": "aeolian", "bass": [0, -2, -4], "bass_seconds": 34.0, "gap": 13.0,
			"tempo": 46.0, "chord_beats": 8, "chords": { "aeolian": ["Dm", "Bb", "Gm", "Am"], "dorian": ["Dm", "G", "C"] },
			"melody_from": 11, "melody_to": 21, "bright": -0.4, "room": 0.2, "arp": 0.0,
			"phase": 0.035, "glide": 0.85, "glide_seconds": 4.0, "bells": 95.0,
			"waves": [["drone", "I VCF LPF", "sine", 0.1, 47.0], ["drone", "II VCF LPF", "sine", 0.12, 71.0],
					["drone", "II VCA Level", "sine", 0.25, 43.0], ["drone", "Drift", "random", 0.25, 11.0],
					["drone", "Delay Mix", "triangle", 0.12, 53.0]] },
	"center": { "title": "Galactic centre", "mode": "phrygian", "bass": [0, -2, 1], "bass_seconds": 20.0, "gap": 12.0,
			"tempo": 76.0, "chord_beats": 16, "chords": { "phrygian": ["Dm", "Eb", "Cm"], "locrian": ["Ddim", "Eb", "Gm", "Cm"] },
			"melody_from": 14, "melody_to": 21, "bright": 0.1, "room": 0.05, "arp": 1.0,
			"phase": 0.14, "glide": 0.15, "glide_seconds": 1.2, "bells": 0.0,
			"waves": [["drone", "I VCF LPF", "sine", 0.12, 11.0], ["drone", "II VCF LPF", "sine", 0.14, 17.0],
					["drone", "I VCF RES L", "sine", 0.07, 13.0], ["drone", "II VCA Level", "sine", 0.2, 13.0],
					["arp", "I VCF LPF", "triangle", 0.15, 13.0], ["arp", "Delay Feedback", "sine", 0.1, 29.0]] },
}
const BUS := "Ambient drone"             # the audio bus with the phaser on it
const BASS_ID := 1000
const MELODY_ID := 2000
const ARP_ID := 3000
const BELL_ID := 4000
const CHORD_ID := 5000
## The bell's deep room, laid over its sound.
const BELL_ROOM := { "Reverb Mix": 0.6, "Reverb Decay": 0.72 }
## Ready-made sounds that are complete as they are: SPACE is not laid over them.
const WHOLE := ["Bright bell", "Temple bell", "Bright strings", "Sweep pad"]
const ARP_STEP := 0.5                    # in beats
const ARP_SHAPES := [[0, 1, 2, 3, 4, 3, 2, 1], [0, 2, 1, 3, 2, 4, 3, 1], [0, 1, 2, 4, 3, 2, 4, 1]]

@export_group("Music")
@export_enum("wandering", "progression") var music := "wandering"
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
@export var bells := true
@export var bell_sound := "Bright bell"
@export var bell_db := -10.0
@export_group("Glide")
## Whether a change of note slides from the old one.
@export_enum("as the view likes", "always", "never") var gliding := 0
## Makes every slide longer or shorter. None is ever under a second.
@export_range(0.5, 3.0) var glide_length := 1.0
@export_group("Phaser")
@export var phaser := true
@export_range(0.25, 4.0) var phaser_speed := 1.0
@export_range(0.1, 0.9) var phaser_strength := 0.6
@export_group("")
## Off in tests, which pull the sound out themselves.
@export var play_out_loud := true

var views: Dictionary = VIEWS.duplicate(true)    # this drone's own copy, so that a mode can be changed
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
var _base := { "drone": {}, "arp": {} }  # knob name -> where it rests: from the sound, set_knob() or glide_knob()
var _glide := { "drone": {}, "arp": {} } # knob name -> [where to, how much a second]
var _sway := { "drone": {}, "arp": {} }  # knob name -> [how far, seconds for one swing, shape], asked for by the app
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
var _bell_left := 0.0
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


func _ready() -> void:
	drone = ClassDB.instantiate("SynthStream")
	arp = ClassDB.instantiate("SynthStream")
	_make_bus()
	drone_player = _player(drone)
	arp_player = _player(arp)
	bell = ClassDB.instantiate("SynthStream")
	bell_player = _player(bell)
	for i in drone.get_param_count():
		_knob[drone.get_param_info(i).name] = i
	set_bell_sound(bell_sound)
	set_drone_sound(drone_sound)
	set_arp_sound(arp_sound)
	_random.randomize()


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
	var own := sound == DEEP
	synth.load_preset(DEEP_FROM if own else sound)
	var turned: Dictionary = DEEP_KNOBS if own else {} if WHOLE.has(sound) else SPACE[part]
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
	_bass_index = -1
	_bass_left = 0.0
	_bass_id = 0
	bass_note = 0
	_melody_left = 6.0 / pace
	_melody_held = 0.0
	_melody_id = 0
	_bell_left = 9.0 / pace
	_moved = false
	_slides.clear()
	_arp_step = -1
	_mode = views[view].mode
	_restart_progression()
	_beats_left = 0.0
	_degree = views[view].melody_from + 3


## Lets every note die away. The players keep running so the tails are heard.
func stop() -> void:
	if not playing:
		return
	playing = false
	if _bass_id != 0:
		drone.note_off(_bass_id)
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
	view = name
	_bass_index = -1
	_mode = views[view].mode
	_move_now()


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
	return _mode if music == "progression" else views[view].mode


## "wandering" or "progression". What was playing lets go and the other starts at once.
func set_music(name: String) -> void:
	if not MUSIC.has(name) or name == music:
		return
	music = name
	_release_pad()
	_bass_index = -1
	_mode = views[view].mode
	_move_now()
	_bass_left = 0.0
	_beats_left = 0.0
	mode_changed.emit(playing_mode())


## Changes the key: the lowest home note, as a MIDI number.
func set_home(note: int) -> void:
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
		drone.note_off(_melody_id)
	_melody_id = 0
	_melody_open = false
	_melody_held = 0.0


func _will_glide() -> bool:
	return gliding == 1 or (gliding == 0 and _random.randf() < views[view].glide)


## Slides a held voice to another note. The key stays the one that was struck; only its bend moves, along an S curve.
func _slide(id: int, key: int, note: int, part: String) -> void:
	var seconds := maxf(1.0, views[view].glide_seconds * glide_length / pace)
	var from: float = _slides[id].bend if _slides.has(id) else 0.0
	_slides[id] = { "from": from, "to": float(note - key), "at": 0.0, "long": seconds, "bend": from, "sent": 0.0 }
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
			drone.set_note_bend(id, slide.bend)
			slide.sent = 0.0


func _process(delta: float) -> void:
	advance(delta)


## Moves the music on by `delta` seconds.
func advance(delta: float) -> void:
	_time += delta
	var target: Dictionary = views[view]
	for part in _now:
		_now[part] = move_toward(_now[part], target[part], delta * pace / view_change_seconds * (1.0 if part != "room" else 0.2))
	var here: Array = views[view].waves
	for entry in here:
		if not _waves.has(entry):
			_waves[entry] = 0.0
	for entry in _waves:
		_waves[entry] = move_toward(_waves[entry], 1.0 if here.has(entry) else 0.0, delta * pace / view_change_seconds)
	for part in _glide:
		for knob in _glide[part].keys():
			var glide: Array = _glide[part][knob]
			_base[part][knob] = move_toward(_base[part][knob], glide[0], glide[1] * delta)
			if _base[part][knob] == glide[0]:
				_put(part, knob, _time)
				_glide[part].erase(knob)
	_shape_sound(_time)
	for entry in _waves.keys():          # a wave that has faded out has left its knob at rest, and can go
		if _waves[entry] == 0.0 and not here.has(entry):
			_waves.erase(entry)
	drone_player.volume_db = drone_db
	bell_player.volume_db = bell_db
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
	if _melody_held > 0.0:
		_melody_held -= delta
		if _melody_held <= 0.0:
			_end_melody()
	if music == "progression":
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
	if bells and views[view].bells > 0.0:
		_bell_left -= delta
		if _bell_left <= 0.0:
			ring_bell()
			_bell_left = views[view].bells * _random.randf_range(0.6, 1.5) / pace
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
				position += _waves[entry] * entry[3] * wave(entry[2], t, entry[4])
	var synth := drone if part == "drone" else arp
	synth.set_param(_knob[knob], clampf(position, 0.0, 1.0))


func _next_bass() -> void:
	var here: Dictionary = views[view]
	_bass_index = (_bass_index + 1) % here.bass.size()
	bass_note = MusicState.degree_to_note(home_note, here.mode, here.bass[_bass_index])
	_bass_left = here.bass_seconds / pace
	_move_bass()


## Takes the held bass to `bass_note`: by sliding, or by striking a new one while the old one dies away.
func _move_bass() -> void:
	if _bass_id != 0 and gliding != 2 and (_moved or _will_glide()):    # a change of view is always swept into
		_slide(_bass_id, _bass_key, bass_note, "bass")
	else:
		if _bass_id != 0:
			_releases.append([3.5 / pace, _bass_id, drone])    # the old one lets go a little later, so the two melt
		_count += 1
		_bass_id = BASS_ID + _count % 8
		_bass_key = bass_note
		_slides.erase(_bass_id)
		drone.note_on(_bass_id, bass_note, 0.8)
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
		drone.note_on(_melody_id, melody_note, 0.55)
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
	bass_note = home_note + (root if root <= 7 else root - 12)
	_move_bass()

	var above: Array = []
	for step in read[1].slice(1):
		above.append(posmod(home_note + root + (0 if step == 6 else step), 12))    # never a tritone over the bass
	while _pad.size() > above.size():
		var gone: Array = _pad.pop_back()
		_releases.append([1.0 / pace, gone[0], drone])
	var from := []
	for i in above.size():
		from.append(_pad[i][2] if i < _pad.size() else home_note + 14 + 4 * i)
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
		for candidate in range(home_note + 10, home_note + 27):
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
			_releases.append([3.5 / pace, _pad[i][0], drone])
		_count_pad += 1
		var id := CHORD_ID + _count_pad % 12
		_slides.erase(id)
		drone.note_on(id, note, 0.45)
		if i < _pad.size():
			_pad[i] = [id, note, note]
		else:
			_pad.append([id, note, note])
	note_started.emit(note, "chord")


func _release_pad() -> void:
	for held in _pad:
		drone.note_off(held[0])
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


## The melody's next note: on a new chord the nearest note of it, otherwise the next step of the scale.
func _next_step() -> void:
	var here: Dictionary = views[view]
	var into: float = here.chord_beats - _beats_left
	var landing := into < 0.5
	if not melody or (not landing and _random.randf() < 0.1):    # a breath
		_end_melody()
		_melody_left = minf(2.0, _beats_left)
		return
	var steps := _scale()
	_degree = clampi(_degree, here.melody_from, here.melody_to)
	if _degree >= here.melody_to:
		_direction = -1
	elif _degree <= here.melody_from:
		_direction = 1
	elif not landing and _random.randf() < 0.15:
		_direction = -_direction
	if landing:
		for move in [_direction, 0, -_direction, 2 * _direction, -2 * _direction]:
			if _tones.has(posmod(_step_note(steps, _degree + move) - home_note, 12)):
				_degree += move
				break
	else:
		_degree += _direction
	var note := _step_note(steps, _degree)
	var beats := 1.0 if int(roundf(into)) % 2 == 1 or not _fits(note) else 2.0 if _random.randf() < 0.65 else 4.0
	_melody_left = minf(beats, _beats_left)
	var seconds: float = _melody_left * 60.0 / (here.tempo * pace) * 0.95
	if note == melody_note and _melody_id != 0:
		_melody_held = INF if _melody_open else seconds
		return
	melody_note = note
	_strike_melody(seconds)


## Call this when something is selected in the app: one bell strike in a deep room. With no key, one that sits well over
## the bass; pass a key to give different things their own notes.
## The bell sounds two octaves and a fifth above the key.
func ring_bell(key := 0) -> void:
	if key == 0:
		var choices: Array[int] = []
		for degree in range(0, 9):
			var note := MusicState.degree_to_note(home_note, playing_mode(), degree)
			if bass_note == 0 or _fits(note):
				choices.append(note)
		key = choices[_random.randi() % choices.size()]
	_count_bell += 1
	var id := BELL_ID + _count_bell % 8
	if play_out_loud and not bell_player.playing:    # it can be rung before the drone has ever started
		bell_player.play()
	bell.note_on(id, key, 0.8)
	_releases.append([_random.randf_range(1.5, 4.0), id, bell])
	note_started.emit(key + 24, "bell")


## The chord on the current bass note, spread upwards from the middle of the keyboard.
func _arp_notes() -> Array[int]:
	if music == "progression" and _tones.size() > 2:    # the same spread, of the chord's own notes
		var third: int = posmod(_tones[1] - _tones[0], 12)
		var fifth: int = posmod(_tones[2] - _tones[0], 12)
		if fifth == 6:
			fifth = third
		var low := bass_note + 12
		var spread: Array[int] = [low, low + fifth, low + 12, low + 12 + third, low + 12 + fifth]
		return spread
	var mode: String = views[view].mode
	var root: int = views[view].bass[maxi(_bass_index, 0)]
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
