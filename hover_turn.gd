# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
# GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
extends Node
## Scrolling turns the slider under the mouse, without a click: a mouse wheel, or a Surface Dial through its app.
## Godot's own sliders move one step per scroll whatever its size, which is far too little here.

## How much of a slider's range one unit of scrolling turns. On a Mac, Godot counts a point as 0.03 units, so this makes
## 1800 points the whole range, as in the plug-in.
@export var range_per_unit := 1.0 / 54.0

var _slider: Slider
var _at := 0.0       # where it would be without the slider's own steps
var _left := 0.0     # the value it was left at; when that has changed since, start again from the new one


func _input(event: InputEvent) -> void:
	var wheel := event as InputEventMouseButton
	if wheel == null or not wheel.button_index in [MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN]:
		return
	var slider := get_viewport().gui_get_hovered_control() as Slider
	if slider == null or not slider.editable:
		return
	get_viewport().set_input_as_handled()
	if not wheel.pressed:
		return
	if slider != _slider or slider.value != _left:
		_slider = slider
		_at = slider.ratio
	var up := 1.0 if wheel.button_index == MOUSE_BUTTON_WHEEL_UP else -1.0
	_at = clampf(_at + up * wheel.factor * range_per_unit, 0.0, 1.0)
	slider.value = lerpf(slider.min_value, slider.max_value, _at)
	_left = slider.value
