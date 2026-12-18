# Putting GT83 into Physis (UNIVERZUM): handoff

For the session that works in the app. Written 2026-12-14 from GT83's code at `65546bf`.
GT83 is Tamas's own synth: `github.com/tomgreg83/hangszer`, branch `main`. **`ENGINE.md` there is the full guide** (every
knob and call); this page is what is needed to plug it in. **Nothing here has been tried inside the app, or on a
Windows PC with Godot.** The app's own working rules apply there: build only when told to, commit and push only when asked.

## What it is
- A synthesiser written in C++ (no samples), loaded into Godot as the class `SynthStream`.
- On top, in GDScript: an ambient drone that plays by itself and follows what the app is looking at.
- The engine makes sound and keeps time. Which notes, chords and data drive it is the app's job.

## Against the app's audio plan (`docs/PLAN_audio.md`)
The plan expects add-on folders in hangszer (`addons/...`) pulled in with `git subtree`, never edited in the app.
**Those folders do not exist yet.** For that, ask for `addons/gt83/` to be made in hangszer first. Copying files by hand
is fine for a first listen only. The plan also mentions `instrument_recipe.gd` and `recipe_panel.gd`: they are gone, the
engine's knobs replaced them.

## Files
Paths are from the Godot project folder (`godot/` in the app). `res://` is that folder.

| Take | What it is |
|---|---|
| `synth.gdextension` | Tells Godot where the library is. It expects `res://bin/`; edit its paths if put elsewhere. |
| `bin/libsynth.windows.template_debug.x86_64.dll` | The engine for Windows. Not in git: see below. |
| `ambient_drone.gd` + `music_state.gd` + `midi_file.gd` | The drone. Keep the three side by side. `layer_pages.gd` is demo only. |
| `modal_instrument.gd` (optional) | VR keys played by touch (`finger` group). It loads `res://music_state.gd` by that exact path. |

The file headers say AGPL: that binds other people. Tamas owns GT83 and may use it in Physis on any terms; leave the headers in.

Leave behind `demo.*`, `synth_panel.gd` and `drone_panel.gd`: the demo's flat screen, not made for VR.

## The Windows library
- **Easiest:** on GitHub, hangszer > Actions > the newest run > Artifacts > `gt83-windows` (needs a GitHub sign-in).
  The run for `65546bf` passed. It builds the library but never loads it into Godot.
