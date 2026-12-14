extends SceneTree
## Headless check of demo.tscn: presses the computer-keyboard keys, and measures the pitch of the sound that
## actually reaches Godot's audio output (no speakers needed).
##   perl -e 'alarm 60; exec @ARGV' /Applications/Godot.app/Contents/MacOS/Godot --headless --path . --script test_demo.gd

var failed := 0
var capture := AudioEffectCapture.new()
var last_frames := PackedVector2Array()    # what the latest listen() heard

func expect(name: String, cond: bool, detail: String = "") -> void:
	print(("PASS  " if cond else "FAIL  ") + name + ("   " + detail if detail != "" else ""))
	if not cond:
		failed += 1


func key_event(keycode: Key, pressed: bool) -> void:
	var e := InputEventKey.new()
	e.physical_keycode = keycode
	e.keycode = keycode
	e.pressed = pressed
	root.push_input(e)


## Listens to the output for a moment. Returns [loudest level 0..1, pitch in Hz].
func listen() -> Array:
	await create_timer(0.25).timeout          # let the note fade in
	capture.clear_buffer()
	await create_timer(0.3).timeout
	var frames := capture.get_buffer(capture.get_frames_available())
	last_frames = frames
	var peak := 0.0
	var first := -1
	var last := -1
	var cycles := -1
	for i in range(1, frames.size()):
		var before := frames[i - 1].x + frames[i - 1].y
		var now := frames[i].x + frames[i].y
		peak = maxf(peak, absf(now) / 2.0)
		if before <= 0.0 and now > 0.0:       # the wave crosses zero going up: once per cycle
			if first < 0:
				first = i
			last = i
			cycles += 1
	var hz := cycles * AudioServer.get_mix_rate() / (last - first) if cycles > 0 else 0.0
	return [peak, hz]


## How strong one frequency was in what listen() heard.
func strength(hz: float) -> float:
	var re := 0.0
	var im := 0.0
	var count := last_frames.size()
	for i in count:
		var fade := 0.5 - 0.5 * cos(TAU * i / count)
		var at := TAU * hz * i / AudioServer.get_mix_rate()
		var sample := (last_frames[i].x + last_frames[i].y) * 0.5 * fade
		re += sample * cos(at)
		im += sample * sin(at)
	return 4.0 * sqrt(re * re + im * im) / count


## Which of these notes are sounding, and whether that is exactly `wanted`.
func expect_notes(name: String, wanted: Array, others: Array, to_hz: Callable) -> void:
	await listen()
	var good := true
	var seen := []
	for note in wanted + others:
		var level := strength(to_hz.call(note))
		good = good and ((level > 0.02) == wanted.has(note))
		seen.append("%d: %.3f" % [note, level])
	expect(name, good, ", ".join(seen))


