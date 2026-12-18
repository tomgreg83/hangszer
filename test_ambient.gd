# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
# GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
extends SceneTree
## Headless check of ambient_drone.gd: runs each view for a while without speakers, and looks at the notes and the sound.
##   perl -e 'alarm 180; exec @ARGV' /Applications/Godot.app/Contents/MacOS/Godot --headless --path . --script test_ambient.gd

const STEP := 1024                       # sound made between two moves of the music

var failed := 0
var drone: Node
var drone_out: AudioStreamPlayback
var arp_out: AudioStreamPlayback
var bell_out: AudioStreamPlayback
var layers := []                         # [playback, player] of each added layer
var layer_peaks := {}                    # part -> loudest sample, of the last run
var bell_peak := 0.0
var notes := []                          # [note, part, bass note at that moment]
var width := 0.0                         # of the last run: how much differs between left and right
var balances := []                       # ...and which side was louder, every two seconds


func expect(name: String, cond: bool, detail: String = "") -> void:
	print(("PASS  " if cond else "FAIL  ") + name + ("   " + detail if detail != "" else ""))
	if not cond:
		failed += 1


## Runs the music and the two synths side by side. Returns [loudest sample, average loudness of the drone, of the arpeggios].
func run(seconds: float) -> Array:
	var peak := 0.0
	var squares := [0.0, 0.0]
	var count := 0
	var rate := AudioServer.get_mix_rate()
	var middle := 0.0
	var side := 0.0
	var left := 0.0
	var right := 0.0
	var samples := 0
	balances = []
	layer_peaks = {}
	for block in int(seconds * rate / STEP):
		drone.advance(STEP / rate)
		var more := PackedVector2Array()
		more.resize(STEP)
		for entry in layers:
			var sound: PackedVector2Array = entry[0].mix_audio(1.0, STEP)
			var gain := db_to_linear(entry[1].volume_db)
			for i in range(0, STEP, 4):
				more[i] += sound[i] * gain
				layer_peaks[entry[2]] = maxf(layer_peaks.get(entry[2], 0.0), absf(sound[i].x * gain))
		var a: PackedVector2Array = drone_out.mix_audio(1.0, STEP)
		var b: PackedVector2Array = arp_out.mix_audio(1.0, STEP)
		var c: PackedVector2Array = bell_out.mix_audio(1.0, STEP)
		var gain_c := db_to_linear(drone.bell_player.volume_db)
		var gain_a := db_to_linear(drone.drone_player.volume_db)
		var gain_b := db_to_linear(drone.arp_player.volume_db)
		for i in range(0, a.size(), 4):
			var sum := a[i] * gain_a + b[i] * gain_b + c[i] * gain_c + more[i]
			bell_peak = maxf(bell_peak, absf(c[i].x * gain_c))
			peak = maxf(peak, maxf(absf(sum.x), absf(sum.y)))
			middle += pow(sum.x + sum.y, 2)
			side += pow(sum.x - sum.y, 2)
			left += sum.x * sum.x
			right += sum.y * sum.y
			samples += 1
			if samples >= int(2.0 * rate / 4):
				balances.append((sqrt(left) - sqrt(right)) / maxf(sqrt(left) + sqrt(right), 0.000001))
				left = 0.0
				right = 0.0
				samples = 0
			squares[0] += pow(a[i].x * gain_a, 2)
			squares[1] += pow(b[i].x * gain_b, 2)
			count += 1
	width = sqrt(side / maxf(middle, 0.000001))
	return [peak, sqrt(squares[0] / count), sqrt(squares[1] / count)]


