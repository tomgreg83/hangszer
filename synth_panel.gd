extends PanelContainer
## The synth's controls: one upright slider per knob, grouped and coloured by section, plus ready-made sounds and
## Save / Load. Set `synth` (a SynthStream) before adding this to the scene. It builds itself from the engine's own
## list of knobs. For now it shows layer 1 only (the sections in COLORS); ready-made sounds and Save / Load cover
## every knob.

const COLORS := {"I VCO": Color("e8b060"), "I VCF": Color("62c4b6"), "I VCF EG": Color("e07a86"), "I VCA": Color("a898e0")}
const LAYER_KNOBS := 19    # layer 1 is the first knobs on the list; a slider's place here is also its knob's number

var synth: Object
var save_path := "user://my_synth.json"

var _sliders: Array[VSlider] = []
var _presets: OptionButton
var _readout: Label


func _ready() -> void:
	var box := VBoxContainer.new()
	add_child(box)

	var header := HBoxContainer.new()
	header.add_theme_constant_override("separation", 12)
	box.add_child(header)
	var presets_label := Label.new()
	presets_label.text = "Presets"
	header.add_child(presets_label)
	_presets = OptionButton.new()
	_presets.focus_mode = Control.FOCUS_NONE    # no control may take the keyboard: A S D F ... must keep playing
	for preset_name in synth.get_preset_names():
		_presets.add_item(preset_name)
	_presets.item_selected.connect(_on_preset)
	header.add_child(_presets)
	for entry in [["Save", save], ["Load", load_saved]]:
		var b := Button.new()
		b.text = entry[0]
		b.focus_mode = Control.FOCUS_NONE
		b.pressed.connect(entry[1])
		header.add_child(b)
	_readout = Label.new()
	header.add_child(_readout)

	var strip := HBoxContainer.new()
	strip.add_theme_constant_override("separation", 18)
	box.add_child(strip)
	var row: HBoxContainer
	var section := ""
	for i in LAYER_KNOBS:
		var info: Dictionary = synth.get_param_info(i)
		if info.section != section:
			section = info.section
			row = _add_section(strip, section)
		_sliders.append(_add_slider(row, i, info.name.trim_prefix(section.trim_suffix(" EG") + " "), COLORS[section]))
	refresh()


## Moves the sliders to where the synth's knobs are.
func refresh() -> void:
	for i in _sliders.size():
		_sliders[i].set_value_no_signal(synth.get_param(i))
		_sliders[i].tooltip_text = synth.get_param_text(i, _sliders[i].value)


func save() -> void:
	var sound := {}
	for i in synth.get_param_count():
		var info: Dictionary = synth.get_param_info(i)
		sound[info.section + " / " + info.name] = synth.get_param(i)
	sound["preset"] = _presets.text    # the preset it started from
	var file := FileAccess.open(save_path, FileAccess.WRITE)
	if file == null:
		_readout.text = "Could not save"
		return
	file.store_string(JSON.stringify(sound, "\t"))
	_readout.text = "Saved"


func load_saved() -> void:
	var sound = JSON.parse_string(FileAccess.get_file_as_string(save_path)) if FileAccess.file_exists(save_path) else null
	if not sound is Dictionary:
		_readout.text = "No saved sound found"
		return
	for i in synth.get_param_count():
		var info: Dictionary = synth.get_param_info(i)
		var value = sound.get(info.section + " / " + info.name)
		if value is float:    # a knob that did not exist when the sound was saved keeps its setting
			synth.set_param(i, value)
	_presets.select(Array(synth.get_preset_names()).find(sound.get("preset")))    # -1: shows none
	refresh()
	_readout.text = "Loaded"


func _add_section(parent: Control, title: String) -> HBoxContainer:
	var column := VBoxContainer.new()
	parent.add_child(column)
	var label := Label.new()
	label.text = title
	label.add_theme_color_override("font_color", COLORS[title])
	column.add_child(label)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 2)
	column.add_child(row)
	return row


func _add_slider(parent: Control, index: int, text: String, color: Color) -> VSlider:
	var column := VBoxContainer.new()
	parent.add_child(column)
	var slider := VSlider.new()
	slider.max_value = 1.0
	slider.step = 0.001
	slider.custom_minimum_size = Vector2(50, 110)
	slider.focus_mode = Control.FOCUS_NONE
	slider.modulate = color
	slider.value_changed.connect(func(v: float):
		synth.set_param(index, v)
		var shown: String = synth.get_param_text(index, v)
		slider.tooltip_text = shown
		_readout.text = "%s:  %s" % [text, shown])
	column.add_child(slider)
	var label := Label.new()
	label.text = text.replace(" ", "\n")
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	label.add_theme_font_size_override("font_size", 11)
	label.custom_minimum_size = Vector2(50, 32)
	column.add_child(label)
	return slider


func _on_preset(index: int) -> void:
	synth.load_preset(_presets.get_item_text(index))
	refresh()
	_readout.text = ""
