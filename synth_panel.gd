# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
# GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
extends PanelContainer
## All the synth's controls on one panel: ready-made sounds and your own, and every knob as an upright slider, a page at
## a time. There is one sound: the knobs show it, the keys play it, and with `drone` set, "Play drone" lets it play by
## itself. Set `synth` (the SynthStream the keys play) before adding this to the scene. It builds itself from the
## engine's own list of knobs.

const Drone := preload("res://ambient_drone.gd")
const Look := preload("res://skin.gd")
const PANEL_HEIGHT := 279.0    # the Drone settings page, the tallest; the panel keeps this height on every page
## Which sections of knobs each page shows. A section named on none of them lands on the last page.
const PAGES := {
	"Layer I": ["I VCO", "I VCF", "I VCF EG", "I VCA"],
	"Layer II": ["II VCO", "II VCF", "II VCF EG", "II VCA"],
	"Tone": ["Output", "Master", "Feet", "I Feet", "II Feet", "Unison", "VCO", "Analog"],
	"Movement": ["I PWM", "II PWM", "Sub Osc", "Tremolo", "Pan"],
	"Touch": ["I Touch", "II Touch", "Touch", "Portamento", "Foot Pedals"],
	"Keyboard": ["Keyboard Control", "Voice Variation"],
	"Effects": ["Chorus", "Delay", "Reverb", "Ring Modulator"],
}
const ARP_ROW := "Arpeggiator"         # has its own row above the pages
const SHORTER := ["VCO ", "VCF ", "VCA ", "PWM ", "KBD ", "Vary ", "Delay ", "Reverb ", "Chorus ", "Arp ", "Ring ", "Tremolo ", "Auto-Pan "]

var synth: Object
var drone: Node                         # ambient_drone.gd, or null
var state: Node                         # the shared MusicState, so the drone and the keys stay in one key
var sounds_dir := "user://sounds"      # your own sounds, one file each, named after the sound
var drone_page: Control
var layer_pages := {}                   # "Layers" and "Rhythm"
const DRONE_PAGES := ["Drone settings", "Layers", "Rhythm"]

signal typing                           # a dialog is taking the keyboard: held notes will not hear their release

var _sliders := {}                      # knob number -> its slider, for the page on show
var _presets: OptionButton
var _readout: Label
var _strip: HBoxContainer
var _tabs := {}
var _sounds: Array = []
var _arp_modes: Array[Button] = []
var _arp_rate: OptionButton
var _arp_octaves: OptionButton
var _arp_gate: HSlider
var _drone_button: Button
var _sections := {}                     # section -> the numbers of its knobs
var _number := {}                       # knob name -> number
var _delete_button: Button
var _name_dialog: ConfirmationDialog
var _name_field: LineEdit
var _name_note: Label
var _delete_dialog: ConfirmationDialog


func _ready() -> void:
	for i in synth.get_param_count():
		var info: Dictionary = synth.get_param_info(i)
		_number[info.name] = i
		if not _sections.has(info.section):
			_sections[info.section] = []
		_sections[info.section].append(i)

	theme = Look.theme()
	var room := StyleBoxEmpty.new()
	room.set_content_margin_all(10)
	add_theme_stylebox_override("panel", room)
	Look.metal(self, Look.CHASSIS, 0.10)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 6)
	add_child(box)
	var header := _row(box)
	_label(header, "Sound")
	_sounds = Array(synth.get_preset_names()) + [Drone.DEEP]    # every ready-made name: none may be saved over
	_presets = _option(header, [], -1, _on_preset)
	if drone:
		_drone_button = _button(header, "Play drone", func(): play_drone(not drone.playing))
		_drone_button.custom_minimum_size.x = 110
	_button(header, "Save", ask_name)
	_delete_button = _button(header, "Delete", ask_delete)
	_readout = _label(header, "")
	var gap := Control.new()    # pushes the name to the top right corner
	gap.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	gap.mouse_filter = Control.MOUSE_FILTER_IGNORE
	header.add_child(gap)
	var logo := TextureRect.new()
	logo.name = "Logo"
	logo.texture = Look.logo()
	logo.stretch_mode = TextureRect.STRETCH_KEEP_CENTERED
	header.add_child(logo)
	_add_dialogs()
	list_sounds(Drone.SOUNDS["Pads"][0])

	_add_arpeggio(_row(box))

	var tabs := _row(box)
	tabs.add_theme_constant_override("separation", 2)
	var group := ButtonGroup.new()
	for page in PAGES.keys() + (DRONE_PAGES if drone else []):
		var tab := _button(tabs, page, show_page.bind(page))
		tab.toggle_mode = true
		tab.button_group = group
		tab.custom_minimum_size.x = 92
		_tabs[page] = tab

	_strip = _row(box)
	_strip.add_theme_constant_override("separation", 8)
	_strip.custom_minimum_size = Vector2(1076, 158)
	if drone:
		drone_page = load("res://drone_panel.gd").new()
		drone_page.drone = drone
		drone_page.state = state
		drone_page.wants_drone.connect(play_drone.bind(true))
		var holder := Look.plate(box)
		drone_page.custom_minimum_size = Vector2(1060, 142)
		holder.add_child(drone_page)
		drone_page.loaded.connect(_take_drone_sound)
		for page in ["Layers", "Rhythm"]:
			var added: Control = load("res://layer_pages.gd").new()
			added.drone = drone
			added.page = page
			added.wants_drone.connect(play_drone.bind(true))
			var plate := Look.plate(box)
			added.custom_minimum_size = Vector2(1060, 142)
			plate.add_child(added)
			layer_pages[page] = added
		custom_minimum_size.y = PANEL_HEIGHT    # the tallest page: nothing moves when the page changes
	show_page("Layer I")
	_load_sound(Drone.SOUNDS["Pads"][0])    # the first of the list is the sound it starts with


