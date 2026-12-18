# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
# GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
extends Node
## Flat-screen demo: two octaves of a piano above the synth's panel.
## Play with the lettered computer keys ( A W S E D ... ), the mouse, or a MIDI keyboard.
## All keys sound as they are. A mode, on the number keys 1-7, leaves only its own keys; 0 gives them all back.
## Z / X: octave down / up.  C: single notes, 3 note chords, 4 note chords (in a mode).  Enter: full screen on / off.
## Every knob, and the drone, are on the panel underneath.
## The sound is GT83's C++ engine, so it has to be compiled first (see SConstruct).

const MODE_NAMES := ["ionian", "dorian", "phrygian", "lydian", "mixolydian", "aeolian", "locrian"]
const NOTE_NAMES := ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
const CHORD_SIZES := [1, 3, 4]      # notes per key
const MIDI_IDS := 1000               # MIDI notes get their own numbers, apart from the on-screen keys'
const KEY_TOUCH := 0.75              # a computer key or a click has no hit strength: at this a sound is as its knobs say
const Look := preload("res://skin.gd")
const Piano := preload("res://piano.gd")
const MusicState := preload("res://music_state.gd")
const EDGE := 24.0                   # the room left around the edges of the window
const PANEL_ROOM := 284.0            # the height kept free for the synth's panel
const KEY_HEIGHT := 4.0              # a white key's length, in widths
## The computer keys as a piano: the home row is the white keys, the row above the black ones. By place on the
## keyboard, so it works in any layout. The first one plays the leftmost key on the screen.
const PLAY_KEYS := [KEY_A, KEY_W, KEY_S, KEY_E, KEY_D, KEY_F, KEY_T, KEY_G, KEY_Y, KEY_H, KEY_U, KEY_J, KEY_K, KEY_O, KEY_L, KEY_P, KEY_SEMICOLON]
const PLAY_LETTERS := ["A", "W", "S", "E", "D", "F", "T", "G", "Y", "H", "U", "J", "K", "O", "L", "P", ";"]
const KEYS_FROM := 48                # C3, the leftmost key before Z or X
const MOUSE := 100                   # who holds a note: a place in PLAY_KEYS, or the mouse
## The legal notice the licence asks to stay on screen (ADDITIONAL_TERMS.md).
const NOTICE := "Originally created by Tamas Greguricz  ·  © 2026  ·  free software under AGPL-3.0, no warranty  ·  github.com/tomgreg83/hangszer"
## The background's top and bottom for each mode, after its mood.
const MOODS := {
	"all": [Color("20242d"), Color("4d5a6e")],           # no mode: plain steel
	"ionian": [Color("243f63"), Color("a8894f")],        # clear, sunlit
	"dorian": [Color("2b2842"), Color("8a5c3e")],        # warm dusk
	"phrygian": [Color("1f140f"), Color("74381c")],      # tense, rust
	"lydian": [Color("123f4e"), Color("5fae9c")],        # bright
	"mixolydian": [Color("1f2f57"), Color("5a8fc0")],    # open sky
	"aeolian": [Color("121829"), Color("3c5078")],       # sad
	"locrian": [Color("121218"), Color("4a3a60")],       # unsteady
}

@onready var state: Node = $MusicState
@onready var label: Label = $Label

var piano: Control
var _synth: AudioStream             # these stay empty on a computer without the compiled engine
var _synth_panel: PanelContainer
var _drone: Node
var _in_mode := false               # the keys are all free until a mode is picked
var _chord_size := 1
var _octave := 0                    # -2..2
var _held := {}                     # who holds it -> {"note": the key, "notes": everything it started}
var _midi_held := {}                # MIDI note -> true
var _mood := ""
var _sky := Gradient.new()          # the background
var _sky_change: Tween


