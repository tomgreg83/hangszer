# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
# GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
extends VBoxContainer
## The "Layers" or "Rhythm" page of the synth panel: what the view that is up adds to the drone. Set `drone` and `page`
## before adding it, and call refresh() when it is shown.

signal wants_drone                       # something was switched on: it should be heard

const Look := preload("res://skin.gd")

var drone: Node
var page := "Layers"

var _place: Label
var _shown: Array[Callable] = []         # each puts one control where its setting is
var _grid := {}                          # row -> its sixteen buttons
var _pattern: OptionButton


func _ready() -> void:
	add_theme_constant_override("separation", 4)
	if page == "Layers":
		_layers()
	else:
		_rhythm()
	refresh()


func refresh() -> void:
	_place.text = drone.views[drone.view].title.to_upper()
	for show in _shown:
		show.call()


func _layers() -> void:
	var top := _row()
	_place = _title(top)
	_check(top, "Melody", func(): return drone.melody, func(on): drone.melody = on)
	var sounds: Array = [""] + drone.OWN.keys() + Array(drone.drone.get_preset_names())
	var melody := _option(top, sounds.map(func(s): return s if s != "" else "as the drone"), func(i): _choose("melody_sound", sounds[i]))
	_shown.append(func(): melody.select(sounds.find(drone.get_setting("melody_sound"))))
	_setting_slider(top, "Level", "melody_db", -30.0, 3.0)
	_setting_slider(top, "Bass harmony", "harmony", 0.0, 1.0)
	_setting_check(top, "Bass stays home", "pedal")

	var low := _row()
	_setting_check(low, "Rumble", "rumble")
	_setting_slider(low, "Level", "rumble_db", -30.0, 0.0)
	_setting_check(low, "Great gong", "gong")
	_setting_slider(low, "Level", "gong_db", -30.0, 0.0)
	_label(low, "every")
	var bars := [2, 4, 8, 16, 32]
	var every := _option(low, bars.map(func(n): return "%d bars" % n), func(i): _choose("gong_bars", bars[i]))
	_shown.append(func(): every.select(bars.find(drone.get_setting("gong_bars"))))
	_button(low, "Strike", func(): drone.strike_gong())

	var more := _row()
	_check(more, "Bells", func(): return drone.bells, func(on): drone.bells = on)
	_button(more, "Ring", func(): drone.ring_bell())
	_setting_slider(more, "Sweep depth", "sweep_depth", 0.0, 2.0)
	_setting_slider(more, "Sweep speed", "sweep_speed", 0.25, 4.0)


func _rhythm() -> void:
	var top := _row()
	_place = _title(top)
	_setting_check(top, "Rhythm", "rhythm")
	var bar := _option(top, ["3 beats", "4 beats"], func(i): _choose("bar", 3 + i))
	_shown.append(func():
		bar.select(drone.get_setting("bar") - 3)
		_show_grid())
	_setting_slider(top, "Tempo", "tempo", 40.0, 140.0, 1.0)
	_pattern = _option(top, drone.PATTERNS.keys() + ["Own"], func(i): _set_pattern(i))
	_setting_slider(top, "Level", "rhythm_db", -30.0, 0.0)
	_setting_slider(top, "Echo", "echo", 0.0, 0.8)
	_setting_slider(top, "Starts after", "after", 0.0, 180.0, 1.0)
	_shown.append(_show_pattern)

	var names := { "deep": "Deep hit", "drum": "Soft drum", "shaker": "Shaker", "pulse": "Pulse" }
	for row_name in drone.ROWS:
		var row := _row()
		row.add_theme_constant_override("separation", 3)
		var label := _label(row, names[row_name])
		label.custom_minimum_size.x = 80
		label.add_theme_font_size_override("font_size", 12)
		_grid[row_name] = []
		for i in 16:
			if i % 4 == 0 and i > 0:
				var gap := Control.new()
				gap.custom_minimum_size.x = 6
				row.add_child(gap)
			var cell := _cell()
			row.add_child(cell)
			cell.toggled.connect(func(_on): _write(row_name))
			_grid[row_name].append(cell)
	_shown.append(_show_grid)
	drone.stepped.connect(_on_step)