func show_page(page: String) -> void:
	_tabs[page].set_pressed_no_signal(true)
	_strip.visible = not DRONE_PAGES.has(page)
	if drone:
		drone_page.get_parent().visible = page == "Drone settings"
		for added in layer_pages:
			layer_pages[added].get_parent().visible = page == added
			if page == added:
				layer_pages[added].refresh()
		if page == "Drone settings":
			drone_page.refresh()
	if DRONE_PAGES.has(page):
		return
	for column in _strip.get_children():
		_strip.remove_child(column)
		column.queue_free()
	_sliders.clear()
	var sections: Array = PAGES[page].duplicate()
	if page == PAGES.keys().back():
		var placed := []
		for list in PAGES.values():
			placed.append_array(list)
		placed.append(ARP_ROW)
		sections.append_array(_sections.keys().filter(func(s): return not placed.has(s)))
	for section in sections:
		if not _sections.has(section):
			continue
		var colour := Look.colour_of(section)
		var plate := Look.plate(_strip, 6)
		plate.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		var column := VBoxContainer.new()
		plate.add_child(column)
		var title := _label(column, section.to_upper())
		title.add_theme_color_override("font_color", colour)
		title.add_theme_font_override("font", Look.BOLD)
		title.add_theme_font_size_override("font_size", 12)
		title.clip_text = true    # a long name must not widen its plate
		var row := _row(column)
		row.alignment = BoxContainer.ALIGNMENT_CENTER
		row.add_theme_constant_override("separation", 0)
		for i in _sections[section]:
			_add_slider(row, i, colour)
	refresh()


## Turns a knob of the sound. A drone that is playing hears it too.
func set_knob(i: int, position: float) -> void:
	synth.set_param(i, position)
	if drone and drone.playing and synth.get_param_info(i).section != ARP_ROW:
		drone.set_knob(synth.get_param_info(i).name, position)


func choose_sound(sound: String) -> void:
	_load_sound(sound)
	if drone and drone.playing:
		_give_drone_the_sound()


## Lets the sound on the panel play by itself.
func play_drone(on: bool) -> void:
	if drone == null or on == drone.playing:
		return
	if on:
		_give_drone_the_sound()
		drone.start()
	else:
		drone.stop()
	_drone_button.text = "Stop drone" if drone.playing else "Play drone"
	_readout.text = ""


## The arpeggiator, for the keys, numbered as the knob is: 0 off, 1 up, 2 down, 3 up-down, 4 as played, 5 random.
func set_arpeggio(mode: int) -> void:
	synth.set_param(_number["Arp Mode"], mode / 5.0)
	_show_arpeggio()


func _add_arpeggio(row: HBoxContainer) -> void:
	synth.set_param(_number["Arp Octaves"], 1.0 / 3.0)    # two octaves, so that one held key already makes a pattern
	_label(row, "Arpeggio")
	var modes := _row(row)
	modes.add_theme_constant_override("separation", 2)
	var group := ButtonGroup.new()
	for mode in 6:
		var button := _button(modes, synth.get_param_text(_number["Arp Mode"], mode / 5.0), set_arpeggio.bind(mode))
		button.toggle_mode = true
		button.button_group = group
		_arp_modes.append(button)
	_label(row, "Rate")
	var rates := range(9).map(func(i): return synth.get_param_text(_number["Arp Rate"], i / 8.0))
	_arp_rate = _option(row, rates, 0, func(i): synth.set_param(_number["Arp Rate"], i / 8.0))
	_label(row, "Octaves")
	_arp_octaves = _option(row, ["1", "2", "3", "4"], 0, func(i): synth.set_param(_number["Arp Octaves"], i / 3.0))
	_label(row, "Gate")
	_arp_gate = HSlider.new()
	_arp_gate.max_value = 1.0
	_arp_gate.step = 0.01
	_arp_gate.custom_minimum_size.x = 120
	_arp_gate.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_arp_gate.focus_mode = Control.FOCUS_NONE
	_arp_gate.value_changed.connect(func(v: float):
		synth.set_param(_number["Arp Gate"], v)
		_readout.text = "Gate:  %s" % synth.get_param_text(_number["Arp Gate"], v))
	row.add_child(_arp_gate)


