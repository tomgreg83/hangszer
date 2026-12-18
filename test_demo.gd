# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
# GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
extends SceneTree
## Headless check of demo.tscn: presses the computer-keyboard keys and the piano's, and measures the pitch of the sound that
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
	var demo: Node = load("res://demo.tscn").instantiate()
	root.add_child(demo)
	await process_frame
	if not ClassDB.class_exists("SynthStream"):
		print("SKIP  the C++ engine is not compiled on this computer")
		quit(0)
		return
	var piano: Control = demo.piano
	var state: Node = demo.get_node("MusicState")
	var label: Label = demo.get_node("Label")
	var to_hz: Callable = state.get_script().note_to_hz
	demo._synth.load_preset("Pure sine")    # one clean tone, so the pitch can be measured
	var tap := func(k: Key):
		key_event(k, true)
		key_event(k, false)

	var whites := range(piano.lowest, piano.lowest + 25).filter(func(n): return not piano.is_black(n))
	expect("the piano has two octaves, C to C", piano.lowest == 48 and piano.SPAN == 24 and whites.size() == piano.WHITES, str(whites.size()))
	expect("black keys are narrower and shorter, and straddle two white ones", piano.key_rect(49).size.x < piano.key_rect(48).size.x and piano.key_rect(49).size.y < piano.key_rect(48).size.y and piano.key_rect(49).intersects(piano.key_rect(48)) and piano.key_rect(49).intersects(piano.key_rect(50)))
	expect("it starts with all keys free and says so", label.text.begins_with("All keys   -   C3 to C5"), label.text.get_slice("\n", 0))
	expect("the metal is brushed, not a flat tint", demo.Look.streaks().slice(0, 4000) != demo.Look.streaks().slice(1024 * 9, 1024 * 9 + 4000))
	var rough := 0.0
	for i in 4000:
		rough += absf(demo.Look.streaks()[i * 7]) / 4000.0
	expect("...strongly enough to see", rough > 0.2, "%.2f" % rough)

	var silence: Array = await listen()
	expect("silent before any key is pressed", silence[0] < 0.001, str(silence[0]))

	# Keyboard "A" = the leftmost key, C3, 130.81 Hz.
	key_event(KEY_A, true)
	expect("pressing A lights C3", piano.held.has(48), str(piano.held.keys()))
	var heard: Array = await listen()
	expect("pressing A makes sound", heard[0] > 0.01, "level %.3f" % heard[0])
	expect("the sound is C3, 130.81 Hz", absf(heard[1] - to_hz.call(48)) < 1.0, "%.2f Hz" % heard[1])
	key_event(KEY_A, false)
	expect("letting go puts the key out", piano.held.is_empty())
	await create_timer(0.6).timeout
	silence = await listen()
	expect("silent again after letting go", silence[0] < 0.001, str(silence[0]))

	# The row above plays the black keys.
	key_event(KEY_W, true)
	heard = await listen()
	expect("W plays C#3", absf(heard[1] - to_hz.call(49)) < 1.0, "%.2f Hz" % heard[1])
	key_event(KEY_W, false)

	# "4" = D lydian: G (the G key) is left out, G# (the Y key) stays.
	tap.call(KEY_4)
	expect("pressing 4 switches to D lydian", state.mode == "lydian" and label.text.begins_with("D lydian"))
	expect("keys outside the mode are greyed", not piano.allowed.call(55) and piano.allowed.call(56))
	await create_timer(0.6).timeout
	key_event(KEY_G, true)
	silence = await listen()
	expect("...and make no sound", silence[0] < 0.001 and piano.held.is_empty(), str(silence[0]))
	key_event(KEY_G, false)
	key_event(KEY_Y, true)
	heard = await listen()
	expect("the sound is G#3, 207.65 Hz", absf(heard[1] - to_hz.call(56)) < 1.0, "%.2f Hz" % heard[1])
	key_event(KEY_Y, false)
	tap.call(KEY_0)
	expect("0 gives all the keys back", piano.allowed.call(55) and label.text.begins_with("All keys"))

	# Five keys held at once must not overload the output (above 1.0 it would distort).
	await create_timer(0.5).timeout
	for k in [KEY_A, KEY_D, KEY_G, KEY_J, KEY_L]:
		key_event(k, true)
	heard = await listen()
	expect("five notes together stay below full level", heard[0] > 0.05 and heard[0] < 0.9, "level %.3f" % heard[0])
	for k in [KEY_A, KEY_D, KEY_G, KEY_J, KEY_L]:
		key_event(k, false)
	await create_timer(0.5).timeout

	# Z / X move the piano an octave.
	tap.call(KEY_X)
	expect("X goes an octave up and says so", piano.lowest == 60 and label.text.contains("C4 to C6"), label.text.get_slice("\n", 0))
	expect("the shared home note is untouched", state.root_note == 50)
	key_event(KEY_A, true)
	heard = await listen()
	expect("the sound is C4, 261.63 Hz", absf(heard[1] - to_hz.call(60)) < 2.0, "%.2f Hz" % heard[1])
	tap.call(KEY_Z)
	heard = await listen()
	expect("a held note survives an octave change and moves with it", heard[0] > 0.01 and absf(heard[1] - to_hz.call(48)) < 1.0, "%.2f Hz" % heard[1])
	key_event(KEY_A, false)
	for i in 5:
		tap.call(KEY_X)
	expect("it stops two octaves up", piano.lowest == 72)
	for i in 6:
		tap.call(KEY_Z)
	expect("it stops two octaves down", piano.lowest == 24 and label.text.contains("C1 to C3"))
	tap.call(KEY_X)
	tap.call(KEY_X)

	# Window shapes: the piano stays on screen, below the text.
	for shape in [Vector2i(1152, 648), Vector2i(600, 900), Vector2i(1800, 600), Vector2i(500, 400)]:
		root.size = shape
		await process_frame
		var area := root.get_visible_rect()
		var keys: Rect2 = piano.get_global_rect()
		expect("the piano is all on screen in a %d x %d window" % [shape.x, shape.y], area.encloses(keys) and keys.position.y >= label.get_global_rect().position.y + label.get_minimum_size().y and keys.size.y > 100, str(keys))
	expect("there is a full screen button that leaves the keyboard alone", demo.find_child("FullScreen", true, false).focus_mode == Control.FOCUS_NONE)

	expect("there is a Quit button", demo.find_child("Quit", true, false) != null and demo.find_child("Quit", true, false).focus_mode == Control.FOCUS_NONE)

	# The synth and its panel.
	if true:
		root.size = Vector2i(1152, 648)
		await create_timer(0.6).timeout
		var synth: Object = demo._synth
		var panel: PanelContainer = demo._synth_panel
		await process_frame
		var logo: Control = panel.find_child("Logo", true, false)
		expect("GT83 is in the panel's top right corner", logo != null and logo.size.x > 80 and panel.get_global_rect().end.x - logo.get_global_rect().end.x < 20 and logo.get_global_rect().position.y - panel.get_global_rect().position.y < 30)

		var notice: Label = demo.find_child("Notice", true, false)
		expect("the legal notice is on screen, under the panel", notice != null and notice.text.contains("Originally created by Tamas Greguricz") and notice.text.contains("no warranty") and root.get_visible_rect().encloses(notice.get_global_rect()) and notice.get_global_rect().position.y >= panel.get_global_rect().end.y, str(notice.get_global_rect()) if notice else "missing")

		# A key has no hit strength, so it plays at the touch the sounds are made for, not at full force.
		synth.load_preset("Pure sine")
		for knob in ["I Initial Level", "II Initial Level"]:
			synth.set_param(panel._number[knob], 1.0)    # loudness now follows the hit exactly
		key_event(KEY_S, true)
		heard = await listen()
		var by_key: float = heard[0]
		key_event(KEY_S, false)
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

		# Chords need a mode. In D dorian, key S: D F A (50 53 57). In ionian the F becomes F# (54).
		synth.load_preset("Pure sine")
		tap.call(KEY_C)
		expect("without a mode C does nothing and says why", label.text.contains("pick a mode first"))
		tap.call(KEY_2)    # dorian
		tap.call(KEY_C)
		expect("C switches to 3 note chords and says so", label.text.contains("now: 3 notes"))
		key_event(KEY_S, true)
		await expect_notes("one key plays D F A", [50, 53, 57], [54, 60], to_hz)
		expect("...and the piano lights all three", piano.held.keys().size() == 3 and piano.held.has(57))
		tap.call(KEY_1)
		await expect_notes("a held chord follows the mode: D F# A", [50, 54, 57], [53, 60], to_hz)
		tap.call(KEY_C)
		await expect_notes("changing chord size leaves a held chord alone", [50, 54, 57], [61], to_hz)
		key_event(KEY_S, false)
		await create_timer(0.4).timeout
		silence = await listen()
		expect("...and every note of it stops when let go", silence[0] < 0.001, str(silence[0]))
		key_event(KEY_S, true)
		await expect_notes("4 note chords add the seventh: D F# A C#", [50, 54, 57, 61], [53], to_hz)
		key_event(KEY_S, false)
		tap.call(KEY_C)
		expect("C comes back round to single notes", label.text.contains("now: off"))
		tap.call(KEY_2)
		await create_timer(0.4).timeout
		key_event(KEY_S, true)
		await expect_notes("off again: just the one note", [50], [53, 57], to_hz)
		key_event(KEY_S, false)
		await create_timer(0.4).timeout

		synth.load_preset("Sweep brass")
		tap.call(KEY_0)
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
		panel.sounds_dir = "user://test_sounds"    # never your own sounds
		for old in panel.own_sounds():
			panel.delete_sound(old)
		panel.list_sounds()
		var hidden: float = synth.get_param(38)    # detune: no slider on this page, still part of the sound
		expect("a sound saves under its name and shows in the list", panel.save_sound(" My pad ") == "My pad" and panel.own_sounds() == ["My pad"] and panel._presets.text == "My pad" and not panel._delete_button.disabled)
		panel.choose_sound("Flute")
		expect("a ready-made sound cannot be deleted", panel._delete_button.disabled)
		panel.choose_sound("My pad")
		expect("picking your sound brings it back", is_equal_approx(synth.get_param(7), 0.25) and is_equal_approx(panel._sliders[7].value, 0.25) and panel._presets.text == "My pad")
		expect("...including the knobs on other pages", is_equal_approx(synth.get_param(38), hidden))
		synth.set_param(7, 0.6)
		panel.save_sound("MY PAD")
		panel.choose_sound("Flute")
		panel.choose_sound("MY PAD")
		expect("the same name replaces it, whatever the capitals", panel.own_sounds() == ["MY PAD"] and is_equal_approx(synth.get_param(7), 0.6), str(panel.own_sounds()))
		expect("a ready-made name and an empty one are refused", panel.save_sound("wind") == "" and panel.save_sound("  ") == "" and panel.own_sounds().size() == 1)

		# Typing a name must not play the piano.
		key_event(KEY_A, true)
		panel.ask_name()
		expect("opening Save lets a held key go", piano.held.is_empty())
		key_event(KEY_A, false)
		panel._name_field.text = ""
		key_event(KEY_S, true)
		var typed := InputEventKey.new()
		typed.keycode = KEY_S
		typed.physical_keycode = KEY_S
		typed.unicode = "s".unicode_at(0)
		typed.pressed = true
		root.push_input(typed)
		await process_frame
		expect("typing a name plays nothing", piano.held.is_empty() and panel._name_field.text.contains("s"), "'%s' %s" % [panel._name_field.text, str(piano.held.keys())])
		key_event(KEY_S, false)
		panel._name_field.text = "Second"
		panel._check_name("Second")
		panel._name_field.text_submitted.emit("Second")
		await process_frame
		expect("Enter saves it", panel.own_sounds() == ["MY PAD", "Second"] and not panel._name_dialog.visible, str(panel.own_sounds()))
		panel.ask_delete()
		panel._delete_dialog.get_ok_button().pressed.emit()
		expect("Delete removes it and leaves the knobs", panel.own_sounds() == ["MY PAD"] and panel._presets.selected == -1 and is_equal_approx(synth.get_param(7), 0.6))
		panel.delete_sound("MY PAD")
		DirAccess.remove_absolute(ProjectSettings.globalize_path(panel.sounds_dir))
		panel.list_sounds()

		# The mouse and a MIDI keyboard play it too.
		root.size = Vector2i(1152, 648)
		await process_frame

		# Scrolling over a slider turns it, as the Surface Dial's app does: 5 points of 1800 a step, 0.03 units a point.
		var slider: Slider = null
		for found: Slider in panel.find_children("*", "VSlider", true, false):
			if slider == null and found.is_visible_in_tree():
				slider = found
		var over := InputEventMouseMotion.new()
		over.position = slider.get_global_rect().get_center()
		root.push_input(over)
		slider.value = 0.5
		var scroll := InputEventMouseButton.new()
		scroll.position = over.position
		scroll.factor = 0.15
		var turn := func(way: MouseButton, times: int) -> void:
			scroll.button_index = way
			for i in times:
				for down in [true, false]:
					scroll.pressed = down
					root.push_input(scroll)
		turn.call(MOUSE_BUTTON_WHEEL_UP, 36)
		expect("scrolling over a slider turns it", absf(slider.value - 0.6) < 0.0011, str(slider.value))
		slider.value = 0.2
		turn.call(MOUSE_BUTTON_WHEEL_DOWN, 36)
		expect("...from where it is now", absf(slider.value - 0.1) < 0.0011, str(slider.value))
		synth.load_preset("Pure sine")
		var click := InputEventMouseButton.new()
		click.button_index = MOUSE_BUTTON_LEFT
		var low_on := func(note: int) -> Vector2:    # near the front of the key, clear of the black ones
			var area: Rect2 = piano.key_rect(note)
			return piano.global_position + Vector2(area.get_center().x, area.end.y - 8)
		for note in [50, 49]:
			click.position = low_on.call(note)
			click.pressed = true
			root.push_input(click)
			heard = await listen()
			expect("clicking the %s key plays it" % ("white" if note == 50 else "black"), heard[0] > 0.02 and absf(heard[1] - to_hz.call(note)) < 1.0, "%.2f Hz" % heard[1])
			click.pressed = false
			root.push_input(click)
			await create_timer(0.3).timeout
			silence = await listen()
			expect("...and letting the mouse go stops it", silence[0] < 0.001, str(silence[0]))
		tap.call(KEY_2)    # dorian has no C#
		click.position = low_on.call(49)
		click.pressed = true
		root.push_input(click)
		silence = await listen()
		expect("a greyed key cannot be clicked", silence[0] < 0.001, str(silence[0]))
		click.pressed = false
		root.push_input(click)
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
		midi.message = MIDI_MESSAGE_NOTE_ON
		midi.pitch = 49
		midi.velocity = 100
		root.push_input(midi)
		silence = await listen()
		expect("a mode leaves out MIDI notes too", silence[0] < 0.001, str(silence[0]))
		midi.message = MIDI_MESSAGE_NOTE_OFF
		root.push_input(midi)
		tap.call(KEY_0)

		# The drone lives on the same screen.
		var drone: Node = demo._drone
		var button: Button = panel._drone_button
		panel.choose_sound("Harp")
		var mine: float = synth.get_param(panel._number["I VCF LPF"])
		button.pressed.emit()
		await create_timer(3.5).timeout
		heard = await listen()
		expect("\"Play drone\" is heard", drone.playing and heard[0] > 0.02 and button.text == "Stop drone", "level %.3f" % heard[0])
		expect("...in the sound that was picked", panel._presets.text == "Harp" and is_equal_approx(drone.get_knob("I VCF LPF"), mine), panel._presets.text)
		panel.choose_sound("Sweep pad")
		expect("picking another sound changes the drone", is_equal_approx(drone.get_knob("I VCF LPF"), synth.get_param(panel._number["I VCF LPF"])))
		button.pressed.emit()
		expect("stopping leaves the sound alone", not drone.playing and panel._presets.text == "Sweep pad", panel._presets.text)
		panel.show_page("Drone settings")
		button.pressed.emit()
		drone.set_view("galaxy")
		expect("the drone plays in whatever place it is set to", drone.playing and drone.view == "galaxy")
		expect("...and the keys take its mode", state.mode == "aeolian", state.mode)
		tap.call(KEY_4)
		expect("the drone changes mode with the keys", drone.views[drone.view].mode == "lydian")
		panel.show_page("Layer I")
		panel._sliders[7].value = 0.9
		expect("a knob turned while it plays changes the drone too", is_equal_approx(drone.get_knob("I VCF LPF"), 0.9))
		button.pressed.emit()
		tap.call(KEY_0)
		button.pressed.emit()
		expect("with all keys free, the drone limits none", drone.playing and piano.allowed.call(49) and label.text.begins_with("All keys"))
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
		key_event(KEY_S, true)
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
		key_event(KEY_S, false)
		panel._arp_modes[0].pressed.emit()
		await create_timer(0.5).timeout
		key_event(KEY_S, true)
		await expect_notes("...and Off gives one note again", [50], [62], to_hz)
		key_event(KEY_S, false)

		# Every page of the panel, not just the first, must stay under the piano and inside the window.
		root.size = Vector2i(1152, 648)
		drone.set_music("compositions")    # its extra row of controls must fit too
		panel.drone_page.refresh()
		expect("the piece controls are live with compositions music", panel.drone_page._composition_on and panel.drone_page._composition_row.visible)
		var sizes := {}
		for page in panel.PAGES.keys() + panel.DRONE_PAGES:
			panel.show_page(page)
			await process_frame
			await process_frame
			var box := panel.get_global_rect()
			var keys_end := piano.get_global_rect().end.y
			expect("the %s page fits" % page, root.get_visible_rect().encloses(box) and box.position.y > keys_end, "%d x %d from %d, keys end %d" % [box.size.x, box.size.y, box.position.y, keys_end])
			sizes[page] = box.size
		var still := sizes.values().all(func(s): return s.is_equal_approx(sizes.values()[0]))
		expect("the panel is the same size on every page", still, str(sizes))
		drone.set_music("progression")
		panel.drone_page.refresh()
		panel.show_page("Drone settings")
		await process_frame
		await process_frame
		expect("...and whatever the music", panel.get_global_rect().size.is_equal_approx(sizes["Layer I"]), str(panel.get_global_rect().size))

	demo._drone.set_music("progression")
	demo.free()
	await create_timer(0.2).timeout    # let the audio thread drop the synth before quitting
	AudioServer.remove_bus_effect(0, 0)
	print("all passed" if failed == 0 else "%d FAILED" % failed)
	quit(1 if failed else 0)