func _ready() -> void:
	_add_background()
	piano = Piano.new()
	piano.name = "Piano"
	piano.allowed = _allowed
	for i in PLAY_KEYS.size():
		piano.letters[i] = _letter(PLAY_KEYS[i], PLAY_LETTERS[i])
	piano.pressed.connect(func(note): _play(MOUSE, note))
	piano.released.connect(func(): _let_go(MOUSE))
	add_child(piano)
	state.changed.connect(_on_mode_changed)

	label.offset_left = EDGE
	label.offset_top = EDGE
	label.offset_right = 900.0
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	label.theme = Look.theme()
	var layer := CanvasLayer.new()
	add_child(layer)
	var buttons := VBoxContainer.new()
	buttons.theme = label.theme
	buttons.add_theme_constant_override("separation", 8)
	layer.add_child(buttons)
	var full := _add_button(buttons, "FullScreen", _toggle_full_screen)
	full.text = "Full screen"
	full.visible = not Engine.is_embedded_in_editor()    # a game shown inside the editor cannot change its window
	_add_button(buttons, "Quit", func(): get_tree().quit()).text = "Quit"
	OS.open_midi_inputs()

	var notice := Label.new()    # tiny, in the margin under the panel
	notice.name = "Notice"
	notice.text = NOTICE
	notice.theme = label.theme
	notice.add_theme_font_size_override("font_size", 10)
	notice.add_theme_color_override("font_color", Color(1, 1, 1, 0.65))
	notice.add_theme_color_override("font_shadow_color", Color(0, 0, 0, 0.6))
	layer.add_child(notice)
	notice.set_anchors_and_offsets_preset(Control.PRESET_CENTER_BOTTOM, Control.PRESET_MODE_MINSIZE, 2)
	notice.grow_horizontal = Control.GROW_DIRECTION_BOTH
	notice.grow_vertical = Control.GROW_DIRECTION_BEGIN

	if ClassDB.class_exists("SynthStream"):
		_synth = ClassDB.instantiate("SynthStream")
		var player := AudioStreamPlayer.new()
		player.stream = _synth
		add_child(player)
		player.play()                      # it runs all the time and is silent until a note arrives
		_synth_panel = load("res://synth_panel.gd").new()
		_synth_panel.synth = _synth
		_drone = load("res://ambient_drone.gd").new()
		add_child(_drone)
		_drone.set_view("studio")          # the app has one place; the sky views belong to the astronomy app
		_synth_panel.drone = _drone
		_synth_panel.state = state
		_synth_panel.typing.connect(_let_all_go)
		state.changed.connect(_drone_follows)
		_drone.mode_changed.connect(func(mode):    # ...and the keys change mode and key with the drone
			state.mode = mode
			state.root_note = 48 + _drone.playing_key())
		layer.add_child(_synth_panel)
		add_child(load("res://hover_turn.gd").new())
		_synth_panel.set_anchors_and_offsets_preset(Control.PRESET_CENTER_BOTTOM, Control.PRESET_MODE_MINSIZE, int(EDGE))
		_synth_panel.grow_horizontal = Control.GROW_DIRECTION_BOTH
		_synth_panel.grow_vertical = Control.GROW_DIRECTION_BEGIN
	_show_mode()
	buttons.set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT, Control.PRESET_MODE_MINSIZE, int(EDGE))
	buttons.grow_horizontal = Control.GROW_DIRECTION_BEGIN

	get_viewport().size_changed.connect(_fit_piano)
	_fit_piano()


## The background follows the drone too, which can start and stop from several places.
func _process(_delta: float) -> void:
	_show_mood()


## A gradient behind the keys, in the colours of the mode.
func _add_background() -> void:
	var environment := Environment.new()
	environment.background_mode = Environment.BG_CANVAS
	environment.background_canvas_max_layer = -1
	environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	environment.ambient_light_color = Color(0.3, 0.3, 0.3)    # the keys lit as before
	var world := WorldEnvironment.new()
	world.environment = environment
	add_child(world)
	var layer := CanvasLayer.new()
	layer.layer = -1
	add_child(layer)
	_sky.colors = PackedColorArray(MOODS["all"])
	_mood = "all"
	var picture := GradientTexture2D.new()
	picture.gradient = _sky
	picture.fill_to = Vector2(0, 1)
	var sky := TextureRect.new()
	sky.texture = picture
	sky.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	sky.mouse_filter = Control.MOUSE_FILTER_IGNORE    # clicks must reach the keys
	layer.add_child(sky)
	sky.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)


## Fades the background over to the colours of the mode, the keys' own or the one the drone is in.
func _show_mood() -> void:
	var mood: String = state.mode if _in_mode or (_drone and _drone.playing) else "all"
	if mood == _mood:
		return
	_mood = mood
	var to := PackedColorArray(MOODS.get(mood, MOODS["all"]))
	if _sky_change:
		_sky_change.kill()
	var from := _sky.colors
	_sky_change = create_tween()
	_sky_change.tween_method(func(t: float): _sky.colors = PackedColorArray([from[0].lerp(to[0], t), from[1].lerp(to[1], t)]), 0.0, 1.0, 1.2)


