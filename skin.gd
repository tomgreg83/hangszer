# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
# GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
extends RefCounted
## The plug-in's look for the demo: brushed metal, raised plates, turned-metal slider knobs and its three colours.
## The recipes are those of plugin/panel_art.h, so keep the two alike.

const OCHRE := Color("c9a14f")     # what makes the sound
const MINT := Color("92d6b6")      # what shapes and moves it
const MARINE := Color("3aa3ff")    # how loud it is and how it is played
const TEXT := Color("f0f1f4")
const DARK := Color("08090b")
const CHASSIS := [Color("3c3f46"), Color("1d1e23")]
const PLATE := [Color("4a4e57"), Color("2a2c32")]
const RAISED := [Color("585d68"), Color("31343b")]
const FONT := preload("res://plugin/fonts/texgyreheros-regular.otf")
const BOLD := preload("res://plugin/fonts/texgyreheros-bold.otf")
const BRUSH_SIZE := Vector2i(1280, 384)    # wider and taller than the panel, so no seam shows
const TitleArt := preload("res://title_art.gd")
const GRAIN := 0.16  # how strong the brushing is, against the plug-in's: he wants clarity, only a hint of metal

static var _brush: ImageTexture
static var _streaks := PackedFloat32Array()


## Which of the three colours a section of knobs wears.
static func colour_of(section: String) -> Color:
	for word in ["VCO", "PWM", "Unison", "Analog", "Voice Variation"]:
		if section.contains(word):
			return OCHRE
	for word in ["VCF", "Sub Osc", "Tremolo", "Pan", "Chorus", "Delay", "Reverb", "Ring"]:
		if section.contains(word):
			return MINT
	return MARINE


## Horizontal brush strokes, one number from -1 to 1 for each pixel: the same "random" ones every time.
static func streaks() -> PackedFloat32Array:
	if _streaks.is_empty():
		_streaks.resize(BRUSH_SIZE.x * BRUSH_SIZE.y)
		var noise := [0x2545F491]    # an array, so that _next() can move it on
		var row := 0.0
		var streak := 0.0
		for i in _streaks.size():
			if i % BRUSH_SIZE.x == 0:
				row = _next(noise)
				streak = _next(noise)
			streak = streak * 0.97 + _next(noise) * 0.24
			_streaks[i] = clampf(row * 0.55 + streak * 0.6 + _next(noise) * 0.12, -1.0, 1.0)
	return _streaks


static func _next(noise: Array) -> float:
	var state: int = noise[0]
	state ^= (state << 13) & 0xFFFFFFFF
	state ^= state >> 17
	state ^= (state << 5) & 0xFFFFFFFF
	noise[0] = state
	return state / 2147483648.0 - 1.0


## The streaks as light and dark to lay over a colour.
static func brush() -> ImageTexture:
	if _brush == null:
		var from := streaks()
		var bytes := PackedByteArray()
		bytes.resize(from.size() * 2)
		for i in from.size():
			bytes[i * 2] = 255 if from[i] > 0.0 else 0
			bytes[i * 2 + 1] = int(absf(from[i]) * 255.0)
		_brush = ImageTexture.create_from_image(Image.create_from_data(BRUSH_SIZE.x, BRUSH_SIZE.y, false, Image.FORMAT_LA8, bytes))
	return _brush


## Draws raised brushed metal behind a control's children: a top-to-bottom fade, the streaks, lit edges and a shadow.
static func metal(control: Control, colours: Array, strength: float) -> void:
	control.texture_repeat = CanvasItem.TEXTURE_REPEAT_ENABLED
	control.draw.connect(func():
		var size := control.size
		var shadow := StyleBoxFlat.new()
		shadow.bg_color = colours[1]
		shadow.set_corner_radius_all(3)
		shadow.shadow_color = Color(0, 0, 0, 0.32)
		shadow.shadow_size = 3
		shadow.shadow_offset = Vector2(0, 2)
		control.draw_style_box(shadow, Rect2(Vector2.ZERO, size))
		_shade(control, Rect2(Vector2.ZERO, size), colours[0], colours[1])
		control.draw_texture_rect_region(brush(), Rect2(Vector2.ZERO, size), Rect2(Vector2.ZERO, size), Color(1, 1, 1, strength * GRAIN))
		_edges(control, true))
	control.queue_redraw()


