# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
# GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
extends Control
## Two octaves of a real piano seen from the front, white and black keys. It only draws them and says which one the
## mouse takes: demo.gd decides what sounds.

signal pressed(note: int)    # the mouse went down on a key
signal released              # ...and up again, wherever it was by then

const Look := preload("res://skin.gd")
const SPAN := 24               # semitones shown: C to C, two octaves up
const WHITES := 15
const BLACK := [1, 3, 6, 8, 10]
const BEFORE := [0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6]    # white keys of the octave that lie left of each note
const LEAN := {1: -0.12, 3: 0.12, 6: -0.16, 8: 0.0, 10: 0.16}    # black keys sit off centre, as on a piano
const BLACK_WIDTH := 0.6       # of a white key
const BLACK_LENGTH := 0.63

## The leftmost key, always a C.
var lowest := 48:
	set(value):
		lowest = value
		queue_redraw()
var allowed := func(_note: int) -> bool: return true    # keys it says no to are greyed out
var letters := {}              # semitones above the leftmost key -> the computer key that plays it
var held := {}:                # MIDI notes that are sounding
	set(value):
		held = value
		queue_redraw()


func is_black(note: int) -> bool:
	return BLACK.has(posmod(note, 12))


## Where a key is, in this control's own points.
func key_rect(note: int) -> Rect2:
	var white := size.x / WHITES
	var from := note - lowest
	var pitch := posmod(from, 12)
	var before: int = floori(from / 12.0) * 7 + BEFORE[pitch]
	if not is_black(note):
		return Rect2(before * white, 0, white, size.y)
	var wide := white * BLACK_WIDTH
	return Rect2(before * white - wide / 2.0 + LEAN[pitch] * wide, 0, wide, size.y * BLACK_LENGTH)


## The key under a point, or -1. The black keys lie on top.
func note_at(point: Vector2) -> int:
	for black in [true, false]:
		for note in range(lowest, lowest + SPAN + 1):
			if is_black(note) == black and key_rect(note).has_point(point):
				return note
	return -1


func _gui_input(event: InputEvent) -> void:
	var click := event as InputEventMouseButton
	if click == null or click.button_index != MOUSE_BUTTON_LEFT:
		return
	if not click.pressed:
		released.emit()
	elif note_at(click.position) >= 0:
		pressed.emit(note_at(click.position))


func _draw() -> void:
	draw_rect(Rect2(-5, -9, size.x + 10, size.y + 14), Look.DARK)    # the slot the keys sit in
	draw_rect(Rect2(-5, -9, size.x + 10, 1), Color(1, 1, 1, 0.25))
	for note in range(lowest, lowest + SPAN + 1):
		if not is_black(note):
			_draw_white(note)
	_shade(Rect2(0, 0, size.x, 8), Color(0, 0, 0, 0.45), Color(0, 0, 0, 0))    # under the lid
	for note in range(lowest, lowest + SPAN + 1):
		if is_black(note):
			_draw_black(note)


func _draw_white(note: int) -> void:
	var area := key_rect(note).grow_individual(-0.75, 0, -0.75, 0)
	var usable: bool = allowed.call(note)
	var colour := Color("ece9e0") if usable else Color("777981")
	if held.has(note):
		colour = Look.MARINE
	draw_style_box(_key_box(colour, 4), area)
	_shade(Rect2(area.position, Vector2(area.size.x, area.size.y * 0.5)), Color(0, 0, 0, 0.18), Color(0, 0, 0, 0))
	draw_rect(Rect2(area.position.x + 1, area.end.y - 6, area.size.x - 2, 1), Color(0, 0, 0, 0.18))    # the front lip
	var ink := Color(0, 0, 0, 0.75 if usable else 0.4)
	_write(area, area.end.y - 11, letters.get(note - lowest, ""), 13, ink)
	if posmod(note, 12) == 0:    # the Cs say which octave this is
		_write(area, area.end.y - 28, "C%d" % (floori(note / 12.0) - 1), 10, Color(ink, ink.a * 0.7))


func _draw_black(note: int) -> void:
	var area := key_rect(note)
	var usable: bool = allowed.call(note)
	draw_rect(Rect2(area.position + Vector2(3, 0), area.size + Vector2(0, 4)), Color(0, 0, 0, 0.28))    # its shadow
	var body := Color("0b0c10") if usable else Color("50525a")
	if held.has(note):
		body = Color("15497d")
	draw_style_box(_key_box(body, 3), area)
	var top := area.grow_individual(-2.5, 0, -2.5, -9)
	if held.has(note):
		_shade(top, Look.MARINE.darkened(0.25), Look.MARINE.darkened(0.45))
	elif usable:
		_shade(top, Color("383a44"), Color("191a20"))
	if usable:
		draw_rect(Rect2(top.position.x, top.end.y, top.size.x, 1), Color(1, 1, 1, 0.3))
	_write(area, area.end.y - 15, letters.get(note - lowest, ""), 12, Color(1, 1, 1, 0.85 if usable else 0.45))


func _key_box(colour: Color, round: int) -> StyleBoxFlat:
	var box := StyleBoxFlat.new()
	box.bg_color = colour
	box.corner_radius_bottom_left = round
	box.corner_radius_bottom_right = round
	return box


func _shade(area: Rect2, top: Color, bottom: Color) -> void:
	draw_polygon(
			PackedVector2Array([area.position, Vector2(area.end.x, area.position.y), area.end, Vector2(area.position.x, area.end.y)]),
			PackedColorArray([top, top, bottom, bottom]))


func _write(area: Rect2, baseline: float, text: String, points: int, colour: Color) -> void:
	if text:
		draw_string(Look.FONT, Vector2(area.position.x, baseline), text, HORIZONTAL_ALIGNMENT_CENTER, area.size.x, points, colour)