func _cell() -> Button:
	var cell := Button.new()
	cell.toggle_mode = true
	cell.focus_mode = Control.FOCUS_NONE
	cell.custom_minimum_size = Vector2(46, 19)
	var colours := { "normal": Color(0, 0, 0, 0.35), "hover": Color(1, 1, 1, 0.12), "pressed": Look.OCHRE, "hover_pressed": Look.OCHRE.lightened(0.15) }
	for state in colours:
		var box := StyleBoxFlat.new()
		box.bg_color = colours[state]
		box.set_corner_radius_all(3)
		cell.add_theme_stylebox_override(state, box)
	return cell


func _on_step(step: int) -> void:
	if not is_visible_in_tree():
		return
	for row_name in _grid:
		for i in 16:
			_grid[row_name][i].self_modulate = Color(1.6, 1.8, 2.2) if i == step else Color.WHITE


func _write(row_name: String) -> void:
	drone.set_setting(row_name, "".join(_grid[row_name].map(func(c): return "x" if c.button_pressed else ".")))
	_show_pattern()


func _show_grid() -> void:
	for row_name in _grid:
		var pattern: String = drone.get_setting(row_name)
		for i in 16:
			_grid[row_name][i].set_pressed_no_signal(i < pattern.length() and pattern[i] == "x")
			_grid[row_name][i].modulate.a = 1.0 if i < drone.get_setting("bar") * 4 else 0.25


## The name of the ready pattern the grid holds, or "Own".
func _show_pattern() -> void:
	var chosen: int = drone.PATTERNS.size()
	var names: Array = drone.PATTERNS.keys()
	for n in names.size():
		if drone.ROWS.all(func(r): return drone.get_setting(r) == drone.PATTERNS[names[n]][r]):
			chosen = n
	_pattern.select(chosen)


func _set_pattern(i: int) -> void:
	if i >= drone.PATTERNS.size():
		return
	var pattern: Dictionary = drone.PATTERNS.values()[i]
	for row_name in pattern:
		drone.set_setting(row_name, pattern[row_name])
	_show_grid()
	wants_drone.emit()


func _choose(key: String, value) -> void:
	drone.set_setting(key, value)
	wants_drone.emit()


# No control may take the keyboard: A S D F ... must keep playing.

func _row() -> HBoxContainer:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 10)
	add_child(row)
	return row


func _title(parent: Control) -> Label:
	var label := _label(parent, "")
	label.custom_minimum_size.x = 120
	label.add_theme_font_override("font", Look.BOLD)
	label.add_theme_color_override("font_color", Look.MINT)
	return label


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


func _check(parent: Control, text: String, get_on: Callable, action: Callable) -> void:
	var check := CheckButton.new()
	check.text = text
	check.focus_mode = Control.FOCUS_NONE
	check.toggled.connect(func(on):
		action.call(on)
		if on:
			wants_drone.emit())
	parent.add_child(check)
	_shown.append(func(): check.set_pressed_no_signal(get_on.call()))


func _setting_check(parent: Control, text: String, key: String) -> void:
	_check(parent, text, func(): return drone.get_setting(key), func(on): drone.set_setting(key, on))


func _option(parent: Control, items: Array, action: Callable) -> OptionButton:
	var option := OptionButton.new()
	option.focus_mode = Control.FOCUS_NONE
	for item in items:
		option.add_item(item)
	option.item_selected.connect(action)
	parent.add_child(option)
	return option


func _setting_slider(parent: Control, title: String, key: String, low: float, high: float, step := 0.05) -> void:
	_label(parent, title)
	var slider := HSlider.new()
	slider.min_value = low
	slider.max_value = high
	slider.step = step
	slider.custom_minimum_size.x = 66
	slider.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	slider.focus_mode = Control.FOCUS_NONE
	parent.add_child(slider)
	slider.value_changed.connect(func(v):
		drone.set_setting(key, v)
		slider.tooltip_text = str(v))
	_shown.append(func():
		slider.set_value_no_signal(drone.get_setting(key))
		slider.tooltip_text = str(drone.get_setting(key)))