func _exit_tree() -> void:
	OS.close_midi_inputs()


func _input(event: InputEvent) -> void:
	if event is InputEventMIDI:
		_play_midi(event)


## A MIDI keyboard plays the notes it sends: the octave keys do not move it, a mode does leave out the others.
func _play_midi(e: InputEventMIDI) -> void:
	match e.message:
		MIDI_MESSAGE_NOTE_ON, MIDI_MESSAGE_NOTE_OFF:
			if e.message == MIDI_MESSAGE_NOTE_ON and e.velocity > 0:
				if not _allowed(e.pitch):
					return
				_midi_held[e.pitch] = true
				if _synth:
					_synth.note_on(MIDI_IDS + e.pitch, e.pitch, e.velocity / 127.0)
			else:
				_midi_held.erase(e.pitch)
				if _synth:
					_synth.note_off(MIDI_IDS + e.pitch)
			_light()
		MIDI_MESSAGE_PITCH_BEND:
			if _synth:
				_synth.set_pitch_wheel((e.pitch - 8192) / 8192.0)
		MIDI_MESSAGE_CONTROL_CHANGE:
			if _synth and e.controller_number == 64:
				_synth.set_sustain(e.controller_value >= 64)
		MIDI_MESSAGE_CHANNEL_PRESSURE:
			if _synth:
				_synth.set_pressure(-1, e.pressure / 127.0)


func _add_button(parent: Control, node_name: String, action: Callable) -> Button:
	var button := Button.new()
	button.name = node_name
	button.focus_mode = Control.FOCUS_NONE    # so Enter and the note keys never press it by accident
	button.pressed.connect(action)
	parent.add_child(button)
	return button


## The drone changes mode with the keys, so that playing along stays in key.
func _drone_follows() -> void:
	if _drone.playing_mode() != state.mode:
		_drone.set_mode(state.mode)


## In a mode, only the notes of its scale sound.
func _allowed(note: int) -> bool:
	return not _in_mode or state.is_in_scale(note)


## The notes one key starts: itself, or in a mode the chord of `size` notes on it.
func _notes_for(note: int, size: int) -> Array[int]:
	if not _in_mode or size == 1:
		return [note] as Array[int]
	var steps: Array = MusicState.MODES[state.mode]
	var from: int = note - state.root_note
	var degree: int = floori(from / 12.0) * steps.size() + steps.find(posmod(from, 12))
	return MusicState.degree_to_chord(state.root_note, state.mode, degree, size)


func _play(who: int, note: int) -> void:
	if _held.has(who) or not _allowed(note):
		return
	var notes := _notes_for(note, _chord_size)
	_held[who] = {"note": note, "notes": notes}
	if _synth:
		for i in notes.size():
			_synth.note_on(_note_id(who, i), notes[i], KEY_TOUCH)
	_light()


func _let_go(who: int) -> void:
	if not _held.has(who):
		return
	if _synth:
		for i in _held[who].notes.size():
			_synth.note_off(_note_id(who, i))
	_held.erase(who)
	_light()


## For when the keyboard goes elsewhere and the releases will not arrive.
func _let_all_go() -> void:
	for who in _held.keys():
		_let_go(who)


## The synth knows each note by a number: one per holder and place in its chord.
func _note_id(who: int, place: int) -> int:
	return who + 200 * place


## Gives the notes of one holder new pitches, keeping them sounding.
func _move(who: int, notes: Array[int]) -> void:
	var sounding: Array[int] = _held[who].notes
	for i in mini(sounding.size(), notes.size()):
		sounding[i] = notes[i]
		if _synth:
			_synth.move_note(_note_id(who, i), notes[i])


## A held chord follows the mode. A held note the new mode leaves out stays as it is until let go.
func _on_mode_changed() -> void:
	for who in _held:
		var note: int = _held[who].note
		if _allowed(note):
			_move(who, _notes_for(note, _held[who].notes.size()))
	_light()
	_show_mode()


## Shows on the piano what is sounding, and which keys the mode leaves.
func _light() -> void:
	var notes := _midi_held.duplicate()
	for who in _held:
		for note in _held[who].notes:
			notes[note] = true
	piano.held = notes


## "" for all the keys, otherwise the mode that limits them.
func _set_mode(mode: String) -> void:
	_in_mode = mode != ""
	if _in_mode:
		state.mode = mode
	_on_mode_changed()