func _show_arpeggio() -> void:
	var mode := roundi(synth.get_param(_number["Arp Mode"]) * 5.0)
	for i in _arp_modes.size():
		_arp_modes[i].set_pressed_no_signal(i == mode)
	_arp_rate.select(roundi(synth.get_param(_number["Arp Rate"]) * 8.0))
	_arp_octaves.select(roundi(synth.get_param(_number["Arp Octaves"]) * 3.0))
	_arp_gate.set_value_no_signal(synth.get_param(_number["Arp Gate"]))


func _load_sound(sound: String) -> void:
	_readout.text = ""
	if sound == Drone.DEEP:       # the drone's own sound: not in the engine, so it is put together here
		synth.load_preset(Drone.DEEP_FROM)
		for knob in Drone.DEEP_KNOBS:
			synth.set_param(_number[knob], Drone.DEEP_KNOBS[knob])
	elif _sounds.has(sound):
		synth.load_preset(sound)
	elif not _load_own(sound):
		_readout.text = "Could not load %s" % sound
		return
	_show_sound(sound)
	refresh()


func _give_drone_the_sound() -> void:
	for i in synth.get_param_count():
		var info: Dictionary = synth.get_param_info(i)
		if info.section != ARP_ROW:    # the drone's held notes must not be broken up
			drone.set_knob(info.name, synth.get_param(i))


## After drone settings are loaded, the panel shows the drone's sound, so that starting it does not undo them.
func _take_drone_sound() -> void:
	for i in synth.get_param_count():
		var info: Dictionary = synth.get_param_info(i)
		if info.section != ARP_ROW:
			synth.set_param(i, drone.get_knob(info.name))
	refresh()


## Moves the sliders to where the knobs are.
func refresh() -> void:
	for i in _sliders:
		_sliders[i].set_value_no_signal(synth.get_param(i))
		_sliders[i].tooltip_text = synth.get_param_text(i, _sliders[i].value)
	_show_arpeggio()


## Your own sounds, by name.
func own_sounds() -> Array:
	var names := []
	if DirAccess.dir_exists_absolute(sounds_dir):
		for file in DirAccess.get_files_at(sounds_dir):
			if file.get_extension() == "json":
				names.append(file.get_basename())
	names.sort_custom(func(a, b): return a.naturalnocasecmp_to(b) < 0)
	return names


## Fills the list: the ready-made sounds, then your own.
func list_sounds(chosen := "") -> void:
	_presets.clear()
	for kind in Drone.SOUNDS:
		_presets.add_separator(kind)
		for sound in Drone.SOUNDS[kind]:
			_presets.add_item(sound)
	var own := own_sounds()
	if not own.is_empty():
		_presets.add_separator("Your sounds")
		for sound in own:
			_presets.add_item(sound)
	_show_sound(chosen)


## Keeps the knobs as they are under this name, replacing your own sound of the same name. Returns the name it was saved
## under, or "" if it could not be: no name, a ready-made sound's name, or the file could not be written.
func save_sound(typed: String) -> String:
	var sound_name := _file_name(typed)
	if sound_name == "" or _is_ready_made(sound_name):
		return ""
	var sound := {}
	for i in synth.get_param_count():
		var info: Dictionary = synth.get_param_info(i)
		sound[info.section + " / " + info.name] = synth.get_param(i)
	DirAccess.make_dir_recursive_absolute(sounds_dir)
	var old := _own_named(sound_name)
	if old != "" and old != sound_name:    # only the capitals differ
		DirAccess.rename_absolute(_path(old), _path(sound_name))
	var file := FileAccess.open(_path(sound_name), FileAccess.WRITE)
	if file == null:
		_readout.text = "Could not save"
		return ""
	file.store_string(JSON.stringify(sound, "\t"))
	file.close()
	list_sounds(sound_name)
	_readout.text = "Saved"
	return sound_name


func delete_sound(sound: String) -> void:
	if not own_sounds().has(sound) or DirAccess.remove_absolute(_path(sound)) != OK:
		_readout.text = "Could not delete"
		return
	list_sounds()    # the knobs stay as they are, under no name
	_readout.text = "Deleted %s" % sound


func ask_name() -> void:
	typing.emit()
	var current := _presets.text
	_name_field.text = current if own_sounds().has(current) else ""
	_check_name(_name_field.text)
	_name_dialog.popup_centered()
	_name_field.grab_focus()
	_name_field.select_all()