## Draws a hollow sunk into the metal behind a control's children: darker, shadowed from its upper edge, and lit
## along the lower one.
static func hollow(control: Control) -> void:
	control.texture_repeat = CanvasItem.TEXTURE_REPEAT_ENABLED
	control.draw.connect(func():
		var size := control.size
		_shade(control, Rect2(Vector2.ZERO, size), Color(0, 0, 0, 0.18), Color(0, 0, 0, 0.10))
		control.draw_texture_rect_region(brush(), Rect2(Vector2.ZERO, size), Rect2(Vector2(0, 137), size), Color(1, 1, 1, 0.06 * GRAIN))
		_shade(control, Rect2(0, 0, size.x, 7), Color(0, 0, 0, 0.24), Color(0, 0, 0, 0))
		control.draw_polygon(
				PackedVector2Array([Vector2.ZERO, Vector2(5, 0), Vector2(5, size.y), Vector2(0, size.y)]),
				PackedColorArray([Color(0, 0, 0, 0.14), Color(0, 0, 0, 0), Color(0, 0, 0, 0), Color(0, 0, 0, 0.14)]))
		_edges(control, false))
	control.queue_redraw()


static func _shade(control: Control, area: Rect2, top: Color, bottom: Color) -> void:
	control.draw_polygon(
			PackedVector2Array([area.position, Vector2(area.end.x, area.position.y), area.end, Vector2(area.position.x, area.end.y)]),
			PackedColorArray([top, top, bottom, bottom]))


## The thin light and dark edges that make a shape stand out (top and left lit) or sink in (the other way round).
static func _edges(control: Control, raised: bool) -> void:
	var size := control.size
	var upper := Color.WHITE if raised else Color.BLACK
	var lower := Color.BLACK if raised else Color.WHITE
	control.draw_rect(Rect2(2, 0, size.x - 4, 1), Color(upper, 0.34 if raised else 0.45))
	control.draw_rect(Rect2(0, 2, 1, size.y - 4), Color(upper, 0.16 if raised else 0.3))
	control.draw_rect(Rect2(2, size.y - 1, size.x - 4, 1), Color(lower, 0.7 if raised else 0.075))
	control.draw_rect(Rect2(size.x - 1, 2, 1, size.y - 4), Color(lower, 0.5 if raised else 0.041))


## A sunk part of a panel to put controls in, with room around them.
static func plate(parent: Control, inside := 8) -> PanelContainer:
	var box := PanelContainer.new()
	var room := StyleBoxEmpty.new()
	room.set_content_margin_all(inside)
	box.add_theme_stylebox_override("panel", room)
	hollow(box)
	parent.add_child(box)
	return box