## What the key at this place is called on this computer's keyboard.
func _letter(place: Key, otherwise: String) -> String:
	if DisplayServer.get_name() == "headless":
		return otherwise
	var name := OS.get_keycode_string(DisplayServer.keyboard_get_label_from_physical(place))
	return name if name.length() == 1 else otherwise


## Puts the piano between the text and the panel, as large as that leaves room for.
func _fit_piano() -> void:
	var area := get_viewport().get_visible_rect().size
	var top := EDGE + label.get_minimum_size().y + 20.0
	var bottom := area.y - EDGE - (PANEL_ROOM + 14.0 if _synth_panel else 0.0)
	var white := minf(minf(bottom - top, 260.0) / KEY_HEIGHT, (area.x - 2 * EDGE) / Piano.WHITES)
	piano.size = Vector2(white * Piano.WHITES, white * KEY_HEIGHT)
	piano.position = Vector2((area.x - piano.size.x) / 2.0, top + (bottom - top - piano.size.y) / 2.0).round()
	piano.queue_redraw()


func _toggle_full_screen() -> void:
	var window := get_window()
	var before := window.mode
	window.mode = Window.MODE_WINDOWED if before == Window.MODE_FULLSCREEN else Window.MODE_FULLSCREEN
	print("full screen: window mode %d -> %d, embedded %s" % [before, window.mode, Engine.is_embedded_in_editor()])


## A MIDI note as a name with its octave, like D3 (middle C is C4).
func _note_name(midi_note: int) -> String:
	return "%s%d" % [NOTE_NAMES[posmod(midi_note, 12)], floori(midi_note / 12.0) - 1]


func _show_mode() -> void:
	var from: int = piano.lowest
	var title: String = "%s %s" % [NOTE_NAMES[posmod(state.root_note, 12)], state.mode] if _in_mode else "All keys"
	var chords := ("now: off" if _chord_size == 1 else "now: %d notes" % _chord_size) if _in_mode else "pick a mode first"
	label.text = "%s   -   %s to %s\nPlay:  the lettered keys, click, or a MIDI keyboard\nOctave:  %s down,  %s up      Chords:  C  (%s)\nMode:  0 all keys  1 ionian  2 dorian  3 phrygian  4 lydian  5 mixolydian  6 aeolian  7 locrian\nFull screen:  Enter  (Esc to leave)" % [
		title, _note_name(from), _note_name(from + Piano.SPAN), _letter(KEY_Z, "Z"), _letter(KEY_X, "X"), chords]
	if _synth == null:
		label.text += "\n\nNo sound: the synth engine has not been built on this computer yet."


## Moves the piano an octave, and the held computer keys with it.
func _shift_octave(by: int) -> void:
	var now := clampi(_octave + by, -2, 2)
	if now == _octave:
		return
	var semitones := 12 * (now - _octave)
	_octave = now
	piano.lowest = KEYS_FROM + 12 * _octave
	for who in _held:
		if who == MOUSE:
			continue
		var notes: Array[int] = []
		for note in _held[who].notes:
			notes.append(note + semitones)
		_held[who].note += semitones
		_move(who, notes)
	_light()
	_show_mode()


func _unhandled_key_input(event: InputEvent) -> void:
	var e := event as InputEventKey
	if e == null or e.echo:
		return
	var place := PLAY_KEYS.find(e.physical_keycode)
	if not e.pressed:    # a note must end even with Ctrl or Cmd down by then
		if place >= 0:
			_let_go(place)
		return
	if e.is_command_or_control_pressed():
		return
	if place >= 0:
		_play(place, piano.lowest + place)
		return
	var number := e.physical_keycode - KEY_0    # 0 for "0", 1 for "1", ...
	if number >= 0 and number <= MODE_NAMES.size():
		_set_mode(MODE_NAMES[number - 1] if number else "")
		return
	match e.physical_keycode:
		KEY_Z:
			_shift_octave(-1)
		KEY_X:
			_shift_octave(1)
		KEY_C:
			if _in_mode:    # keys already held keep what they are playing
				_chord_size = CHORD_SIZES[(CHORD_SIZES.find(_chord_size) + 1) % CHORD_SIZES.size()]
				_show_mode()
		KEY_ENTER, KEY_KP_ENTER:
			_toggle_full_screen()
		KEY_ESCAPE:
			get_window().mode = Window.MODE_WINDOWED