func ask_delete() -> void:
	typing.emit()
	_delete_dialog.dialog_text = "Delete \"%s\"?" % _presets.text
	_delete_dialog.popup_centered()


func _add_dialogs() -> void:
	_name_dialog = ConfirmationDialog.new()
	_name_dialog.title = "Save sound"
	var box := VBoxContainer.new()
	_name_dialog.add_child(box)
	_name_field = LineEdit.new()
	_name_field.placeholder_text = "Name"
	_name_field.max_length = 24    # a longer one would widen the panel
	_name_field.custom_minimum_size.x = 300
	_name_field.text_changed.connect(_check_name)
	box.add_child(_name_field)
	_name_note = _label(box, "")
	_name_dialog.register_text_enter(_name_field)
	_name_dialog.confirmed.connect(func(): save_sound(_name_field.text))
	add_child(_name_dialog)
	_delete_dialog = ConfirmationDialog.new()
	_delete_dialog.title = "Delete sound"
	_delete_dialog.ok_button_text = "Delete"
	_delete_dialog.confirmed.connect(func(): delete_sound(_presets.text))
	add_child(_delete_dialog)


func _check_name(typed: String) -> void:
	var sound_name := _file_name(typed)
	var taken := _is_ready_made(sound_name)
	var replaces := _own_named(sound_name) != ""
	_name_note.text = "A ready-made sound has that name" if taken else ("Replaces your sound of that name" if replaces else " ")
	_name_dialog.ok_button_text = "Replace" if replaces else "Save"
	_name_dialog.get_ok_button().disabled = sound_name == "" or taken


func _load_own(sound: String) -> bool:
	var saved = JSON.parse_string(FileAccess.get_file_as_string(_path(sound))) if FileAccess.file_exists(_path(sound)) else null
	if not saved is Dictionary:
		return false
	for i in synth.get_param_count():
		var info: Dictionary = synth.get_param_info(i)
		var value = saved.get(info.section + " / " + info.name)
		if value is float:    # a knob that did not exist when the sound was saved keeps its setting
			synth.set_param(i, value)
	return true


## A typed name as a file can be called.
func _file_name(typed: String) -> String:
	return typed.strip_edges().lstrip(".").validate_filename().strip_edges()


func _path(sound: String) -> String:
	return sounds_dir.path_join(sound + ".json")


func _is_ready_made(sound_name: String) -> bool:
	return _sounds.any(func(s): return s.nocasecmp_to(sound_name) == 0)


## Your own sound of this name, whatever its capitals (Mac and Windows file names ignore them), or "".
func _own_named(sound_name: String) -> String:
	for sound in own_sounds():
		if sound.nocasecmp_to(sound_name) == 0:
			return sound
	return ""


## Shows this name in the list ("" or unknown: none), and whether it can be deleted.
func _show_sound(sound: String) -> void:
	var at := -1
	for i in _presets.item_count:
		if not _presets.is_item_separator(i) and _presets.get_item_text(i) == sound:
			at = i
	_presets.select(at)
	_delete_button.disabled = at < 0 or _sounds.has(sound)


func _add_slider(parent: Control, index: int, color: Color) -> void:
	var text: String = synth.get_param_info(index).name.trim_prefix("II ").trim_prefix("I ")
	for start in SHORTER:
		if text.begins_with(start):
			text = text.trim_prefix(start)
			break
	var column := VBoxContainer.new()
	parent.add_child(column)
	var slider := VSlider.new()
	slider.max_value = 1.0
	slider.step = 0.001
	slider.custom_minimum_size = Vector2(42, 84)
	slider.focus_mode = Control.FOCUS_NONE
	Look.colour_slider(slider, color)
	slider.value_changed.connect(func(v: float):
		set_knob(index, v)
		var shown: String = synth.get_param_text(index, v)
		slider.tooltip_text = shown
		_readout.text = "%s:  %s" % [synth.get_param_info(index).name, shown])
	column.add_child(slider)
	var label := _label(column, text.replace(" ", "\n"))
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	label.add_theme_font_size_override("font_size", 10)
	label.add_theme_constant_override("line_spacing", -2)
	_sliders[index] = slider


func _on_preset(index: int) -> void:
	choose_sound(_presets.get_item_text(index))


# No control may take the keyboard: A S D F ... must keep playing.

func _row(parent: Control) -> HBoxContainer:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 10)
	parent.add_child(row)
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


func _option(parent: Control, items: Array, chosen: int, action: Callable) -> OptionButton:
	var option := OptionButton.new()
	option.focus_mode = Control.FOCUS_NONE
	for item in items:
		option.add_item(item)
	option.select(chosen)
	option.item_selected.connect(action)
	parent.add_child(option)
	return option