## The plug-in's "GT83", cut into the metal: lit from above like the rest, so its upper edges are in shadow and its
## lower ones catch the light. `cap` is the height of the letters.
static func logo(cap := 18.0) -> ImageTexture:
	const SCALE := 3.0
	const ROOM := 2.0    # points around the letters, for the lit and shaded rims
	var size := Vector2i(ceili((TitleArt.WIDTH * cap + 2 * ROOM) * SCALE), ceili((cap + 2 * ROOM) * SCALE))
	var cover := _coverage(_outlines(cap * SCALE, Vector2(ROOM, ROOM) * SCALE), size)
	var at := func(x: int, y: int) -> float:
		return cover[y * size.x + x] if x >= 0 and y >= 0 and x < size.x and y < size.y else 0.0
	var image := Image.create_empty(size.x, size.y, false, Image.FORMAT_RGBA8)
	var step := Vector2i(2, 4)    # how far the light reaches in, in pixels: from above, a little from the left
	for y in size.y:
		var floor_colour := Color("23252c").lerp(Color("3b3e47"), y / float(size.y))
		for x in size.x:
			var inside: float = at.call(x, y)
			var above: float = at.call(x - step.x, y - step.y)
			var lit := (1.0 - inside) * above * 0.204
			var lip: float = (1.0 - inside) * at.call(x + step.x, y + step.y) * 0.28
			var rim := Color.WHITE if lit > lip else Color.BLACK
			var rim_alpha := maxf(lit, lip) * (1.0 - inside)
			var alpha := inside + rim_alpha
			if alpha <= 0.0:
				continue
			var hollow_colour := floor_colour.lerp(Color.BLACK, 0.55 * (1.0 - above))
			var colour := rim.lerp(hollow_colour, inside / alpha)
			colour.a = minf(alpha, 1.0)
			image.set_pixel(x, y, colour)
	var picture := ImageTexture.create_from_image(image)
	picture.set_size_override(Vector2i(roundi(size.x / SCALE), roundi(size.y / SCALE)))
	return picture


## The title's curves as closed outlines of straight lines, `cap` pixels high.
static func _outlines(cap: float, offset: Vector2) -> Array:
	var loops := []
	var loop := PackedVector2Array()
	for step in TitleArt.STEPS:
		var point := func(i: int) -> Vector2: return Vector2(step[i], step[i + 1]) * cap + offset
		match step[0]:
			"M":
				if not loop.is_empty():
					loops.append(loop)
				loop = PackedVector2Array([point.call(1)])
			"L":
				loop.append(point.call(1))
			"C":
				var from := loop[loop.size() - 1]
				for i in range(1, 13):
					loop.append(from.bezier_interpolate(point.call(1), point.call(3), point.call(5), i / 12.0))
			"Q":
				var from := loop[loop.size() - 1]
				for i in range(1, 9):
					var t := i / 8.0
					loop.append(from.lerp(point.call(1), t).lerp((point.call(1) as Vector2).lerp(point.call(3), t), t))
	loops.append(loop)
	return loops


## How much of each pixel the outlines cover, 0..1. Outlines turning opposite ways cut holes.
static func _coverage(loops: Array, size: Vector2i) -> PackedFloat32Array:
	const LINES := 4    # looked along per pixel row
	var cover := PackedFloat32Array()
	cover.resize(size.x * size.y)
	for line in size.y * LINES:
		var y := (line + 0.5) / LINES
		var crossings: Array[Vector2] = []    # where, and which way the outline was going
		for loop in loops:
			for i in loop.size():
				var a: Vector2 = loop[i]
				var b: Vector2 = loop[(i + 1) % loop.size()]
				if (a.y <= y) != (b.y <= y):
					crossings.append(Vector2(a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y), 1.0 if b.y > a.y else -1.0))
		crossings.sort()
		var winding := 0.0
		for i in crossings.size() - 1:
			winding += crossings[i].y
			if winding == 0.0:
				continue
			var from := crossings[i].x
			var to := crossings[i + 1].x
			for x in range(maxi(0, floori(from)), mini(size.x, ceili(to))):
				cover[(line / LINES) * size.x + x] += maxf(0.0, minf(to, x + 1.0) - maxf(from, x)) / LINES
	return cover


## A slider in a section's colour: a dark groove, filled up to its turned-metal knob.
static func colour_slider(slider: Slider, colour: Color) -> void:
	for state in ["grabber_area", "grabber_area_highlight"]:
		slider.add_theme_stylebox_override(state, _flat(colour, 2, 2))


