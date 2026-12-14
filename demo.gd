extends Node3D
## Flat-screen demo, to hear the instrument without VR.
## Play notes with  A S D F G H J K L ;  or click the keys, or use a MIDI keyboard.
## Switch mode with the number keys 1-7.  Every knob, and the drone, are on the panel underneath.
## Z / X: octave down / up.  C: single notes, 3 note chords, 4 note chords.  Enter: full screen on / off.  Esc: leave full screen.
## The sound is GT83's C++ engine, so it has to be compiled first (see SConstruct).

const MODE_NAMES := ["ionian", "dorian", "phrygian", "lydian", "mixolydian", "aeolian", "locrian"]
const NOTE_NAMES := ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
const CHORD_SIZES := [1, 3, 4]      # notes per key
const CAMERA_FOV := 75.0             # degrees, up-down, at the default window shape
const DEFAULT_ASPECT := 1152.0 / 648.0
const MIDI_IDS := 1000               # MIDI notes get their own numbers, apart from the on-screen keys'
const KEY_TOUCH := 0.75              # a computer key or a click has no hit strength: at this a sound is as its knobs say

@onready var state: Node = $MusicState
@onready var instrument: Node3D = $Instrument
@onready var label: Label = $Label

var _synth: AudioStream             # these stay empty on a computer without the compiled engine
var _synth_panel: PanelContainer
var _drone: Node
var _chord_size := 1
var _held := {}                     # key -> how many synth notes it started
var _mouse_key := -1                # the key held down with the mouse


func _ready() -> void:
	instrument.note_on.connect(_on_note_on)
	instrument.note_off.connect(_on_note_off)
	instrument.note_moved.connect(_on_note_moved)
	state.changed.connect(_show_mode)

	label.offset_right = 600.0    # leave the right side free for the sound panel
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	var layer := CanvasLayer.new()
	add_child(layer)
	var buttons := VBoxContainer.new()
	layer.add_child(buttons)
	var full := _add_button(buttons, "FullScreen", _toggle_full_screen)
	full.text = "Full screen"
	full.visible = not Engine.is_embedded_in_editor()    # a game shown inside the editor cannot change its window
	_add_button(buttons, "Quit", func(): get_tree().quit()).text = "Quit"
	OS.open_midi_inputs()

	instrument.own_sound = false      # the keys only say what is played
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
		_synth_panel.drone = _drone
		_synth_panel.state = state
		state.changed.connect(_drone_follows)
		_drone.mode_changed.connect(func(mode): state.mode = mode)    # ...and the keys change mode with the drone
		layer.add_child(_synth_panel)
		_synth_panel.set_anchors_and_offsets_preset(Control.PRESET_CENTER_BOTTOM, Control.PRESET_MODE_MINSIZE, 8)
		_synth_panel.grow_horizontal = Control.GROW_DIRECTION_BOTH
		_synth_panel.grow_vertical = Control.GROW_DIRECTION_BEGIN
		$Camera3D.v_offset = -0.12    # lifts the keys clear of the synth's sliders
	_show_mode()
	buttons.set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT, Control.PRESET_MODE_MINSIZE, 16)
	buttons.grow_horizontal = Control.GROW_DIRECTION_BEGIN

	if _synth == null:
		label.text += "\n\nNo sound: the synth engine has not been built on this computer yet."

	get_viewport().size_changed.connect(_fit_camera)
	_fit_camera()


func _exit_tree() -> void:
	OS.close_midi_inputs()


## A click on a key plays it; letting the button go anywhere releases it.
func _unhandled_input(event: InputEvent) -> void:
	var click := event as InputEventMouseButton
	if click and click.pressed and click.button_index == MOUSE_BUTTON_LEFT:
		_mouse_key = _key_at(click.position)
		instrument.press(_mouse_key)


func _input(event: InputEvent) -> void:
	var click := event as InputEventMouseButton
	if click and not click.pressed and click.button_index == MOUSE_BUTTON_LEFT and _mouse_key >= 0:
		instrument.release(_mouse_key)
		_mouse_key = -1
	elif event is InputEventMIDI:
		_play_midi(event)


## Which key is under this point of the window, or -1. Asked directly, so that a tap's press is never handled after its release.
func _key_at(point: Vector2) -> int:
	var camera: Camera3D = $Camera3D
	var from := camera.project_ray_origin(point)
	var query := PhysicsRayQueryParameters3D.create(from, from + camera.project_ray_normal(point) * 100.0)
	query.collide_with_areas = true
	var hit := get_world_3d().direct_space_state.intersect_ray(query)
	return instrument.get_children().find(hit.get("collider"))


