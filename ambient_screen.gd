extends Control
## A screen to judge the drone by ear. The four big buttons stand in for what the astronomy app will tell it.

const MusicState := preload("res://music_state.gd")
const NOTE_NAMES := ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
const MODE_NAMES := ["ionian", "dorian", "phrygian", "lydian", "mixolydian", "aeolian", "locrian"]

var drone: Node
var _play: Button
var _now: Label
var _mode: OptionButton
var _views := {}
var _knobs: VBoxContainer                 # the list of every knob, built when first asked for
var _knob_part := "drone"


func _ready() -> void:
	var room := DisplayServer.screen_get_usable_rect().size    # taller than the project's usual window
	get_window().size = Vector2i(mini(1280, room.x), mini(860, room.y))
	get_window().move_to_center()
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var back := ColorRect.new()
	back.color = Color("14161c")
	add_child(back)
	back.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var sides := HBoxContainer.new()
	add_child(sides)
	sides.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT, Control.PRESET_MODE_MINSIZE, 16)
	var main := ScrollContainer.new()     # scrolls if the window is made small
	main.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	main.size_flags_stretch_ratio = 0.6
	main.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	sides.add_child(main)
	var centre := CenterContainer.new()
	centre.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	centre.size_flags_vertical = Control.SIZE_EXPAND_FILL
	main.add_child(centre)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 12)
	box.custom_minimum_size.x = 460
	centre.add_child(box)

	if not ClassDB.class_exists("SynthStream"):
		_label(box, "The synth engine has not been built on this computer yet.")
		return
	drone = load("res://ambient_drone.gd").new()
	add_child(drone)
	drone.note_started.connect(_on_note)

	_label(box, "Where is the app looking?")
	var row := GridContainer.new()
	row.columns = 2
	box.add_child(row)
	var group := ButtonGroup.new()
	for name in drone.views:
		var button := Button.new()
		button.text = drone.views[name].title
		button.toggle_mode = true
		button.button_group = group
		button.button_pressed = name == drone.view
		button.custom_minimum_size = Vector2(0, 44)
		button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		button.pressed.connect(_show_view.bind(name))
		row.add_child(button)
		_views[name] = button

	_play = Button.new()
	_play.custom_minimum_size = Vector2(0, 48)
	_play.pressed.connect(_toggle)
	box.add_child(_play)

	var grid := GridContainer.new()
	grid.columns = 2
	grid.add_theme_constant_override("h_separation", 24)
	grid.add_theme_constant_override("v_separation", 10)
	box.add_child(grid)
	var sounds: Array = Array(drone.drone.get_preset_names())
	var drone_sounds: Array = [drone.DEEP] + sounds
	_choice(grid, "Drone sound", drone_sounds, drone_sounds.find(drone.drone_sound), func(i): _change_sound(drone.set_drone_sound, drone_sounds[i]))
	_choice(grid, "Arpeggio sound", sounds, sounds.find(drone.arp_sound), func(i): _change_sound(drone.set_arp_sound, sounds[i]))
	_mode = _choice(grid, "Mode of this view", MODE_NAMES, 0, _set_mode)
	_choice(grid, "Home note", NOTE_NAMES, posmod(drone.home_note, 12), func(i): drone.set_home(36 + i))
	_slider(grid, "Speed", 0.5, 2.0, drone.pace, func(v): drone.pace = v)
	_slider(grid, "Drone volume", -30.0, 6.0, drone.drone_db, func(v): drone.drone_db = v)
	_slider(grid, "Arpeggio volume", -30.0, 6.0, drone.arp_db, func(v): drone.arp_db = v)
	_slider(grid, "Bell volume", -30.0, 6.0, drone.bell_db, func(v): drone.bell_db = v)

	_choice(grid, "Gliding", ["as the view likes", "always", "never"], drone.gliding, func(i): drone.gliding = i)
	_slider(grid, "Glide length", 0.5, 3.0, drone.glide_length, func(v): drone.glide_length = v)
	_slider(grid, "Phaser speed", 0.25, 4.0, drone.phaser_speed, func(v): drone.phaser_speed = v)
	_slider(grid, "Phaser strength", 0.1, 0.9, drone.phaser_strength, func(v): drone.phaser_strength = v)

	var switches := HBoxContainer.new()
	switches.add_theme_constant_override("separation", 32)
	box.add_child(switches)
	var phaser := CheckButton.new()
	phaser.text = "Phaser"
	phaser.button_pressed = drone.phaser
	phaser.toggled.connect(func(on): drone.phaser = on)
	switches.add_child(phaser)
	var melody := CheckButton.new()
	melody.text = "Melody on top"
	melody.button_pressed = drone.melody
	melody.toggled.connect(func(on): drone.melody = on)
	switches.add_child(melody)
	var bells := CheckButton.new()
	bells.text = "Bells now and then"
	bells.button_pressed = drone.bells
	bells.toggled.connect(func(on): drone.bells = on)
	switches.add_child(bells)
	var buttons := HBoxContainer.new()
	box.add_child(buttons)
	var now := Button.new()
	now.text = "Play a note now"
	now.pressed.connect(func(): drone.note_now())
	now.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	buttons.add_child(now)
	var strike := Button.new()
	strike.text = "Ring the bell"
	strike.pressed.connect(func(): drone.ring_bell())
	strike.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	buttons.add_child(strike)
	var all := Button.new()
	all.text = "All knobs"
	all.toggle_mode = true
	all.toggled.connect(func(on): _show_knobs(sides, on))
	all.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	buttons.add_child(all)
	_now = _label(box, "")

	_show_view(drone.view)
	_toggle()