func _init() -> void:
	drone = load("res://ambient_drone.gd").new()
	drone.play_out_loud = false
	drone.set_process(false)
	root.add_child(drone)
	await process_frame
	drone.set_process(false)
	drone.set_seed(7)
	drone.note_started.connect(func(note, part): notes.append([note, part, drone.bass_note]))
	drone_out = drone.drone.instantiate_playback()
	arp_out = drone.arp.instantiate_playback()
	bell_out = drone.bell.instantiate_playback()
	bell_out.start(0.0)
	drone_out.start(0.0)
	arp_out.start(0.0)
	for part in drone.PARTS:
		if part != "drone" and part != "arp":
			var pair: Array = drone.layer(part)
			var playback: AudioStreamPlayback = pair[0].instantiate_playback()
			playback.start(0.0)
			layers.append([playback, pair[1], part])
	drone.start()
	drone.set_music("wandering")               # parked, but still there: the sky views are checked in it first

	var music: GDScript = load("res://music_state.gd")
	var sky: Array = drone.VIEWS.keys().filter(func(v): return drone.setups[v].music == "")
	for view in sky:
		drone.set_view(view)
		run(12.0)                        # the change itself
		notes.clear()
		var heard := run(90.0)
		var here: Dictionary = drone.VIEWS[view]
		var bass := notes.filter(func(n): return n[1] == "bass")
		var tune := notes.filter(func(n): return n[1] == "melody")
		var arps := notes.filter(func(n): return n[1] == "arp")
		var rung := notes.filter(func(n): return n[1] == "bell")
		expect("no bell strikes on its own", rung.is_empty(), str(rung.size()))
		var scale: Array = music.MODES[here.mode]
		var wrong := notes.filter(func(n): return not scale.has(posmod(n[0] - drone.home_note, 12)))
		var clashes := notes.filter(func(n): return n[1] != "bass" and posmod(n[0] - n[2], 12) in [1, 6])
		var bass_names := {}
		for n in bass:
			bass_names[n[0]] = true
		print("--- %s (%s): %d bass, %d melody, %d arpeggio notes" % [here.title, here.mode, bass.size(), tune.size(), arps.size()])
		expect("every note belongs to the mode", wrong.is_empty(), str(wrong.slice(0, 3)))
		expect("nothing grates against the bass", clashes.is_empty(), str(clashes.slice(0, 3)))
		if drone.setups[view].pedal:
			expect("the bass stays on the home note", bass_names.keys().all(func(n): return n == drone.home_note), str(bass_names.keys()))
		else:
			expect("the bass moves between two or three low notes", bass_names.size() >= 2 and bass_names.size() <= 3 and bass_names.keys().max() < 48, str(bass_names.keys()))
		expect("a slow melody sits well above it", tune.size() >= 3 and tune.size() <= 20 and tune.all(func(n): return n[0] >= 55), str(tune.size()))
		if here.arp > 0.0:
			var wanted: float = 90.0 * drone.arp_bpm / 60.0 / 0.5 * 4.0 / 3.0
			expect("the arpeggios run on the beat", absf(arps.size() - wanted) < wanted * 0.05, "%d of about %d" % [arps.size(), wanted])
			expect("...and are heard, under the drone", heard[2] > 0.005 and heard[2] < heard[1] * 1.5, "drone %.3f, arpeggios %.3f" % [heard[1], heard[2]])
		else:
			expect("no arpeggios here", arps.is_empty() and heard[2] < 0.003, "%.4f" % heard[2])
		expect("it is wide, and keeps moving from side to side", width > 0.3 and balances.max() - balances.min() > 0.15, "width %.2f, leans %.2f to %.2f" % [width, balances.min(), balances.max()])
		expect("it is heard and does not clip", heard[1] > 0.02 and heard[0] < 1.0, "loudest %.2f, drone %.3f" % [heard[0], heard[1]])

	drone.set_view("solar")
	var synth: AudioStream = drone.drone
	var index: int = drone.knob_names().find("I VCF HPF")
	expect("every knob of the engine can be moved", drone.knob_names().size() == synth.get_param_count() and index >= 0, str(drone.knob_names().size()))
	drone.set_knob("I VCF HPF", 0.2)
	drone.glide_knob("I VCF HPF", 0.8, 4.0)
	run(2.0)
	var halfway: float = synth.get_param(index)
	run(3.0)
	expect("a knob glides where it is sent", absf(halfway - 0.5) < 0.05 and absf(synth.get_param(index) - 0.8) < 0.001, "%.2f then %.2f" % [halfway, synth.get_param(index)])
	drone.sway_knob("I VCF HPF", 0.1, 4.0, "triangle")
	var low := 1.0
	var high := 0.0
	for i in 20:
		run(0.25)
		low = minf(low, synth.get_param(index))
		high = maxf(high, synth.get_param(index))
	drone.sway_knob("I VCF HPF", 0.0)
	var named := []
	for view in drone.VIEWS:
		for entry in drone.VIEWS[view].waves:
			if not drone.knob_names().has(entry[1]) or not drone.WAVES.has(entry[2]):
				named.append(entry)
	expect("each view's waves name real knobs and shapes", named.is_empty(), str(named))
	var out_of_range := []
	for shape in drone.WAVES:
		for i in 200:
			var v: float = drone.wave(shape, i * 0.137, 3.0)
			if absf(v) > 1.0001:
				out_of_range.append([shape, v])
	expect("every wave shape stays between -1 and 1", out_of_range.is_empty(), str(out_of_range.slice(0, 2)))
	var drift: int = drone.knob_names().find("Drift")
	drone.set_view("galaxy")
	run(15.0)
	var seen := {}
	for i in 12:
		run(1.0)
		seen[snappedf(synth.get_param(drift), 0.01)] = true
	expect("a view's own wave moves its knob", seen.size() > 3, str(seen.size()))
	drone.set_view("solar")
	run(15.0)
	expect("...and sways, then rests again", low < 0.72 and high > 0.88 and absf(synth.get_param(index) - 0.8) < 0.001, "%.2f to %.2f" % [low, high])

	drone.set_mode("lydian")
	drone.set_home(41)
	run(6.0)
	notes.clear()
	run(60.0)
	var lydian: Array = music.MODES["lydian"]
	var outside := notes.filter(func(n): return not lydian.has(posmod(n[0] - 41, 12)))
	expect("a new mode and home note are followed", notes.size() >= 4 and outside.is_empty(), "%d notes, %d outside" % [notes.size(), outside.size()])
	expect("...without touching the built-in views", drone.VIEWS["solar"].mode == "dorian" and drone.views["solar"].mode == "lydian")

	var slides := []
	drone.note_glided.connect(func(from, to, seconds, part): slides.append([from, to, seconds, part]))
	drone.gliding = 1
	drone.set_view("interstellar")
	run(100.0)
	var parts := {}
	for s in slides:
		parts[s[3]] = true
	expect("bass and melody glide when asked to", parts.has("bass") and parts.has("melody"), str(slides.size()))
	expect("glides are short slides", slides.all(func(s): return s[2] >= 0.08 and s[2] <= 0.6), str(slides.map(func(s): return snappedf(s[2], 0.01)).slice(0, 4)))
	drone.glide_length = 0.5
	drone.pace = 4.0
	slides.clear()
	run(20.0)
	expect("...even hurried", slides.size() > 0 and slides.all(func(s): return s[2] >= 0.08))
	drone.pace = 1.0
	drone.glide_length = 1.0
	drone.gliding = 2
	slides.clear()
	run(80.0)
	expect("no glides when turned off", slides.is_empty(), str(slides.size()))
	drone.gliding = 0
	slides.clear()
	notes.clear()
	for view in ["solar", "galaxy", "solar", "galaxy"]:
		drone.set_view(view)
		run(80.0)
	var changes := notes.filter(func(n): return n[1] != "arp").size()
	expect("left to the views, glides come and go", slides.size() > 0 and slides.size() < changes * 0.6, "%d glides in %d changes" % [slides.size(), changes])
	var bus := AudioServer.get_bus_index(drone.BUS)
	var effect: AudioEffectPhaser = AudioServer.get_bus_effect(bus, 0)
	expect("the phaser is on the drone's bus and follows the view", drone.drone_player.bus == drone.BUS and drone.arp_player.bus == drone.BUS and absf(effect.rate_hz - drone.views["galaxy"].phase) < 0.001, "%.3f Hz" % effect.rate_hz)
	drone.phaser = false
	run(0.2)
	expect("...and can be switched off", not AudioServer.is_bus_effect_enabled(bus, 0))
	drone.phaser = true

	notes.clear()
	drone.set_view("interstellar")
	run(200.0)
	expect("...not even in 200 seconds", notes.filter(func(n): return n[1] == "bell").is_empty())
	bell_peak = 0.0
	notes.clear()
	drone.ring_bell()
	run(2.0)
	expect("the app can ring the bell, and it is heard", notes.filter(func(n): return n[1] == "bell").size() == 1 and bell_peak > 0.02, "%.3f" % bell_peak)
	expect("the bell rings in its deep room", is_equal_approx(drone.bell.get_param(drone.knob_names().find("Reverb Mix")), 0.6))
	var missing: Array = drone.WHOLE.filter(func(s): return not Array(drone.drone.get_preset_names()).has(s))
	expect("the new ready-made sounds are built in", missing.is_empty(), str(missing))

	# The progression: chords drawn at random under a melody that walks the scale.
	var chords: GDScript = load("res://ambient_drone.gd")
	var unread := []
	for view in drone.VIEWS:
		for mode in drone.VIEWS[view].chords:
			if not music.MODES.has(mode) or drone.VIEWS[view].chords[mode].any(func(c): return chords.read_chord(c).size() != 2):
				unread.append([view, mode])
	expect("every chord listed can be read", unread.is_empty(), str(unread))

	var seen_chords := {}
	var seen_modes := {}
	var tunes := []                          # [note, semitones above the note before], within a stretch of one view
	var last := [0]
	var bad := []
	var thin := []
	var follow := []
	drone.mode_changed.connect(func(mode): follow.append(mode))
	drone.note_started.connect(func(note, part):
		if part == "melody":
			if last[0] != 0:
				tunes.append(absi(note - last[0]))
			last[0] = note)
	drone.set_home(38)
	drone.set_view("solar")
	drone.set_mode("dorian")
	drone.set_music("progression")
	var started := notes.size()
	run(0.5)
	expect("picking the progression is heard at once", notes.slice(started).any(func(n): return n[1] == "bass") and drone.chord_name == "Dm", drone.chord_name)
	for view in drone.VIEWS:
		if drone.setups[view].music == "compositions":    # a piece of music, not chords drawn at random
			continue
		drone.set_view(view)
		last[0] = 0                          # a leap from the last place's melody is no leap
		run(4.0)
		last[0] = 0
		for i in 150:
			var heard := run(2.0)
			seen_chords["%s %s" % [view, drone.chord_name]] = true
			seen_modes[drone.playing_mode()] = true
			if drone._pad.size() < 2:
				thin.append([view, drone.chord_name])
			if heard[0] >= 1.0:
				bad.append([view, heard[0]])
	var per_view := {}
	for entry in seen_chords:
		per_view[entry.get_slice(" ", 0)] = per_view.get(entry.get_slice(" ", 0), 0) + 1
	expect("each view draws on several chords", per_view.values().all(func(n): return n >= 4), str(per_view))
	expect("...and drifts between all seven modes", seen_modes.size() == 7, str(seen_modes.keys()))
	expect("...telling whatever plays along", follow.size() >= 7, str(follow.size()))
	expect("chord notes are held above the bass", thin.is_empty(), str(thin.slice(0, 3)))
	expect("it does not clip", bad.is_empty(), str(bad.slice(0, 3)))
	var steps := tunes.filter(func(n): return n <= 2).size()
	expect("the melody walks by step", tunes.size() > 100 and steps > tunes.size() * 0.95 and tunes.max() <= 4, "%d of %d, widest %d" % [steps, tunes.size(), tunes.max()])
	drone.set_view("solar")
	drone.set_home(41)
	run(20.0)
	expect("chords move with the home note", drone.chord_name.substr(0, 1) not in ["D"] and drone.chord_name != "", drone.chord_name)
	drone.set_home(38)
	drone.set_music("wandering")
	run(20.0)
	expect("wandering lets the chords go", drone._pad.is_empty() and drone.chord_name == "")

	# The added layers, and the two drones to go to.
	drone.set_music("wandering")
	drone.set_view("solar")
	run(10.0)
	notes.clear()
	run(120.0)
	expect("the melody has an instrument of its own", layer_peaks.get("melody", 0.0) > 0.005, "%.3f" % layer_peaks.get("melody", 0.0))
	expect("the bass is sometimes more than one note", notes.any(func(n): return n[1] == "harmony"))
	drone.set_view("blue")
	var blue_chords := {}
	notes.clear()
	for i in 40:
		run(2.0)
		blue_chords[drone.chord_name] = true
	expect("Blue memory brings its own key and chords", drone.home_note == 37 and blue_chords.size() >= 4 and blue_chords.keys().all(func(c): return c in ["", "C#", "F#", "Bbm", "Fm", "Ab", "C#sus2", "C#sus4"]), str(blue_chords.keys()))
	expect("...with no rhythm", not notes.any(func(n): return n[1] in drone.ROWS))
	drone.set_view("solar")
	run(2.0)
	expect("...and the key goes back after it", drone.home_note == 38 and drone._pad.is_empty())
	var counted := []
	var mark := func(step): counted.append(step)
	drone.stepped.connect(mark)
	drone.set_view("time")
	drone.set_setting("shaker", "..x...x...x...x.")    # Time leaves these two off: on here, so that they are checked
	drone.set_setting("rumble", true)
	notes.clear()
	run(25.0)
	expect("Time starts without its rhythm", not notes.any(func(n): return n[1] in drone.ROWS), str(counted.size()))
	run(20.0)
	notes.clear()
	counted.clear()
	var loudest := run(20.0)
	var hits := notes.filter(func(n): return n[1] == "deep").size()
	var bars: float = 20.0 * 76.0 / 240.0
	var written: int = drone.get_setting("deep").count("x")
	expect("...then the rhythm comes in, in time", absf(hits - bars * written) <= written and absf(counted.size() - bars * 16) < 3, "%d deep hits, %d steps in %.1f bars" % [hits, counted.size(), bars])
	for row in drone.ROWS:
		expect("the " + row + " is heard", layer_peaks.get(row, 0.0) > 0.01, "%.3f" % layer_peaks.get(row, 0.0))
	expect("the rumble sits under it", layer_peaks.get("rumble", 0.0) > 0.01, "%.3f" % layer_peaks.get("rumble", 0.0))
	expect("its low A is held", drone.bass_note == 33, str(drone.bass_note))
	expect("all of it together does not clip", loudest[0] < 1.0, "%.2f" % loudest[0])
	drone.set_setting("rhythm", false)
	run(8.0)
	notes.clear()
	run(5.0)
	expect("the rhythm can be switched off", not notes.any(func(n): return n[1] in drone.ROWS))
	notes.clear()
	drone.strike_gong()
	run(3.0)
	expect("the great gong booms", layer_peaks.get("gong", 0.0) > 0.05, "%.3f" % layer_peaks.get("gong", 0.0))

	var path := "user://test_drone.json"
	drone.set_setting("tempo", 90.0)
	drone.set_setting("deep", "x...x...x...x...")
	drone.set_setting("melody_sound", "Night strings")
	var saved: Error = drone.save_settings(path)
	drone.set_setting("tempo", 60.0)
	drone.set_setting("deep", "................")
	var loaded: bool = drone.load_settings(path)
	expect("settings are saved and come back", saved == OK and loaded and is_equal_approx(drone.get_setting("tempo"), 90.0) and drone.get_setting("deep") == "x...x...x...x..." and drone.get_setting("home") == 33 and typeof(drone.get_setting("gong_bars")) == TYPE_INT)
	expect("...and a missing file changes nothing", not drone.load_settings("user://no_such_drone.json"))
	DirAccess.remove_absolute(path)
	drone.stepped.disconnect(mark)

	drone.stop()
	run(30.0)
	var after := run(3.0)
	expect("after stop it dies away", after[0] < 0.02, "%.4f" % after[0])

	print("all passed" if failed == 0 else "%d FAILED" % failed)
	quit(1 if failed else 0)