## A MIDI keyboard plays the synth at real pitch: the mode and the octave keys do not change it.
func _play_midi(e: InputEventMIDI) -> void:
	if _synth == null:
		return
	match e.message:
		MIDI_MESSAGE_NOTE_ON, MIDI_MESSAGE_NOTE_OFF:
			if e.message == MIDI_MESSAGE_NOTE_ON and e.velocity > 0:
				_synth.note_on(MIDI_IDS + e.pitch, e.pitch, e.velocity / 127.0)
			else:
				_synth.note_off(MIDI_IDS + e.pitch)
		MIDI_MESSAGE_PITCH_BEND:
			_synth.set_pitch_wheel((e.pitch - 8192) / 8192.0)
		MIDI_MESSAGE_CONTROL_CHANGE:
			if e.controller_number == 64:
				_synth.set_sustain(e.controller_value >= 64)
		MIDI_MESSAGE_CHANNEL_PRESSURE:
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


func _on_note_on(_note: int, key: int) -> void:
	instrument.get_child(key).position.y = -0.02    # the key dips
	if _synth:
		var notes: Array = instrument.chord_for_key(key, _chord_size)
		_held[key] = notes.size()
		for i in notes.size():
			_synth.note_on(_note_id(key, i), notes[i], KEY_TOUCH)


func _on_note_off(_note: int, key: int) -> void:
	instrument.get_child(key).position.y = 0.0
	for i in _held.get(key, 0):
		_synth.note_off(_note_id(key, i))
	_held.erase(key)


## A held key changed pitch: all the notes it started move with it.
func _on_note_moved(_note: int, key: int) -> void:
	var count: int = _held.get(key, 0)
	var notes: Array = instrument.chord_for_key(key, count)
	for i in mini(count, notes.size()):
		_synth.move_note(_note_id(key, i), notes[i])


## The synth knows each note by a number: one per key and place in its chord.
func _note_id(key: int, place: int) -> int:
	return key + 100 * place


## Keeps all the keys in view: a window narrower than the default shape holds the width instead of the height.
func _fit_camera() -> void:
	var camera: Camera3D = $Camera3D
	var area := get_viewport().get_visible_rect().size
	if area.x / area.y < DEFAULT_ASPECT - 0.001:
		camera.keep_aspect = Camera3D.KEEP_WIDTH
		camera.fov = rad_to_deg(2.0 * atan(tan(deg_to_rad(CAMERA_FOV) / 2.0) * DEFAULT_ASPECT))
	else:
		camera.keep_aspect = Camera3D.KEEP_HEIGHT
		camera.fov = CAMERA_FOV


func _toggle_full_screen() -> void:
	var window := get_window()
	var before := window.mode
	window.mode = Window.MODE_WINDOWED if before == Window.MODE_FULLSCREEN else Window.MODE_FULLSCREEN
	print("full screen: window mode %d -> %d, embedded %s" % [before, window.mode, Engine.is_embedded_in_editor()])


## A MIDI note as a name with its octave, like D3 (middle C is C4).
func _note_name(midi_note: int) -> String:
	return "%s%d" % [NOTE_NAMES[posmod(midi_note, 12)], floori(midi_note / 12.0) - 1]


func _show_mode() -> void:
	var lowest: int = instrument.note_for_key(0)
	var chords := "      Chords:  C  (now: %s)" % ("off" if _chord_size == 1 else "%d notes" % _chord_size)
	label.text = "%s %s   -   octave %d\nkeys play %s to %s\n\nPlay:  A S D F G H J K L ;  or click a key, or a MIDI keyboard\nOctave:  Z down,  X up%s\nMode:  1 ionian  2 dorian  3 phrygian  4 lydian  5 mixolydian  6 aeolian  7 locrian\nFull screen:  Enter  (Esc to leave)" % [
		NOTE_NAMES[posmod(state.root_note, 12)], state.mode, floori(lowest / 12.0) - 1,
		_note_name(lowest), _note_name(instrument.note_for_key(instrument.get_child_count() - 1)),
		chords]


func _shift_octave(by: int) -> void:
	instrument.octave_shift += by
	_show_mode()


func _unhandled_key_input(event: InputEvent) -> void:
	var e := event as InputEventKey
	if e == null or e.echo or e.is_command_or_control_pressed():
		return
	if not e.pressed:
		return
	var number := e.physical_keycode - KEY_1    # 0 for the "1" key, 1 for "2", ...
	if number >= 0 and number < MODE_NAMES.size():
		state.mode = MODE_NAMES[number]
		return
	match e.physical_keycode:
		KEY_Z:
			_shift_octave(-1)
		KEY_X:
			_shift_octave(1)
		KEY_C:
			if _synth:    # keys already held keep what they are playing
				_chord_size = CHORD_SIZES[(CHORD_SIZES.find(_chord_size) + 1) % CHORD_SIZES.size()]
				_show_mode()
		KEY_ENTER, KEY_KP_ENTER:
			_toggle_full_screen()
		KEY_ESCAPE:
			get_window().mode = Window.MODE_WINDOWED