func _init() -> void:
	capture.buffer_length = 0.5
	AudioServer.add_bus_effect(0, capture)
	var demo: Node3D = load("res://demo.tscn").instantiate()
	root.add_child(demo)
	await process_frame
	var inst: Node3D = demo.get_node("Instrument")
	var state: Node = demo.get_node("MusicState")
	var to_hz: Callable = state.get_script().note_to_hz
	demo._use_synth(false)    # first the overtone sound; the synth is checked further down

	expect("the scene has 10 keys", inst._players.size() == 10, str(inst._players.size()))
	expect("the instrument is linked to the music state", inst.state == state)
	expect("it starts in D dorian and says so", demo.get_node("Label").text.begins_with("D dorian"))
	var cam: Camera3D = demo.get_node("Camera3D")
	expect("the camera looks at the keys", (-cam.global_basis.z).dot(-cam.global_position.normalized()) > 0.99)

	var silence: Array = await listen()
	expect("silent before any key is pressed", silence[0] < 0.001, str(silence[0]))

	# Keyboard "A" = key 0 = D3, 146.83 Hz.
	key_event(KEY_A, true)
	expect("pressing A dips the first key", inst.get_child(0).position.y < 0.0)
	var heard: Array = await listen()
	expect("pressing A makes sound", heard[0] > 0.01, "level %.3f" % heard[0])
	expect("the sound is D3, 146.83 Hz", absf(heard[1] - to_hz.call(50)) < 1.0, "%.2f Hz" % heard[1])
	key_event(KEY_A, false)
	expect("letting go raises the key", inst.get_child(0).position.y == 0.0)
	await create_timer(0.6).timeout
	silence = await listen()
	expect("silent again after letting go", silence[0] < 0.001, str(silence[0]))

	# Keyboard "4" = lydian. Then "F" = key 3 = the raised fourth, G#3, 207.65 Hz (dorian has G, 196 Hz).
	key_event(KEY_4, true)
	key_event(KEY_4, false)
	expect("pressing 4 switches to lydian", state.mode == "lydian" and demo.get_node("Label").text.begins_with("D lydian"))
	expect("the keys followed: fourth key is now G# (56)", inst.note_for_key(3) == 56, str(inst.note_for_key(3)))
	key_event(KEY_F, true)
	heard = await listen()
	expect("the sound is G#3, 207.65 Hz", absf(heard[1] - to_hz.call(56)) < 1.0, "%.2f Hz" % heard[1])
	key_event(KEY_F, false)

	# Five keys held at once must not overload the output (above 1.0 it would distort).
	for k in [KEY_A, KEY_D, KEY_G, KEY_J, KEY_L]:
		key_event(k, true)
	heard = await listen()
	expect("five notes together stay below full level", heard[0] > 0.05 and heard[0] < 0.9, "level %.3f" % heard[0])
	for k in [KEY_A, KEY_D, KEY_G, KEY_J, KEY_L]:
		key_event(k, false)
	await create_timer(0.5).timeout

	# Z / X move the keys an octave. The mode is lydian here, the home note D.
	var tap := func(k: Key):
		key_event(k, true)
		key_event(k, false)
	tap.call(KEY_X)
	var text: String = demo.get_node("Label").text
	expect("X goes an octave up and says so", inst.note_for_key(0) == 62 and text.contains("octave 4") and text.contains("D4 to F#5"), text.get_slice("\n", 0))
	expect("the shared home note is untouched", state.root_note == 50)
	key_event(KEY_A, true)
	heard = await listen()
	expect("the sound is D4, 293.66 Hz", absf(heard[1] - to_hz.call(62)) < 2.0, "%.2f Hz" % heard[1])
	tap.call(KEY_Z)
	heard = await listen()
	expect("a held note survives an octave change and moves with it", heard[0] > 0.01 and absf(heard[1] - to_hz.call(50)) < 1.0, "%.2f Hz" % heard[1])
	key_event(KEY_A, false)
	for i in 5:
		tap.call(KEY_X)
	expect("it stops two octaves up", inst.octave_shift == 2)
	key_event(KEY_L, true)
	key_event(KEY_SEMICOLON, true)
	expect("the highest key is still in tune", absf(inst._players[9].pitch_scale * inst.SAMPLE_HZ - to_hz.call(inst.note_for_key(9))) < 0.1)
	key_event(KEY_L, false)
	key_event(KEY_SEMICOLON, false)
	for i in 6:
		tap.call(KEY_Z)
	expect("it stops two octaves down", inst.octave_shift == -2 and demo.get_node("Label").text.contains("octave 1"))

	# Window shapes: every key must stay on screen.
	for shape in [Vector2i(1152, 648), Vector2i(600, 900), Vector2i(1800, 600), Vector2i(500, 400)]:
		root.size = shape
		await process_frame
		var area := root.get_visible_rect()
		var inside := true
		for i in 10:
			for side in [-0.045, 0.045]:
				inside = inside and area.has_point(cam.unproject_position(inst.get_child(i).global_position + Vector3(side, 0, 0)))
		expect("all keys on screen in a %d x %d window" % [shape.x, shape.y], inside, str(area.size))
	expect("there is a full screen button that leaves the keyboard alone", demo.find_child("FullScreen", true, false).focus_mode == Control.FOCUS_NONE)

	# The C++ synth.
	if not ClassDB.class_exists("SynthStream"):
		print("SKIP  the C++ engine is not compiled on this computer")
	else:
		root.size = Vector2i(1152, 648)
		inst.octave_shift = 0
		await create_timer(0.6).timeout
		demo._use_synth(true)
		var synth: Object = demo._synth
		var panel: PanelContainer = demo._synth_panel
		synth.load_preset("Pure sine")
		panel.refresh()
		key_event(KEY_A, true)
		heard = await listen()
		expect("the synth plays the key's note, D3", heard[0] > 0.02 and absf(heard[1] - to_hz.call(50)) < 1.0, "%.2f Hz" % heard[1])
		expect("only the synth sounds, not the old tone too", not inst._players[0].playing)
		tap.call(KEY_X)
		heard = await listen()
		expect("a held note moves up with the octave", absf(heard[1] - to_hz.call(62)) < 2.0, "%.2f Hz" % heard[1])
		key_event(KEY_A, false)
		await create_timer(0.3).timeout
		silence = await listen()
		expect("...and stops when let go (no stuck note)", silence[0] < 0.001, str(silence[0]))
		tap.call(KEY_Z)

		# Chords. D dorian, key A: D F A (50 53 57). In ionian the F becomes F# (54).
		synth.load_preset("Pure sine")
		tap.call(KEY_1)    # leave lydian
		tap.call(KEY_2)    # dorian
		tap.call(KEY_C)
		expect("C switches to 3 note chords and says so", demo.get_node("Label").text.contains("now: 3 notes"))
		key_event(KEY_A, true)
		await expect_notes("one key plays D F A", [50, 53, 57], [54, 60], to_hz)
		tap.call(KEY_1)
		await expect_notes("a held chord follows the mode: D F# A", [50, 54, 57], [53, 60], to_hz)
		tap.call(KEY_C)
		await expect_notes("changing chord size leaves a held chord alone", [50, 54, 57], [61], to_hz)
		key_event(KEY_A, false)
		await create_timer(0.4).timeout
		silence = await listen()
		expect("...and every note of it stops when let go", silence[0] < 0.001, str(silence[0]))
		key_event(KEY_A, true)
		await expect_notes("4 note chords add the seventh: D F# A C#", [50, 54, 57, 61], [53], to_hz)
		key_event(KEY_A, false)
		tap.call(KEY_C)
		expect("C comes back round to single notes", demo.get_node("Label").text.contains("now: off"))
		tap.call(KEY_2)
		await create_timer(0.4).timeout
		key_event(KEY_A, true)
		await expect_notes("off again: just the one note", [50], [53, 57], to_hz)
		key_event(KEY_A, false)
		await create_timer(0.4).timeout

		synth.load_preset("Sweep brass")
		for k in [KEY_A, KEY_D, KEY_G, KEY_J, KEY_L]:
			key_event(k, true)
		await create_timer(0.6).timeout
		heard = await listen()
		expect("a five note chord sounds without clipping", heard[0] > 0.05 and heard[0] < 0.95, "level %.3f" % heard[0])
		demo._use_synth(false)    # switching sound while keys are held
		demo._use_synth(true)
		await create_timer(3.0).timeout
		silence = await listen()
		expect("switching sounds leaves nothing hanging", silence[0] < 0.005, str(silence[0]))
		for k in [KEY_A, KEY_D, KEY_G, KEY_J, KEY_L]:
			key_event(k, false)

		var sliders: Array = panel._sliders
		expect("a slider for every layer 1 knob", sliders.size() == 19 and synth.get_param_count() == 128, str(sliders.size()))
		expect("no control takes the keyboard", sliders.all(func(x): return x.focus_mode == Control.FOCUS_NONE) and panel._presets.focus_mode == Control.FOCUS_NONE)
		sliders[7].value = 0.25
		expect("moving a slider turns the knob", is_equal_approx(synth.get_param(7), 0.25))
		panel.save_path = "user://test_synth_sound.json"
		panel.save()
		var hidden: float = synth.get_param(38)    # detune: no slider yet, still part of the sound
		synth.load_preset("Wind")
		panel.load_saved()
		expect("...including the knobs without sliders", is_equal_approx(synth.get_param(38), hidden))
		expect("Save then Load brings back the sound", is_equal_approx(synth.get_param(7), 0.25) and is_equal_approx(sliders[7].value, 0.25))
		var names: PackedStringArray = synth.get_preset_names()
		panel._presets.select(1)
		panel._on_preset(1)
		panel.save()
		panel._presets.select(3)
		panel._on_preset(3)
		panel.load_saved()
		expect("the preset's name is shown, and saved with the sound", panel._presets.text == names[1], panel._presets.text)
		DirAccess.remove_absolute(ProjectSettings.globalize_path(panel.save_path))

		# Layout: nothing on top of anything else, at the default size and others.
		for shape in [Vector2i(1152, 648), Vector2i(600, 900), Vector2i(1800, 600)]:
			root.size = shape
			await process_frame
			await process_frame
			var area := root.get_visible_rect()
			var slider_box := panel.get_global_rect()
			var label_bottom: float = demo.get_node("Label").get_global_rect().end.y
			var lowest := 0.0
			var highest := area.size.y
			for i in 10:
				for z in [-0.15, 0.15]:
					var at := cam.unproject_position(inst.get_child(i).global_position + Vector3(0, 0, z))
					lowest = maxf(lowest, at.y)
					highest = minf(highest, at.y)
			expect("panel fits, keys are clear of it and of the text, %d x %d" % [shape.x, shape.y], area.encloses(slider_box) and lowest < slider_box.position.y and highest > label_bottom, "text ends %d, keys %d to %d, panel from %d, width %d of %d" % [label_bottom, highest, lowest, slider_box.position.y, slider_box.size.x, area.size.x])

	demo.free()
	await create_timer(0.2).timeout    # let the audio thread drop the synth before quitting
	AudioServer.remove_bus_effect(0, 0)
	print("all passed" if failed == 0 else "%d FAILED" % failed)
	quit(1 if failed else 0)
