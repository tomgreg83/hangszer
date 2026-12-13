extends Node3D
## Flat-screen demo, to hear the instrument without VR.
## Play notes with  A S D F G H J K L ;   Switch mode with the number keys 1-7.
## Z / X: octave down / up.  C: single notes, 3 note chords, 4 note chords (synth only).  Enter: full screen on / off.  Esc: leave full screen.
## The button at the top right switches between the C++ synth and the older overtone sound. The synth is there
## only where the engine has been compiled (see SConstruct).

const MODE_NAMES := ["ionian", "dorian", "phrygian", "lydian", "mixolydian", "aeolian", "locrian"]
const NOTE_NAMES := ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
const CHORD_SIZES := [1, 3, 4]      # notes per key
const CAMERA_FOV := 75.0             # degrees, up-down, at the default window shape
const DEFAULT_ASPECT := 1152.0 / 648.0

@onready var state: Node = $MusicState
@onready var instrument: Node3D = $Instrument
@onready var label: Label = $Label

var _synth: AudioStream             # these two stay empty on a computer without the compiled engine
var _synth_panel: PanelContainer
var _recipe_panel: PanelContainer
var _sound_button: Button
var _using_synth := false
var _chord_size := 1
var _held := {}                     # key -> how many synth notes it started


func _ready() -> void:
	instrument.note_on.connect(_on_note_on)
	instrument.note_off.connect(_on_note_off)
	instrument.note_moved.connect(_on_note_moved)
	state.changed.connect(_show_mode)
	_show_mode()

	label.offset_right = 600.0    # leave the right side free for the sound panel
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	var layer := CanvasLayer.new()
	add_child(layer)
	_recipe_panel = load("res://recipe_panel.gd").new()
	_recipe_panel.instrument = instrument
	layer.add_child(_recipe_panel)
	_recipe_panel.set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT, Control.PRESET_MODE_MINSIZE, 16)
	_recipe_panel.offset_top += 80.0       # below the two buttons
	_recipe_panel.offset_bottom += 80.0

	var buttons := VBoxContainer.new()
	layer.add_child(buttons)
	_sound_button = _add_button(buttons, "SoundSwitch", func(): _use_synth(not _using_synth))
	_add_button(buttons, "FullScreen", _toggle_full_screen).text = "Full screen"

	if ClassDB.class_exists("SynthStream"):
		_synth = ClassDB.instantiate("SynthStream")
		var player := AudioStreamPlayer.new()
		player.stream = _synth
		add_child(player)
		player.play()                      # it runs all the time and is silent until a note arrives
		_synth_panel = load("res://synth_panel.gd").new()
		_synth_panel.synth = _synth
		layer.add_child(_synth_panel)
		_synth_panel.set_anchors_and_offsets_preset(Control.PRESET_CENTER_BOTTOM, Control.PRESET_MODE_MINSIZE, 8)
		_synth_panel.grow_horizontal = Control.GROW_DIRECTION_BOTH
		_synth_panel.grow_vertical = Control.GROW_DIRECTION_BEGIN
	_use_synth(_synth != null)
	buttons.set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT, Control.PRESET_MODE_MINSIZE, 16)
	buttons.grow_horizontal = Control.GROW_DIRECTION_BEGIN

	get_viewport().size_changed.connect(_fit_camera)
	_fit_camera()


func _add_button(parent: Control, node_name: String, action: Callable) -> Button:
	var button := Button.new()
	button.name = node_name
	button.focus_mode = Control.FOCUS_NONE    # so Enter and the note keys never press it by accident
	button.pressed.connect(action)
	parent.add_child(button)
	return button


func _use_synth(on: bool) -> void:
	for key in instrument.get_child_count():    # nothing may be left hanging in the sound we leave
		instrument.release(key)
	_using_synth = on and _synth != null
	instrument.own_sound = not _using_synth
	if _synth_panel:
		_synth_panel.visible = _using_synth
	_recipe_panel.visible = not _using_synth
	_sound_button.visible = _synth != null
	_sound_button.text = "Sound: synth" if _using_synth else "Sound: overtones"
	$Camera3D.v_offset = -0.12 if _using_synth else 0.0    # lifts the keys clear of the synth's sliders
	_show_mode()


func _on_note_on(_note: int, key: int) -> void:
	instrument.get_child(key).position.y = -0.02    # the key dips
	if _using_synth:
		var notes: Array = instrument.chord_for_key(key, _chord_size)
		_held[key] = notes.size()
		for i in notes.size():
			_synth.note_on(_note_id(key, i), notes[i], 1.0)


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
	window.mode = Window.MODE_WINDOWED if window.mode == Window.MODE_FULLSCREEN else Window.MODE_FULLSCREEN


## A MIDI note as a name with its octave, like D3 (middle C is C4).
func _note_name(midi_note: int) -> String:
	return "%s%d" % [NOTE_NAMES[posmod(midi_note, 12)], floori(midi_note / 12.0) - 1]


func _show_mode() -> void:
	var lowest: int = instrument.note_for_key(0)
	var chords := ""
	if _using_synth:
		chords = "      Chords:  C  (now: %s)" % ("off" if _chord_size == 1 else "%d notes" % _chord_size)
	label.text = "%s %s   -   octave %d\nkeys play %s to %s\n\nPlay:  A S D F G H J K L ;\nOctave:  Z down,  X up%s\nMode:  1 ionian  2 dorian  3 phrygian  4 lydian  5 mixolydian  6 aeolian  7 locrian\nFull screen:  Enter  (Esc to leave)" % [
		NOTE_NAMES[posmod(state.root_note, 12)], state.mode, floori(lowest / 12.0) - 1,
		_note_name(lowest), _note_name(instrument.note_for_key(instrument.get_child_count() - 1)), chords]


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
			if _using_synth:    # keys already held keep what they are playing
				_chord_size = CHORD_SIZES[(CHORD_SIZES.find(_chord_size) + 1) % CHORD_SIZES.size()]
				_show_mode()
		KEY_ENTER, KEY_KP_ENTER:
			_toggle_full_screen()
		KEY_ESCAPE:
			get_window().mode = Window.MODE_WINDOWED