static func theme() -> Theme:
	var theme := Theme.new()
	theme.default_font = FONT
	theme.default_font_size = 14
	theme.set_color("font_color", "Label", TEXT)

	var normal := _button(RAISED[0], RAISED[1], true)
	var hover := _button(Color("6a6f7b"), Color("3b3f47"), true)
	var pressed := _button(Color("17181c"), Color("2e3138"), false)
	for type in ["Button", "OptionButton"]:
		theme.set_stylebox("normal", type, normal)
		theme.set_stylebox("hover", type, hover)
		theme.set_stylebox("pressed", type, pressed)
		theme.set_stylebox("hover_pressed", type, pressed)
		theme.set_stylebox("disabled", type, normal)
		theme.set_stylebox("focus", type, StyleBoxEmpty.new())
		for state in ["font_color", "font_hover_color", "font_focus_color"]:
			theme.set_color(state, type, TEXT)
		theme.set_color("font_pressed_color", type, OCHRE)
		theme.set_color("font_hover_pressed_color", type, OCHRE)
		theme.set_color("font_disabled_color", type, Color(TEXT, 0.4))
	for state in ["normal", "hover", "pressed", "hover_pressed"]:
		theme.set_stylebox(state, "CheckButton", StyleBoxEmpty.new())
	theme.set_stylebox("focus", "CheckButton", StyleBoxEmpty.new())
	for state in ["font_color", "font_hover_color", "font_pressed_color", "font_hover_pressed_color"]:
		theme.set_color(state, "CheckButton", TEXT)
	theme.set_icon("checked", "CheckButton", _switch(true))
	theme.set_icon("unchecked", "CheckButton", _switch(false))

	var grabber := _knob(8.0)
	for type in ["HSlider", "VSlider"]:
		theme.set_icon("grabber", type, grabber)
		theme.set_icon("grabber_highlight", type, grabber)
		theme.set_stylebox("slider", type, _flat(DARK, 2, 2))
		theme.set_stylebox("grabber_area", type, _flat(MARINE, 2, 2))
		theme.set_stylebox("grabber_area_highlight", type, _flat(MARINE, 2, 2))

	var list := _flat(Color("25272d"), 3, 6)
	list.shadow_color = Color(0, 0, 0, 0.8)
	list.shadow_size = 8
	theme.set_stylebox("panel", "PopupMenu", list)
	theme.set_stylebox("hover", "PopupMenu", _flat(Color(MARINE, 0.35), 0, 0))
	theme.set_color("font_color", "PopupMenu", TEXT)
	theme.set_color("font_hover_color", "PopupMenu", TEXT)
	var window := _flat(Color("25272d"), 4, 0)    # the Save and Delete dialogs, title bar and all
	window.border_color = RAISED[0]
	window.set_border_width_all(1)
	window.expand_margin_top = 32
	window.shadow_color = Color(0, 0, 0, 0.8)
	window.shadow_size = 12
	theme.set_stylebox("embedded_border", "Window", window)
	theme.set_stylebox("embedded_unfocused_border", "Window", window)
	theme.set_font("title_font", "Window", BOLD)
	theme.set_color("title_color", "Window", TEXT)
	theme.set_stylebox("panel", "AcceptDialog", _flat(Color("25272d"), 0, 12))
	theme.set_stylebox("normal", "LineEdit", _flat(DARK, 3, 6))
	theme.set_stylebox("focus", "LineEdit", StyleBoxEmpty.new())
	theme.set_color("font_color", "LineEdit", TEXT)
	theme.set_stylebox("panel", "TooltipPanel", _flat(Color("25272d"), 3, 4))
	theme.set_color("font_color", "TooltipLabel", TEXT)
	return theme


static func _flat(colour: Color, radius: int, margin: int) -> StyleBoxFlat:
	var box := StyleBoxFlat.new()
	box.bg_color = colour
	box.set_corner_radius_all(radius)
	box.set_content_margin_all(margin)
	return box


