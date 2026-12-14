# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
# GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
extends VBoxContainer
## The drone's page on the synth panel: a test bed for the astronomy app, which will one day do what these controls do.
## Its sound is the one on the panel; "Play drone" at the top starts and stops it. Set `drone` and `state` before adding.

signal wants_drone                       # a place was picked: it should be heard

const NOTE_NAMES := ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
const SHAPES := ["Sine", "Triangle", "Ramp up", "Ramp down", "Square", "Random"]    # in the order of the drone's WAVES

var drone: Node
var state: Node                          # the shared MusicState, so the drone and the keys stay in one key

var _note_now: Button
var _now: Label
var _music: OptionButton
var _chord: Label
var _knob: OptionButton
var _depth: HSlider
var _shape: OptionButton
var _seconds: HSlider
var _moving: Label


func _ready() -> void:
	var top := _row()
	var group := ButtonGroup.new()
	for view_name in drone.views:
		var button := _button(top, drone.views[view_name].title, _show_view.bind(view_name))
		button.toggle_mode = true
		button.button_group = group
		button.button_pressed = view_name == drone.view
	_label(top, "Music")
	_music = _option(top, ["Wandering", "Progression"], drone.MUSIC.find(drone.music), _set_music)
	_note_now = _button(top, "Play a note now", func(): drone.note_now())
	_button(top, "Ring the bell", func(): drone.ring_bell())
	_now = _label(top, "")
	_chord = _label(top, "")
	drone.note_started.connect(_on_note)

	var grid := GridContainer.new()
	grid.columns = 8
	grid.add_theme_constant_override("h_separation", 12)
	add_child(grid)
	_slider(grid, "Speed", 0.5, 2.0, drone.pace, func(v): drone.pace = v)
	_slider(grid, "Drone volume", -30.0, 6.0, drone.drone_db, func(v): drone.drone_db = v)
	_slider(grid, "Arpeggio volume", -30.0, 6.0, drone.arp_db, func(v): drone.arp_db = v)
	_slider(grid, "Bell volume", -30.0, 6.0, drone.bell_db, func(v): drone.bell_db = v)
	_slider(grid, "Glide length", 0.5, 3.0, drone.glide_length, func(v): drone.glide_length = v)
	_slider(grid, "Phaser speed", 0.25, 4.0, drone.phaser_speed, func(v): drone.phaser_speed = v)
	_slider(grid, "Phaser strength", 0.1, 0.9, drone.phaser_strength, func(v): drone.phaser_strength = v)
	_label(grid, "Gliding")
	_option(grid, ["as the view likes", "always", "never"], drone.gliding, func(i): drone.gliding = i)

	var switches := _row()
	_label(switches, "Arpeggio sound (galactic centre)")
	var sounds: Array = Array(drone.arp.get_preset_names())
	_option(switches, sounds, sounds.find(drone.arp_sound), func(i): drone.set_arp_sound(sounds[i]))
	_label(switches, "Home note")
	_option(switches, NOTE_NAMES, posmod(drone.home_note, 12), _set_home)
	_check(switches, "Phaser", drone.phaser, func(on): drone.phaser = on)
	_check(switches, "Melody on top", drone.melody, func(on): drone.melody = on)
	_check(switches, "Bells now and then", drone.bells, func(on): drone.bells = on)

	var moves := _row()
	_label(moves, "Automate knob")
	_knob = _option(moves, drone.knob_names(), 0, func(_i): _show_sway())
	_label(moves, "Depth")
	_depth = _plain_slider(moves, 0.0, 0.4, 0.01)
	_label(moves, "Shape")
	_shape = _option(moves, SHAPES, 0, func(_i): _apply_sway())
	_label(moves, "Cycle")
	_seconds = _plain_slider(moves, 0.5, 300.0, 0.5)
	_moving = _label(moves, "")
	_depth.value_changed.connect(func(_v): _apply_sway())
	_seconds.value_changed.connect(func(_v): _apply_sway())
	_show_sway()


func _process(_delta: float) -> void:
	_note_now.disabled = not drone.playing    # there is nothing to add a note to
	var chord: String = drone.chord_name
	_chord.text = "%s, %s" % [chord, drone.playing_mode().capitalize()] if drone.playing and chord != "" else ""


func _show_view(view_name: String) -> void:
	drone.set_view(view_name)
	state.mode = drone.playing_mode()
	wants_drone.emit()


func _set_music(i: int) -> void:
	drone.set_music(drone.MUSIC[i])
	wants_drone.emit()                       # picking one should be heard


func _set_home(i: int) -> void:
	drone.set_home(36 + i)
	state.root_note = 48 + i


func _show_sway() -> void:
	var has: Array = drone.get_sway(_knob.text)
	_depth.set_value_no_signal(has[0])
	_seconds.set_value_no_signal(has[1])
	_shape.select(drone.WAVES.find(has[2]))
	_moving.text = "%d s" % has[1]


func _apply_sway() -> void:
	drone.sway_knob(_knob.text, _depth.value, _seconds.value, drone.WAVES[_shape.selected])
	_moving.text = "%d s" % _seconds.value


func _on_note(note: int, part: String) -> void:
	if part != "arp" and part != "chord":    # the chord has a label of its own
		_now.text = "%s: %s%d" % [part.capitalize(), NOTE_NAMES[note % 12], floori(note / 12.0) - 1]


# No control may take the keyboard: A S D F ... must keep playing.

func _row() -> HBoxContainer:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 10)
	add_child(row)
	return row


func _label(parent: Control, text: String) -> Label:
	var label := Label.new()
	label.text = text
	parent.add_child(label)
	return label


func _button(parent: Control, text: String, action: Callable) -> Button:
	var button := Button.new()
	button.text = text
	button.focus_mode = Control.FOCUS_NONE
	button.pressed.connect(action)
	parent.add_child(button)
	return button


func _check(parent: Control, text: String, on: bool, action: Callable) -> void:
	var check := CheckButton.new()
	check.text = text
	check.button_pressed = on
	check.focus_mode = Control.FOCUS_NONE
	check.toggled.connect(action)
	parent.add_child(check)


func _option(parent: Control, items: Array, chosen: int, action: Callable) -> OptionButton:
	var option := OptionButton.new()
	option.focus_mode = Control.FOCUS_NONE
	for item in items:
		option.add_item(item)
	option.select(chosen)
	option.item_selected.connect(action)
	parent.add_child(option)
	return option


func _plain_slider(parent: Control, low: float, high: float, step: float) -> HSlider:
	var slider := HSlider.new()
	slider.min_value = low
	slider.max_value = high
	slider.step = step
	slider.custom_minimum_size.x = 120
	slider.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	slider.focus_mode = Control.FOCUS_NONE
	parent.add_child(slider)
	return slider


func _slider(parent: Control, title: String, low: float, high: float, value: float, action: Callable) -> void:
	_label(parent, title)
	var slider := _plain_slider(parent, low, high, 0.05)
	slider.value = value
	slider.value_changed.connect(action)
