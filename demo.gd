extends Node3D
## Flat-screen demo, to hear the instrument without VR.
## Play notes with  A S D F G H J K L ;   Switch mode with the number keys 1-7.
## Z / X: octave down / up.  Enter: full screen on / off.  Esc: leave full screen.
## Hold T: the C++ test tone (only where the engine has been compiled, see SConstruct).

const MODE_NAMES := ["ionian", "dorian", "phrygian", "lydian", "mixolydian", "aeolian", "locrian"]
const NOTE_NAMES := ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
const CAMERA_FOV := 75.0             # degrees, up-down, at the default window shape
const DEFAULT_ASPECT := 1152.0 / 648.0

@onready var state: Node = $MusicState
@onready var instrument: Node3D = $Instrument
@onready var label: Label = $Label

var _cpp_tone: AudioStreamPlayer    # stays empty on a computer without the compiled engine


func _ready() -> void:
	instrument.note_on.connect(func(_note, key): instrument.get_child(key).position.y = -0.02)    # the key dips
	instrument.note_off.connect(func(_note, key): instrument.get_child(key).position.y = 0.0)
	state.changed.connect(_show_mode)
	if ClassDB.class_exists("ToneStream"):
		_cpp_tone = AudioStreamPlayer.new()
		_cpp_tone.stream = ClassDB.instantiate("ToneStream")
		add_child(_cpp_tone)
	_show_mode()

	label.offset_right = 600.0    # leave the right side free for the sound panel
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	var layer := CanvasLayer.new()
	add_child(layer)
	var panel: PanelContainer = load("res://recipe_panel.gd").new()
	panel.instrument = instrument
	layer.add_child(panel)
	panel.set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT, Control.PRESET_MODE_MINSIZE, 16)

	var full_screen := Button.new()
	full_screen.name = "FullScreen"
	full_screen.text = "Full screen"
	full_screen.focus_mode = Control.FOCUS_NONE    # so Enter and the note keys never press it by accident
	full_screen.pressed.connect(_toggle_full_screen)
	layer.add_child(full_screen)
	full_screen.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_RIGHT, Control.PRESET_MODE_MINSIZE, 16)

	get_viewport().size_changed.connect(_fit_camera)
	_fit_camera()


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
	label.text = "%s %s   -   octave %d\nkeys play %s to %s\n\nPlay:  A S D F G H J K L ;\nOctave:  Z down,  X up\nMode:  1 ionian  2 dorian  3 phrygian  4 lydian  5 mixolydian  6 aeolian  7 locrian\nFull screen:  Enter  (Esc to leave)" % [
		NOTE_NAMES[posmod(state.root_note, 12)], state.mode, floori(lowest / 12.0) - 1,
		_note_name(lowest), _note_name(instrument.note_for_key(instrument.get_child_count() - 1))]
	if _cpp_tone:
		label.text += "\nC++ test tone:  hold T"


func _shift_octave(by: int) -> void:
	instrument.octave_shift += by
	_show_mode()


func _unhandled_key_input(event: InputEvent) -> void:
	var e := event as InputEventKey
	if e == null or e.echo or e.is_command_or_control_pressed():
		return
	if _cpp_tone and e.physical_keycode == KEY_T:
		if e.pressed:
			_cpp_tone.play()
		else:
			_cpp_tone.stop()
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
		KEY_ENTER, KEY_KP_ENTER:
			_toggle_full_screen()
		KEY_ESCAPE:
			get_window().mode = Window.MODE_WINDOWED
