# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
# GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
extends SceneTree
## Headless check of midi_file.gd and of the drone playing a MIDI piece. The files in midi/ are used if they are there.
##   perl -e 'alarm 180; exec @ARGV' /Applications/Godot.app/Contents/MacOS/Godot --headless --path . --script test_midi.gd

const Midi := preload("res://midi_file.gd")

var failed := 0


func expect(name: String, cond: bool, detail: String = "") -> void:
	print(("PASS  " if cond else "FAIL  ") + name + ("   " + detail if detail != "" else ""))
	if not cond:
		failed += 1


func variable(n: int) -> PackedByteArray:
	var out := PackedByteArray([n & 0x7F])
	n >>= 7
	while n > 0:
		out.insert(0, (n & 0x7F) | 0x80)
		n >>= 7
	return out


## A format 1 file of one track: each event is [ticks after the one before, bytes].
func file(events: Array) -> PackedByteArray:
	var track := PackedByteArray()
	for e in events:
		track.append_array(variable(e[0]))
		track.append_array(PackedByteArray(e[1]))
	track.append_array(PackedByteArray([0, 0xFF, 0x2F, 0]))
	var out := "MThd".to_ascii_buffer()
	out.append_array(PackedByteArray([0, 0, 0, 6, 0, 1, 0, 1, 0x01, 0xE0]))    # 480 ticks a beat
	out.append_array("MTrk".to_ascii_buffer())
	out.append_array(PackedByteArray([0, 0, track.size() >> 8, track.size() & 0xFF]))
	out.append_array(track)
	return out


