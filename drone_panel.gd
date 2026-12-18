# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
# GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
extends VBoxContainer
## The drone's page on the synth panel: a test bed for the astronomy app, which will one day do what these controls do.
## Its sound is the one on the panel; "Play drone" at the top starts and stops it. Set `drone` and `state` before adding.

signal wants_drone                       # a place was picked: it should be heard
signal loaded                            # saved drone settings have just been taken up

const SAVE_PATH := "user://my_drone.json"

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
var _home: OptionButton
var _composition_row: HBoxContainer
var _composition_on := false
var _piece: OptionButton
var _voices: OptionButton
var _composition_note: Label
var _key: OptionButton
var _sliders := {}                       # title -> [slider, the drone's property]


func _ready() -> void:
	var top := _row()
	_label(top, "Music")
	_music = _option(top, ["Progression", "Compositions"], drone.MENU.find(drone.music), _set_music)
	drone.note_started.connect(_on_note)

	var grid := GridContainer.new()
	grid.columns = 8
	grid.add_theme_constant_override("h_separation", 12)
	add_child(grid)
	_slider(grid, "Speed", 0.5, 2.0, "pace")
	_slider(grid, "Drone volume", -30.0, 6.0, "drone_db")
	_slider(grid, "Arpeggio volume", -30.0, 6.0, "arp_db")
	_slider(grid, "Bell volume", -30.0, 6.0, "bell_db")
	_slider(grid, "Glide length", 0.5, 10.0, "glide_length")
	_slider(grid, "Phaser speed", 0.25, 4.0, "phaser_speed")
	_slider(grid, "Phaser strength", 0.1, 0.9, "phaser_strength")
	_label(grid, "Gliding")
	_option(grid, ["as the view likes", "always", "never"], drone.gliding, func(i): drone.gliding = i)

	var switches := _row()
	_label(switches, "Arpeggio sound")
	var sounds: Array = []
	for kind in drone.SOUNDS:
		sounds.append_array(drone.SOUNDS[kind])
	if not sounds.has(drone.arp_sound):
		sounds.append(drone.arp_sound)
	_option(switches, sounds, sounds.find(drone.arp_sound), func(i): drone.set_arp_sound(sounds[i]))
	_label(switches, "Home note")
	_home = _option(switches, NOTE_NAMES, posmod(drone.home_note, 12), _set_home)
	_check(switches, "Phaser", drone.phaser, func(on): drone.phaser = on)
	_note_now = _button(switches, "Play a note now", func(): drone.note_now())
	_button(switches, "Save drone", func(): _now.text = "Drone saved" if drone.save_settings(SAVE_PATH) == OK else "Could not save")
	_button(switches, "Load drone", _load)
	_now = _label(switches, "")
	_chord = _label(switches, "")
	for shown in [_now, _chord]:    # whatever they say, the row stays as wide
		shown.custom_minimum_size.x = 110
		shown.clip_text = true
		shown.mouse_filter = Control.MOUSE_FILTER_PASS

	_composition_row = _row()    # only with Compositions music
	_label(_composition_row, "Piece")
	var pieces: Array = drone.PIECES.keys()
	_piece = _option(_composition_row, pieces, maxi(pieces.find(drone.piece), 0), func(i): drone.piece = pieces[i])
	_slider(_composition_row, "Slower", 1.0, 8.0, "slow", 0.1, 80.0)
	_label(_composition_row, "Voices")
	_voices = _option(_composition_row, ["1", "2", "3", "4"], drone.voices - 1, func(i): drone.voices = i + 1)
	_slider(_composition_row, "Transpose", -12.0, 12.0, "transpose", 1.0, 80.0)
	_label(_composition_row, "Key")
	_key = _option(_composition_row, ["its own", "the drone's"], maxi(["its own", "the drone's"].find(drone.piece_in_key), 0), func(i): drone.piece_in_key = ["its own", "the drone's"][i])
	_composition_note = _label(_composition_row, "")
	_composition_note.clip_text = true
	_composition_note.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_show_composition()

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
	if _composition_on:
		var found: Dictionary = drone.piece_key()
		_composition_note.text = drone.composition_error if drone.composition_error != "" else ("Key: %s (%d%%)" % [found.name, roundi(found.score * 100.0)] if not found.is_empty() else "")
		_composition_note.tooltip_text = "or %s" % found.other if not found.is_empty() else ""


## Puts the controls where the drone is.
func refresh() -> void:
	_home.select(posmod(drone.home_note, 12))
	_music.select(drone.MENU.find(drone.get_setting("music") if drone.get_setting("music") != "" else drone.music))
	for entry in _sliders.values():
		entry[0].set_value_no_signal(drone.get(entry[1]))
	_piece.select(maxi(drone.PIECES.keys().find(drone.piece), 0))
	_voices.select(drone.voices - 1)
	_key.select(maxi(["its own", "the drone's"].find(drone.piece_in_key), 0))
	_show_composition()


func _load() -> void:
	if not drone.load_settings(SAVE_PATH):
		_now.text = "No saved drone found"
		return
	refresh()
	state.root_note = 48 + posmod(drone.home_note, 12)
	state.mode = drone.playing_mode()
	loaded.emit()
	_now.text = "Drone loaded"




func _set_music(i: int) -> void:
	drone.set_music(drone.MENU[i])
	_show_composition()
	wants_drone.emit()                       # picking one should be heard


## The piece controls always take their place, dimmed when the music is not Compositions, so the page never changes size.
func _show_composition() -> void:
	var own: String = drone.get_setting("music")
	_composition_on = (own if own != "" else drone.music) == "compositions"
	_composition_row.modulate.a = 1.0 if _composition_on else 0.35
	for control in _composition_row.get_children():
		if control is BaseButton:
			control.disabled = not _composition_on
		elif control is Range:
			control.editable = _composition_on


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


func _plain_slider(parent: Control, low: float, high: float, step: float, width := 120.0) -> HSlider:
	var slider := HSlider.new()
	slider.min_value = low
	slider.max_value = high
	slider.step = step
	slider.custom_minimum_size.x = width
	slider.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	slider.focus_mode = Control.FOCUS_NONE
	parent.add_child(slider)
	return slider


func _slider(parent: Control, title: String, low: float, high: float, property: String, step := 0.05, width := 120.0) -> void:
	_label(parent, title)
	var slider := _plain_slider(parent, low, high, step, width)
	slider.value = drone.get(property)
	slider.value_changed.connect(func(v): drone.set(property, type_convert(v, typeof(drone.get(property)))))
	_sliders[title] = [slider, property]