- **Or build it** (Python, Visual Studio C++ build tools), in a clone of hangszer:
```
git clone --depth 1 --branch godot-4.5-stable https://github.com/godotengine/godot-cpp.git thirdparty/godot-cpp
pip install scons==4.11.1
scons platform=windows
```
- Only the **debug** library is listed. Running with the Godot program (as the app's Windows package does) uses it.
  A real export also needs `scons platform=windows target=template_release` and a `windows.release.x86_64` line.
  With a `--export-pack` package, expect to have to put the DLL beside the exe.
- **Quest standalone: not built.** There is no Android library. Without one the app must still start: see below.

## First check
After adding the files, import once (`--headless --xr-mode off --path godot --import`), then run this as a script:
```gdscript
extends SceneTree

func _init() -> void:
	if not ClassDB.class_exists("SynthStream"):
		printerr("GT83 is not loaded")
		quit(1)
		return
	var synth: AudioStream = ClassDB.instantiate("SynthStream")
	var out := synth.instantiate_playback()
	out.start(0.0)
	synth.note_on(1, 60, 0.75)
	var peak := 0.0
	for block in 20:
		for f in out.mix_audio(1.0, 1024):
			peak = maxf(peak, absf(f.x))
	print("GT83: %d knobs, %d sounds, loudest %.2f" % [synth.get_param_count(), synth.get_preset_names().size(), peak])
	quit(0 if peak > 0.01 else 1)
```
Expect 128 knobs and 24 sounds. (Tamas's Mac shows 32: eight private sounds exist only there. Do not depend on them.)

## Using it
The drone (check for the class first: the script fails without the library):
```gdscript
var drone: Node
if ClassDB.class_exists("SynthStream"):
	drone = load("res://ambient_drone.gd").new()
	add_child(drone)
	drone.load_settings("res://drone.json")   # optional: what was set and saved in the demo (user://my_drone.json)
	drone.set_music("progression")      # or "wandering", or "compositions" (a MIDI piece from res://midi/)
	drone.start()                       # stop() lets it die away
```
| Call | For |
|---|---|
| `set_view("solar" / "interstellar" / "galaxy" / "center")` | Follow the scale: a star system or planet; the stars around; the Milky Way and beyond; the Galactic Centre |
| `ring_bell()` or `ring_bell(midi_note)` | Something was selected |
| `note_now()` | A melody note now, for something worth noticing |
| `set_knob` / `glide_knob` / `sway_knob` (name, position 0..1) | Let data shape the sound |
| `pace`, `set_home()`, `set_mode()` | Speed, key, mode |
| `drone_db`, `arp_db`, `bell_db`, `melody`, `phaser` | Levels and parts. It sets its players' volume every frame, so change these, not the players |
| signals `note_started`, `note_glided`, `mode_changed` | Visuals that move with the sound |

A sound of the app's own (feedback blips, played notes), with one synth for each kind of sound:
```gdscript
var synth: AudioStream = ClassDB.instantiate("SynthStream")
var player := AudioStreamPlayer.new()
player.stream = synth
add_child(player)
player.play()                          # once; it is silent until a note arrives
synth.load_preset("Glass harp")
synth.note_on(1, 72, 0.75)             # id, MIDI note, velocity (0.75 = as the knobs say)
synth.note_off(1)
```
Playing controls for hands and triggers: `set_pressure(id, 0..1)`, `set_note_bend(id, semitones)`,
`set_pitch_wheel(-1..1)`, `set_sustain(bool)`, `set_expression(0..1)`. In time: `set_tempo`, `note_on_beat`, `get_beat`.
Tamas says the app will definitely use pitch bend.

## Traps
- **One player for each `SynthStream`**, started once. Two players on one stream split its notes; restarting clears them.
- Call it from the main thread only. Up to 256 calls wait for the audio thread; more are dropped silently.
- `pitch_scale` on the player does nothing. Bend notes instead.
- `AudioStreamPlayer3D` (sound from a hand or a panel) has **not been tried** with it.
- 16 voices for each synth; unison and long releases use them up.
- Call `load_preset` first, then turn knobs: it overwrites them.
- **Level:** the drone adds its own bus, `Ambient drone`, with Godot's phaser, which can double the peaks. Its three
  levels are set for that (peaks under 0.7 at full Master). The app's other sounds add on top: keep the plan's master
  limiter. To route it through a music volume and mute: `AudioServer.set_bus_send("Ambient drone", "Music")`, with "Music" made before the drone.
  Godot's mix clips above 1.0, and reading the synths directly does not show it: measure with an `AudioEffectCapture`.
- The drone's script makes small arrays and dictionaries every frame, against the app's "no per-frame allocation"
  rule (0.03 ms a step here). Tidy it in hangszer if it shows up.

## Cost
On an Apple M5 Pro, the drone and all its layers take about **7 %** of one core (solar system) to **12 %** ("Time",
with rhythm and gong). 16 notes on one synth: about 8 to 10 %. Not measured on the PC; on a Quest expect several times more.

## Where the drone stands
- The progression is new: **Tamas has judged it only in the "Blue memory" and "Time" clips**. He will send more chords: each view's are in
  `VIEWS` at the top of `ambient_drone.gd`.
- Later he will send his own MIDI files to be simplified, slowed and played by the drone. Not built.
- Music that plays by itself: only this drone. Do not add more unasked.
- Change GT83 in hangszer, not in the app.