func _init() -> void:
	# 120 beats a minute, so a beat is half a second. The second note uses running status (no 0x90 again). At tick 960
	# the tempo halves its beat to a quarter of a second.
	var small := Midi.parse(file([
		[0, [0xFF, 0x51, 3, 0x07, 0xA1, 0x20]],
		[0, [0x90, 36, 100]], [0, [0x90 + 1, 64, 100]], [480, [0x80 + 1, 64, 0]],
		[0, [0x90 + 1, 67, 80]], [480, [0x80, 36, 0]], [0, [0x80 + 1, 67, 0]],
		[0, [0xFF, 0x51, 3, 0x03, 0xD0, 0x90]],
		[0, [0x90, 40, 90]], [480, [0x80, 40, 0]],
	]))
	var times := small.map(func(n): return "%d@%.2f-%.2f" % [n.note, n.start, n.end])
	expect("a file's notes come out with their times", small.size() == 4 and is_equal_approx(small[0].end, 1.0) and is_equal_approx(small[1].end, 0.5) and is_equal_approx(small[2].start, 0.5), str(times))
	expect("...and a change of tempo changes them", is_equal_approx(small[3].start, 1.0) and is_equal_approx(small[3].end, 1.25), str(times))
	expect("...with the touch between 0 and 1", is_equal_approx(small[0].velocity, 100.0 / 127.0))
	expect("only the wanted channels can be asked for", Midi.parse(file([[0, [0x90 + 1, 64, 100]], [480, [0x80 + 1, 64, 0]]]), [0]).is_empty())
	expect("something that is no MIDI file gives nothing", Midi.parse("not a file at all".to_ascii_buffer()).is_empty() and Midi.read("res://no_such.mid").is_empty())

	var chord := Midi.parse(file([
		[0, [0x90, 36, 90]], [0, [0x90, 52, 90]], [0, [0x90, 60, 90]], [0, [0x90, 64, 90]],
		[480, [0x80, 36, 0]], [0, [0x80, 52, 0]], [0, [0x80, 60, 0]], [0, [0x80, 64, 0]],
	]))
	var roles := func(count: int) -> Dictionary:
		var found := {}
		for n in Midi.split(chord, count):
			found[n.note] = n.role
		return found
	expect("one voice keeps the top line only", roles.call(1) == {64: "top"}, str(roles.call(1)))
	expect("two voices: the top and the bass", roles.call(2) == {64: "top", 36: "bass"}, str(roles.call(2)))
	expect("three: and the highest of what is between", roles.call(3) == {64: "top", 36: "bass", 60: "inner"}, str(roles.call(3)))
	expect("four: and the next one down", roles.call(4) == {64: "top", 36: "bass", 60: "inner", 52: "inner"}, str(roles.call(4)))
	var doubled := Midi.parse(file([[0, [0x90, 60, 90]], [0, [0x90 + 1, 60, 90]], [480, [0x80, 60, 0]], [0, [0x80 + 1, 60, 0]]]))
	expect("two instruments on one note make one note", doubled.size() == 2 and Midi.split(doubled, 3).size() == 1)

	var held := func(pairs: Array) -> Array:    # [note, seconds held]
		return pairs.map(func(p): return { "note": p[0], "start": 0.0, "end": p[1] })
	var dorian: Dictionary = Midi.detect_key(held.call([[62, 4.0], [64, 1.0], [65, 2.0], [67, 1.0], [69, 3.0], [71, 1.0], [72, 1.0]]))
	expect("a melody resting on D with B natural is D dorian", dorian.tonic == 2 and dorian.mode == "dorian" and dorian.name == "D dorian", str(dorian))
	var minor: Dictionary = Midi.detect_key(held.call([[69, 4.0], [72, 2.0], [76, 3.0], [71, 1.0], [74, 1.0], [77, 1.0], [67, 1.0]]))
	expect("one resting on A with C and G is A minor", minor.tonic == 9 and minor.name == "A minor" and minor.score > 0.7 and minor.other != "A minor", str(minor))
	var major: Dictionary = Midi.detect_key(held.call([[60, 4.0], [64, 3.0], [67, 3.0], [62, 1.0], [65, 1.0], [69, 1.0], [71, 1.0]]))
	expect("one resting on C with E and G is C major", major.name == "C major", str(major))
	expect("no notes, no key", Midi.detect_key([]).is_empty())

	# A single line, like a whistled melody: the bass and chords are made.
	var line := Midi.parse(file([
		[0, [0x90, 62, 100]], [960, [0x80, 62, 0]], [96, [0x90, 66, 100]], [864, [0x80, 66, 0]],
		[2880, [0x90, 69, 100]], [960, [0x80, 69, 0]], [48, [0x90, 74, 100]], [864, [0x80, 74, 0]],
	]))
	var made: Array = Midi.split(line, 3)
	var tops := made.filter(func(n): return n.role == "top")
	var basses := made.filter(func(n): return n.role == "bass")
	var inners := made.filter(func(n): return n.role == "inner")
	expect("a single line stays the top voice, whole", tops.size() == 4 and tops.map(func(n): return n.note) == [62, 66, 69, 74])
	expect("...a note that leads straight on a step or small leap is marked", tops.map(func(n): return n.legato) == [true, false, true, false], str(tops.map(func(n): return n.legato)))
	expect("...a bass note is made for each phrase, on the root, low", basses.size() == 2 and basses.all(func(n): return n.note >= 36 and n.note < 48 and n.note % 12 == 2), str(basses.map(func(n): return n.note)))
	expect("...with the third and fifth of the chord as inner voices", inners.size() == 4 and inners.map(func(n): return n.note % 12).has(6) and inners.map(func(n): return n.note % 12).has(9), str(inners.map(func(n): return n.note)))
	expect("...one voice gives the tune alone, two add the bass", Midi.split(line, 1).size() == 4 and Midi.split(line, 2).size() == 6)

	# The drone, playing a made-up piece: bass C2, a tune above it, four notes in all, 2 s long as written.
	var drone: Node = load("res://ambient_drone.gd").new()
	drone.play_out_loud = false
	drone.set_process(false)
	root.add_child(drone)
	await process_frame
	if not ClassDB.class_exists("SynthStream"):
		print("SKIP  the C++ engine is not compiled on this computer")
		quit(0)
		return
	var heard := []
	drone.note_started.connect(func(note, part): heard.append([note, part, drone._composition_clock]))
	drone._piece_notes["Test"] = Midi.parse(file([
		[0, [0x90, 36, 100]], [0, [0x90, 72, 100]], [480, [0x80, 72, 0]], [0, [0x90, 76, 100]],
		[480, [0x80, 76, 0]], [0, [0x90, 79, 100]], [480, [0x80, 79, 0]], [0, [0x80, 36, 0]],
	]))
	drone.piece = "Test"
	drone.voices = 2
	drone.slow = 2.0
	drone.start()
	drone.set_music("compositions")
	for i in 20:
		drone.advance(0.1)
	var tune := heard.filter(func(n): return n[1] == "melody").map(func(n): return n[0])
	expect("the drone plays the piece: bass and tune", heard.any(func(n): return n[1] == "bass" and n[0] == 36) and tune == [72, 76, 79], str(heard))
	expect("...slowed: the third tune note, 1 s in as written, comes after 2 s", heard.size() == 4 and absf(heard[3][2] - 1.0) < 0.1, str(heard.map(func(n): return n[2])))
	for i in 50:
		drone.advance(0.1)
	expect("it is over after about 3 seconds, and the notes let go", drone._composition_held.is_empty() and heard.size() == 4, str(drone._composition_held))
	for i in 100:
		drone.advance(0.1)
	expect("after a pause it starts again", heard.size() > 4, str(heard.size()))
	drone.voices = 1
	drone.advance(0.1)
	expect("changing the voices carries on", drone._composition.all(func(n): return n.role == "top"))
	drone.set_music("progression")
	expect("changing the music lets the piece go", drone._composition_held.is_empty())
	drone.piece = "Test"
	drone.voices = 2
	var test_key: Dictionary = drone.piece_key()
	expect("the drone finds the key of a piece", test_key.tonic == 0 and test_key.mode == "ionian", str(test_key))
	var told := []
	drone.mode_changed.connect(func(mode): told.append([mode, drone.playing_key()]))
	drone.set_music("compositions")
	expect("the keys are told the piece's mode and key", told.back() == ["ionian", 0] and drone.playing_mode() == "ionian", str(told))
	heard.clear()
	drone.advance(0.2)
	expect("it plays in its own key", heard.any(func(n): return n[1] == "bass" and n[0] == 36), str(heard))
	drone.piece_in_key = "the drone's"
	expect("moving it to the drone's key tells them again", told.back() == ["ionian", posmod(drone.home_note, 12)], str(told))
	drone.set_music("wandering")
	drone.set_music("compositions")
	heard.clear()
	drone.advance(0.2)
	expect("...and it sounds there: C moves up to D, the home note", heard.any(func(n): return n[1] == "bass" and n[0] == 38), str(heard))
	drone.transpose = -2
	expect("transposing moves the key too", told.back()[1] == 0, str(told.back()))
	drone.transpose = 0
	drone.piece_in_key = "its own"
	drone.set_music("progression")
	expect("other music has the drone's own key and its mode", drone.playing_key() == posmod(drone.home_note, 12) and drone.playing_mode() != "ionian" or drone.views[drone.view].mode == "ionian")
	drone.piece = "Composition 1"
	drone.voices = 3
	drone.set_music("compositions")
	drone.advance(0.1)
	if drone._find_midi(drone.PIECES["Composition 1"].file) != "":
		var real: Dictionary = drone.piece_key()
		print("      the whistle reads as ", real.get("name"), " (", real.get("score"), "), or ", real.get("other"))
		expect("a real piece loads", drone.composition_error == "" and drone._composition.size() > 60, "%d events, %s" % [drone._composition.size(), drone.composition_error])
		var whistled: Array = drone._composition.filter(func(n): return n.role == "top")
		var last: float = whistled.map(func(n): return n.end).max()
		expect("...a single line of 72 notes, 50 seconds long", whistled.size() == 72 and last > 45.0 and last < 60.0, "%d notes, %.1f s" % [whistled.size(), last])
		expect("...with a bass and chords made under it", drone._composition.any(func(n): return n.role == "bass") and drone._composition.any(func(n): return n.role == "inner"))
		expect("...in D", real.get("tonic") == 2, str(real.get("name")))
	else:
		expect("a missing piece says so, and plays nothing", drone.composition_error.contains("midi folder") and drone._composition.is_empty(), drone.composition_error)
	drone.set_music("progression")
	drone._piece_notes["Line"] = line
	drone.piece = "Line"
	drone.voices = 3
	drone.slow = 2.0
	var glides := []
	drone.note_glided.connect(func(from, to, seconds, part): glides.append([from, to, snappedf(seconds, 0.01), part]))
	heard.clear()
	drone.set_music("compositions")
	for i in 140:
		drone.advance(0.1)
	expect("a note that leads on slides to the next instead of striking it", glides.size() == 2 and glides[0][0] == 62 and glides[0][1] == 66 and glides[1][1] == 74 and glides.all(func(g): return g[3] == "melody"), str(glides))
	expect("...the tune, a bass and chords are all heard", heard.filter(func(n): return n[1] == "melody").size() == 4 and heard.any(func(n): return n[1] == "bass") and heard.any(func(n): return n[1] == "chord"), str(heard.map(func(n): return [n[0], n[1]])))
	drone.stop()
	print("all passed" if failed == 0 else "%d FAILED" % failed)
	quit(1 if failed else 0)