func _show_knobs(beside: Control, on: bool) -> void:
	if _knobs == null:
		var column := VBoxContainer.new()
		column.name = "Knobs"
		column.custom_minimum_size.x = 660
		column.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		beside.add_child(column)
		var which := OptionButton.new()
		which.add_item("Knobs of the drone")
		which.add_item("Knobs of the arpeggios")
		which.item_selected.connect(_knobs_of)
		column.add_child(which)
		_label(column, "Left: where a knob rests. Right: how far it moves, shape, seconds.")
		var scroll := ScrollContainer.new()
		scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
		scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
		column.add_child(scroll)
		_knobs = VBoxContainer.new()
		_knobs.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		scroll.add_child(_knobs)
		_fill_knobs()
	_knobs.get_parent().get_parent().visible = on


func _knobs_of(index: int) -> void:
	_knob_part = "drone" if index == 0 else "arp"
	_fill_knobs()


## One row per knob: its name, where it rests, the value that means, and how far it sways on its own.
func _fill_knobs() -> void:
	for child in _knobs.get_children():
		child.queue_free()
	var synth: AudioStream = drone.drone if _knob_part == "drone" else drone.arp
	var section := ""
	for i in synth.get_param_count():
		var info: Dictionary = synth.get_param_info(i)
		if info.section != section:
			section = info.section
			var title := _label(_knobs, section)
			title.add_theme_color_override("font_color", Color("6fb8ff"))
		var row := HBoxContainer.new()
		_knobs.add_child(row)
		_label(row, info.name).custom_minimum_size.x = 140
		var part := _knob_part
		var value := Label.new()
		var move := func(position: float):
			drone.set_knob(info.name, position, part)
			value.text = synth.get_param_text(i, position)
		var slider := _small_slider(row, drone.get_knob(info.name, part), 1.0, 0.001, move)
		slider.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		slider.custom_minimum_size.x = 90
		value.text = synth.get_param_text(i, slider.value)
		value.custom_minimum_size.x = 70
		row.add_child(value)
		_add_wave(row, info.name, part)


## How far the knob moves by itself, in what shape, and how many seconds one swing takes.
func _add_wave(row: HBoxContainer, knob: String, part: String) -> void:
	var has: Array = drone.get_sway(knob, part)
	var depth := HSlider.new()
	var shape := OptionButton.new()
	var seconds := SpinBox.new()
	var apply := func(_unused = null): drone.sway_knob(knob, depth.value, seconds.value, drone.WAVES[shape.selected], part)
	depth.max_value = 0.4
	depth.step = 0.01
	depth.value = has[0]
	depth.custom_minimum_size.x = 56
	depth.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	for item in drone.WAVES:
		shape.add_item(item)
	shape.select(drone.WAVES.find(has[2]))
	seconds.min_value = 0.5
	seconds.max_value = 300.0
	seconds.step = 0.5
	seconds.value = has[1]
	seconds.suffix = "s"
	for control in [depth, shape, seconds]:
		row.add_child(control)
	depth.value_changed.connect(apply)
	shape.item_selected.connect(apply)
	seconds.value_changed.connect(apply)


func _small_slider(parent: Control, value: float, top: float, step: float, action: Callable) -> HSlider:
	var slider := HSlider.new()
	slider.max_value = top
	slider.step = step
	slider.value = value
	slider.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	slider.value_changed.connect(action)
	parent.add_child(slider)
	return slider


func _show_view(name: String) -> void:
	drone.set_view(name)
	_mode.select(MODE_NAMES.find(drone.views[name].mode))


func _change_sound(change: Callable, sound: String) -> void:
	change.call(sound)
	if _knobs != null:
		_fill_knobs()


## A mode tried here is kept for that view until the app is closed.
func _set_mode(index: int) -> void:
	drone.set_mode(MODE_NAMES[index])


func _toggle() -> void:
	if drone.playing:
		drone.stop()
	else:
		drone.start()
	_play.text = "Stop" if drone.playing else "Play"


func _on_note(note: int, part: String) -> void:
	if part != "arp":
		_now.text = "%s: %s%d" % [part.capitalize(), NOTE_NAMES[note % 12], note / 12 - 1]


func _label(parent: Control, text: String) -> Label:
	var label := Label.new()
	label.text = text
	parent.add_child(label)
	return label


func _choice(grid: GridContainer, title: String, items: Array, chosen: int, action: Callable) -> OptionButton:
	_label(grid, title)
	var option := OptionButton.new()
	for item in items:
		option.add_item(item)
	option.select(chosen)
	option.item_selected.connect(action)
	option.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	grid.add_child(option)
	return option


func _slider(grid: GridContainer, title: String, low: float, high: float, value: float, action: Callable) -> void:
	_label(grid, title)
	var slider := HSlider.new()
	slider.min_value = low
	slider.max_value = high
	slider.step = 0.05
	slider.value = value
	slider.value_changed.connect(action)
	slider.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	grid.add_child(slider)
