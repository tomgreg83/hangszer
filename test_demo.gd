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
	if not ClassDB.class_exists("SynthStream"):
		print("SKIP  the C++ engine is not compiled on this computer")
		quit(0)
		return
	var inst: Node3D = demo.get_node("Instrument")
	var state: Node = demo.get_node("MusicState")
	var to_hz: Callable = state.get_script().note_to_hz
	demo._synth.load_preset("Pure sine")    # one clean tone, so the pitch can be measured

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

	expect("there is a Quit button", demo.find_child("Quit", true, false) != null and demo.find_child("Quit", true, false).focus_mode == Control.FOCUS_NONE)

	# The synth and its panel.
	if true:
		root.size = Vector2i(1152, 648)
		inst.octave_shift = 0
		await create_timer(0.6).timeout
		var synth: Object = demo._synth
		var panel: PanelContainer = demo._synth_panel
		synth.load_preset("Pure sine")
		panel.refresh()
		key_event(KEY_A, true)
		heard = await listen()
		expect("the synth plays the key's note, D3", heard[0] > 0.02 and absf(heard[1] - to_hz.call(50)) < 1.0, "%.2f Hz" % heard[1])
		expect("the keys make no sound of their own", not inst._players[0].playing)
		tap.call(KEY_X)
		heard = await listen()
		expect("a held note moves up with the octave", absf(heard[1] - to_hz.call(62)) < 2.0, "%.2f Hz" % heard[1])
		key_event(KEY_A, false)
		await create_timer(0.3).timeout
		silence = await listen()
		expect("...and stops when let go (no stuck note)", silence[0] < 0.001, str(silence[0]))
		tap.call(KEY_Z)

		# A key has no hit strength, so it plays at the touch the sounds are made for, not at full force.
		synth.load_preset("Pure sine")
		for knob in ["I Initial Level", "II Initial Level"]:
			synth.set_param(panel._number[knob], 1.0)    # loudness now follows the hit exactly
		key_event(KEY_A, true)
		heard = await listen()
		var by_key: float = heard[0]
		key_event(KEY_A, false)
		await create_timer(0.4).timeout
		var full_hit := InputEventMIDI.new()
		full_hit.message = MIDI_MESSAGE_NOTE_ON
		full_hit.pitch = 50
		full_hit.velocity = 127
		root.push_input(full_hit)
		heard = await listen()
		expect("a computer key hits at three quarters of full force", absf(by_key / heard[0] - 0.75) < 0.03, "%.3f" % (by_key / heard[0]))
		full_hit.message = MIDI_MESSAGE_NOTE_OFF
		root.push_input(full_hit)
		await create_timer(0.4).timeout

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
		for k in [KEY_A, KEY_D, KEY_G, KEY_J, KEY_L]:
			key_event(k, false)
		await create_timer(3.0).timeout
		silence = await listen()
		expect("...and dies away when let go", silence[0] < 0.005, str(silence[0]))

		var shown := {}
		for page in panel.PAGES:
			panel.show_page(page)
			shown.merge(panel._sliders)
		expect("every knob of the engine has a slider, or its place in the arpeggio row", shown.size() + 4 == synth.get_param_count() and synth.get_param_count() == 128, str(shown.size()))
		var takers: Array = panel.find_children("*", "Control", true, false).filter(func(x): return x.focus_mode != Control.FOCUS_NONE and x.get_window() == panel.get_window())    # an open menu may take it
		expect("no control takes the keyboard", takers.is_empty(), str(takers.map(func(x): return x.get_class())))
		panel.show_page("Layer I")
		var sliders: Dictionary = panel._sliders
		sliders[7].value = 0.25
		expect("moving a slider turns the knob", is_equal_approx(synth.get_param(7), 0.25))
		panel.save_path = "user://test_synth_sound.json"
		panel.save()
		var hidden: float = synth.get_param(38)    # detune: no slider yet, still part of the sound
		synth.load_preset("Wind")
		panel.load_saved()
		expect("...including the knobs on other pages", is_equal_approx(synth.get_param(38), hidden))
		expect("Save then Load brings back the sound", is_equal_approx(synth.get_param(7), 0.25) and is_equal_approx(panel._sliders[7].value, 0.25))
		var names: PackedStringArray = synth.get_preset_names()
		panel._presets.select(1)
		panel._on_preset(1)
		panel.save()
		panel._presets.select(3)
		panel._on_preset(3)
		panel.load_saved()
		expect("the preset's name is shown, and saved with the sound", panel._presets.text == names[1], panel._presets.text)
		DirAccess.remove_absolute(ProjectSettings.globalize_path(panel.save_path))

		# The mouse and a MIDI keyboard play it too.
		root.size = Vector2i(1152, 648)
		await process_frame
		synth.load_preset("Pure sine")
		var click := InputEventMouseButton.new()
		click.button_index = MOUSE_BUTTON_LEFT
		click.position = cam.unproject_position(inst.get_child(0).global_position)
		click.pressed = true
		root.push_input(click)
		heard = await listen()
		expect("clicking the first key plays it", heard[0] > 0.02 and absf(heard[1] - to_hz.call(50)) < 1.0, "%.2f Hz" % heard[1])
		click.pressed = false
		root.push_input(click)
		await create_timer(0.3).timeout
		silence = await listen()
		expect("...and letting the mouse go stops it", silence[0] < 0.001, str(silence[0]))
		var midi := InputEventMIDI.new()
		midi.message = MIDI_MESSAGE_NOTE_ON
		midi.pitch = 69
		midi.velocity = 100
		root.push_input(midi)
		heard = await listen()
		expect("a MIDI keyboard plays the note it sends, A4", heard[0] > 0.02 and absf(heard[1] - 440.0) < 2.0, "%.2f Hz" % heard[1])
		midi.message = MIDI_MESSAGE_NOTE_OFF
		midi.velocity = 0
		root.push_input(midi)
		await create_timer(0.3).timeout
		silence = await listen()
		expect("...and stops with the key", silence[0] < 0.001, str(silence[0]))

		# The drone lives on the same screen.
		var drone: Node = demo._drone
		var button: Button = panel._drone_button
		panel.choose_sound("Slow tide")
		var mine: float = synth.get_param(panel._number["I VCF LPF"])
		button.pressed.emit()
		await create_timer(3.5).timeout
		heard = await listen()
		expect("\"Play drone\" is heard", drone.playing and heard[0] > 0.02 and button.text == "Stop drone", "level %.3f" % heard[0])
		expect("...in the sound that was picked", panel._presets.text == "Slow tide" and is_equal_approx(drone.get_knob("I VCF LPF"), mine), panel._presets.text)
		panel.choose_sound("Sweep pad")
		expect("picking another sound changes the drone", is_equal_approx(drone.get_knob("I VCF LPF"), synth.get_param(panel._number["I VCF LPF"])))
		button.pressed.emit()
		expect("stopping leaves the sound alone", not drone.playing and panel._presets.text == "Sweep pad", panel._presets.text)
		panel.show_page("Drone settings")
		panel.drone_page._show_view("galaxy")
		expect("picking a place plays it", drone.playing and drone.view == "galaxy")
		expect("...and the keys take its mode", state.mode == "aeolian", state.mode)
		tap.call(KEY_4)
		expect("the drone changes mode with the keys", drone.views[drone.view].mode == "lydian")
		panel.show_page("Layer I")
		panel._sliders[7].value = 0.9
		expect("a knob turned while it plays changes the drone too", is_equal_approx(drone.get_knob("I VCF LPF"), 0.9))
		button.pressed.emit()
		expect("...and it stays after stopping", not drone.playing and is_equal_approx(synth.get_param(7), 0.9))
		await create_timer(6.0).timeout    # let the tails go
		drone.ring_bell()
		await create_timer(0.3).timeout
		heard = await listen()
		expect("\"Ring the bell\" is heard with the drone stopped", heard[0] > 0.02, "level %.3f" % heard[0])
		await create_timer(9.0).timeout
		expect("...and is let go again", drone._releases.is_empty(), str(drone._releases.size()))

		tap.call(KEY_2)
		synth.load_preset("Pure sine")
		var mode_knob: int = panel._number["Arp Mode"]
		var named := []
		for i in panel._arp_modes.size():
			panel._arp_modes[i].pressed.emit()
			named.append(synth.get_param_text(mode_knob, synth.get_param(mode_knob)))
		expect("each arpeggio pattern button sets its pattern", named == ["Off", "Up", "Down", "Up-Down", "As played", "Random"], str(named))
		panel._arp_rate.item_selected.emit(6)
		panel._arp_octaves.item_selected.emit(2)
		expect("Rate and Octaves turn their knobs", synth.get_param_text(panel._number["Arp Rate"], synth.get_param(panel._number["Arp Rate"])) == "1/16" and is_equal_approx(synth.get_param(panel._number["Arp Octaves"]), 2.0 / 3.0))
		panel._arp_rate.item_selected.emit(4)
		panel._arp_octaves.item_selected.emit(1)
		panel._arp_modes[1].pressed.emit()
		key_event(KEY_A, true)
		var all := PackedVector2Array()    # everything for two seconds: the steps are short
		capture.clear_buffer()
		for i in 20:
			await create_timer(0.1).timeout
			all.append_array(capture.get_buffer(capture.get_frames_available()))
		var low := 0.0
		var high := 0.0
		var slice := int(AudioServer.get_mix_rate() * 0.125)
		for i in all.size() / slice:
			last_frames = all.slice(i * slice, (i + 1) * slice)
			low = maxf(low, strength(to_hz.call(50)))
			high = maxf(high, strength(to_hz.call(62)))
		expect("a pattern arpeggiates a held key", low > 0.01 and high > 0.01, "D3 %.3f, D4 %.3f" % [low, high])
		key_event(KEY_A, false)
		panel._arp_modes[0].pressed.emit()
		await create_timer(0.5).timeout
		key_event(KEY_A, true)
		await expect_notes("...and Off gives one note again", [50], [62], to_hz)
		key_event(KEY_A, false)

		# Every page of the panel, not just the first, must stay under the keys and inside the window.
		root.size = Vector2i(1152, 648)
		for page in panel.PAGES.keys() + ["Drone settings"]:
			panel.show_page(page)
			await process_frame
			await process_frame
			var box := panel.get_global_rect()
			var keys_end := 0.0
			for i in 10:
				keys_end = maxf(keys_end, cam.unproject_position(inst.get_child(i).global_position + Vector3(0, 0, 0.15)).y)
			expect("the %s page fits" % page, root.get_visible_rect().encloses(box) and box.position.y > keys_end, "%d x %d from %d, keys end %d" % [box.size.x, box.size.y, box.position.y, keys_end])

	demo.free()
	await create_timer(0.2).timeout    # let the audio thread drop the synth before quitting
	AudioServer.remove_bus_effect(0, 0)
	print("all passed" if failed == 0 else "%d FAILED" % failed)
	quit(1 if failed else 0)