## A button's face painted into a picture whose edges stay crisp when it is stretched.
static func _button(top: Color, bottom: Color, raised: bool) -> StyleBoxTexture:
	const SIZE := Vector2i(192, 32)
	var from := streaks()
	var image := Image.create_empty(SIZE.x, SIZE.y, false, Image.FORMAT_RGBA8)
	for y in SIZE.y:
		var base := top.lerp(bottom, y / float(SIZE.y - 1))
		for x in SIZE.x:
			var n := from[(y + 40) * BRUSH_SIZE.x + x]
			var colour := base.lerp(Color.WHITE if n > 0.0 else Color.BLACK, absf(n) * 0.10 * GRAIN)
			if y == 0:
				colour = colour.lerp(Color.WHITE if raised else Color.BLACK, 0.34 if raised else 0.85)
			elif y == SIZE.y - 1:
				colour = colour.lerp(Color.BLACK if raised else Color.WHITE, 0.7 if raised else 0.24)
			elif x == 0:
				colour = colour.lerp(Color.WHITE if raised else Color.BLACK, 0.16 if raised else 0.6)
			elif x == SIZE.x - 1:
				colour = colour.lerp(Color.BLACK if raised else Color.WHITE, 0.5 if raised else 0.12)
			image.set_pixel(x, y, colour)
	var box := StyleBoxTexture.new()
	box.texture = ImageTexture.create_from_image(image)
	box.set_texture_margin_all(3)
	box.content_margin_left = 9
	box.content_margin_right = 9
	box.content_margin_top = 1
	box.content_margin_bottom = 1
	return box


## A turned-metal knob seen from above: two bright fans of reflection and a bevelled rim.
static func _knob(radius: float) -> ImageTexture:
	const SCALE := 3.0
	var size := int(radius * 2 * SCALE)
	var image := Image.create_empty(size, size, false, Image.FORMAT_RGBA8)
	for y in size:
		for x in size:
			var offset := Vector2(x + 0.5, y + 0.5) / SCALE - Vector2(radius, radius)
			var away := offset.length()
			var cover := clampf((radius - away) * SCALE + 0.5, 0.0, 1.0)
			var from_light := offset.angle() + 2.356
			var fan := cos(2.0 * from_light)
			var middle := minf(away / (radius * 0.45), 1.0)
			var v := 0.74 + 0.09 * middle * (fan * fan if fan > 0 else -0.5 * fan * fan) - 0.05 * offset.y / radius
			if away > radius - 1.2:
				v = 0.62 + 0.14 * cos(from_light)
			v = clampf(v, 0.0, 1.0)
			image.set_pixel(x, y, Color(v * 0.98, v, minf(v * 1.05, 1.0), cover))
	var picture := ImageTexture.create_from_image(image)
	picture.set_size_override(Vector2i(int(radius * 2), int(radius * 2)))
	return picture


## The plug-in's two-way switch: a slot, lit when on, with a metal thumb.
static func _switch(on: bool) -> ImageTexture:
	const SCALE := 3
	var image := Image.create_empty(34 * SCALE, 18 * SCALE, false, Image.FORMAT_RGBA8)
	for y in image.get_height():
		for x in image.get_width():
			var at := Vector2(x + 0.5, y + 0.5) / SCALE
			var from_slot := at.distance_to(Vector2(clampf(at.x, 9.0, 25.0), 9.0))
			var from_thumb := at.distance_to(Vector2(25.0 if on else 9.0, 9.0))
			var colour := MARINE if on else DARK
			colour.a = clampf((9.0 - from_slot) * SCALE + 0.5, 0.0, 1.0)
			if from_thumb < 7.5:
				var shine := 0.86 - 0.03 * (at.y - 2.0)
				colour = Color(shine, shine, minf(shine * 1.05, 1.0))
			image.set_pixel(x, y, colour)
	var picture := ImageTexture.create_from_image(image)
	picture.set_size_override(Vector2i(34, 18))
	return picture
