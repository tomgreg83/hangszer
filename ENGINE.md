# GT83 engine guide

How the sound is made, what can be changed, and how a Godot app talks to it. Read this when building an app on GT83.
Project status and history are in `HANDOFF.md`. If this file and the code disagree, the code is right: fix this file.

## 1. The short picture

The engine (`engine/`, plain C++) only makes sound. You tell it which notes to play and where its 122 knobs stand.
Tempo, rhythm, modes, chords and data belong to the app.

```
each note, up to 16 at once, in two layers:
  saw + square + triangle + noise -> high-pass -> drive -> low-pass -> + sine -> volume shape -> layer level
then all notes together:
  ring modulator -> bass and warmth -> limiter -> chorus -> tremolo -> echo -> reverb -> master gain -> left, right
```

## 2. The elements

- **Voices.** 16 notes can sound at once. A 17th takes over the oldest. Unison gives one key up to 4 voices.
- **Two layers.** Every note is two complete sounds on top of each other, each with its own sources, filters and
  envelopes. Layer 2 can be detuned, and either layer moved by octaves or a fifth.
- **Sources.** Saw and triangle, square (its width is the "pulse width", which "PWM" moves on its own), noise, and a
  pure sine that skips the filters.
- **Filters.** A high-pass removes the lows, then a low-pass removes the highs. "Reso" makes a filter whistle at its
  edge. "Slope" makes both steeper.
- **Sweep.** Moves both filters through each note: from "Start" (below) up to "Peak" (above), then back to where the
  cut-off knobs stand. On release it falls back to Start. This is the "opening up" of a brass note.
- **Volume shape.** Attack (fade in), decay down to the sustain level while held, release after letting go.
- **LFO.** One slow wave that wobbles pitch (vibrato), filters (wah) and volume. Shared by all notes, or one each.
- **Touch.** A harder hit (velocity) makes a note brighter and louder, and can bend into its pitch. A hit of 0.75
  leaves the brightness as the knobs say.
- **Voice differences.** Each of the 16 voices can be slightly off in its own fixed way, like analog hardware.
- **Analog.** "Drive" overloads each note a little, between its two filters. "Bass" lifts the low end, "Warmth" fills out
  the lows and softens the highs of the whole sound. "Drift" lets each voice wander slowly in pitch and brightness.
- **Pan.** Sweeps the sound between left and right (all notes together or each on its own), and can set the two
  layers on opposite sides.
- **Limiter.** Loud chords are turned down, not distorted.
- **Ring modulator.** Multiplies everything by a sine: metallic, bell-like, alien. Its speed can climb and fall.
- **Glide.** A new note slides in from the one before.
- **Chorus, tremolo, echo, reverb.** Width, volume pulsing, repeats (which can bounce left and right), and a room.

## 3. Using it from Godot

The class is `SynthStream` (`godot_ext/synth_stream.cpp`). Give it to an `AudioStreamPlayer`, start the player once,
then send notes. It is silent until a note arrives.

| Call | What it does |
|---|---|
| `note_on(id, midi_note, velocity)` | Starts a note. `id` is any number you choose to name it. 60 = middle C. Velocity 0..1. |
| `note_off(id)` | Lets that note go. `-1` lets everything go, so use ids of 0 or more. |
| `move_note(id, midi_note)` | Changes a held note's pitch at once, without starting it again. |
| `set_note_bend(id, semitones)` | Bends one note by any amount, fractions too. `-1`: every sounding note. |
| `set_pitch_wheel(amount)` | Bends the whole synth, -1..1, as far as the "Bend range" knob says (0 to 24 semitones). |
| `set_pressure(id, amount)` | How hard one note is pressed, 0..1. `-1`: the whole keyboard. |
| `set_sustain(down)` | The sustain pedal. |
| `set_expression(amount)` | The expression pedal: overall level, 0..1. It starts at 1. |
| `set_param(index, position)` | Turns a knob. `position` is always 0..1, whatever the knob measures. |
| `get_param(index)` | Where a knob stands, 0..1. |
| `get_param_count()` | 122. |
| `get_param_info(index)` | `{ "name": ..., "section": ... }`. |
| `get_param_text(index, position)` | That position in words, such as "700 Hz" or "1.2 s". |
| `get_preset_names()` | The ready-made sounds. |
| `load_preset(name)` | Sets every knob except master gain. An unknown name does nothing, silently. |

```gdscript
extends Node
# A held chord whose brightness follows one number from the app.

var synth: AudioStream
var knob := {}    # name -> index


func _ready() -> void:
	synth = ClassDB.instantiate("SynthStream")
	for i in synth.get_param_count():
		knob[synth.get_param_info(i).name] = i
	var player := AudioStreamPlayer.new()
	player.stream = synth
	add_child(player)
	player.play()
	synth.load_preset("Slow tide")
	for note in [50, 57, 65]:    # the note number doubles as the id
		synth.note_on(note, note, 0.75)


## `amount` is -1..1: lets the top note of the chord drift up to two semitones.
func set_drift(amount: float) -> void:
	synth.set_note_bend(65, amount * 2.0)


## `amount` is 0..1, from whatever the app measures.
func set_brightness(amount: float) -> void:
	turn("Brightness", lerpf(-2.0, 2.0, amount), -6.0, 6.0)


## Turns an evenly spaced knob to a real value. `low` and `high` are its range in the table below.
func turn(knob_name: String, value: float, low: float, high: float) -> void:
	synth.set_param(knob[knob_name], inverse_lerp(low, high, value))


## For knobs marked "multiplying" in the table (Hz and seconds), such as "Echo time" in time with a tempo.
func turn_log(knob_name: String, value: float, low: float, high: float) -> void:
	synth.set_param(knob[knob_name], log(value / low) / log(high / low))
```

Ask for knobs by name, as above. The names are unique, and new knobs are only ever added at the end.

**Bending.** A note bend is per note and only reaches notes already sounding: a new note starts unbent, so bend it
after its `note_on`. The pitch wheel stays where you put it and applies to new notes too, but every ready-made sound
sets its own "Bend range", so set that knob after `load_preset`. Both can be called every frame.

**Pressure** only does something if a "Press ..." knob is above zero.

**A sound designed by ear** can be kept: the demo app's Save button writes all 122 knobs to `user://my_synth.json`,
one `"Section / Name": position` entry each, which an app can read and apply with `set_param`, plus a `"preset"`
entry with the name it started from. The demo's sliders
only cover the sources, filters, sweep and volume of layer 1.

## 4. What changes a sounding note

**At once** (good for data that keeps moving): sources, levels, cut-offs, resonance, brightness, envelope and sweep
times, pulse width and PWM, detune, octaves, LFO, ring modulator, chorus, tremolo, echo, reverb, drive, bass, warmth, drift, pan, master gain. Knob
moves are smoothed over a few milliseconds, so they do not click.

**Only new notes** pick up: velocity, "Unison", "Unison detune", "Vary touch", "Vary times", "Hit to bend", where the
sweep starts from, and "Glide".

## 5. Rules and limits

- **One `SynthStream` is one sound.** Its knobs apply to all its notes. For a pad and a lead at the same time, make
  two, each with its own player. Never give one stream to two players.
- **CPU:** 16 held notes take about 8% of one Mac core, about 10% with every feature on. Each extra synth adds its own.
- **Loudness:** keep "Master gain" at 0 dB or below (position 0.889 or lower); above that the output can clip.
- **In a headset**, high resonance and a loud ring modulator can be piercing. Limit the range an app may reach.
- **Timing:** notes and knobs take effect at the start of the next block of sound (roughly a hundredth of a second),
  and GDScript itself runs once per frame. Fine for pads and events, too loose for tight rhythm (see section 6).
- **Queue:** up to 256 note messages can wait at once; more are dropped.

## 6. Not there yet

- **No clock.** Nothing keeps tempo. Booking notes ahead, in beats, would be a new C++ part beside the engine. Echo
  time and LFO speed can be set to match a tempo, but the LFO runs freely and does not lock to the beat.
- **Mac only.** The Godot library is built for Apple Silicon, debug. A Windows build (and release builds) are needed
  for a PC or an exported app.
- To use it in another project, that project needs `synth.gdextension` and the built library in `bin/`.

## 7. Staying in key

`music_state.gd` turns "steps in a scale" into notes, so anything an app picks stays musical:

```gdscript
const MusicState := preload("res://music_state.gd")

# home note, mode, step (0 = home, 7 = home an octave up, negative = below)
var note := MusicState.degree_to_note(50, "dorian", 4)
# the chord that starts on that step: 3 or 4 notes
var chord := MusicState.degree_to_chord(50, "dorian", 0, 4)
```

Modes: ionian, dorian, phrygian, lydian, mixolydian, aeolian, locrian, chromatic.

## 8. All knobs

"#" is the index; where there are two, the second is layer 2, named with a "2 " in front ("2 Low cut-off").
Ranges are the real values. Evenly spaced unless marked: "multiplying" knobs use `turn_log`, and for
"fine near zero" knobs the position is `sqrt(inverse_lerp(low, high, value))`.

### Sources (per layer)

| Knob | # | Range | What it does |
|---|---|---|---|
| Saw | 0 / 19 | 0 to 1 | Bright, full, buzzy |
| Square | 1 / 20 | 0 to 1 | Hollow, reedy |
| Pulse width | 2 / 21 | 0.05 to 0.5 | Thin (low) to hollow (0.5); square only |
| Triangle | 87 / 88 | 0 to 1 | Soft, flute-like |
| Sine | 3 / 22 | 0 to 1 | Pure low body; skips the filters |
| Noise | 4 / 23 | 0 to 1 | Hiss, breath, wind |
| PWM speed | 40 / 42 | 0.05 to 60 Hz, multiplying | How fast the pulse width moves |
| PWM depth | 41 / 43 | 0 to 1 | How far it moves: thickness, shimmer |
| Wave curve | 86 | 0 to 1 | Bends saw and square like real circuits (both layers) |

### Filters (per layer)

| Knob | # | Range | What it does |
|---|---|---|---|
| High cut-off | 5 / 24 | 20 to 16000 Hz, multiplying | Removes what is below: thinner |
| High reso | 6 / 25 | 0 to 1 | Whistle at the high-pass edge; rings hard above 0.8 |
| Low cut-off | 7 / 26 | 20 to 20000 Hz, multiplying | Removes what is above: darker when low |
| Low reso | 8 / 27 | 0 to 1 | Whistle at the low-pass edge; rings hard above 0.8 |
| Slope | 89 / 90 | position: 0 gentle, 1 steep | Gentle or steep filters |

### Sweep (per layer)

| Knob | # | Range | What it does |
|---|---|---|---|
| Start | 9 / 28 | -8 to 0 octaves | Where the filters begin, below the knobs |
| Peak | 10 / 29 | 0 to 8 octaves | How far above the knobs they reach |
| Rise | 11 / 30 | 0.001 to 60 s, multiplying | Time from start to peak |
| Settle | 12 / 31 | 0.005 to 60 s, multiplying | Time from peak back to the knobs |
| Fall | 13 / 32 | 0.005 to 60 s, multiplying | Time back to start after release |

### Volume shape (per layer)

| Knob | # | Range | What it does |
|---|---|---|---|
| Attack | 14 / 33 | 0.001 to 60 s, multiplying | Fade in |
| Decay | 15 / 34 | 0.005 to 60 s, multiplying | Time down to the sustain level |
| Sustain | 16 / 35 | 0 to 1 | Level while held; 0 makes a pluck |
| Release | 17 / 36 | 0.005 to 60 s, multiplying | Fade out after letting go |
| Level | 18 / 37 | 0 to 1 | The layer's loudness |

### Tuning

| Knob | # | Range | What it does |
|---|---|---|---|
| Detune | 38 | 0 to 100 cents | Layer 2 against layer 1: width, beating |
| Octave | 91 / 39 | -3 to 3 octaves, whole steps | Moves the layer by octaves |
| Fifth | 92 / 93 | position: 0 off, 1 on | Moves the layer up a fifth |
| Unison | 94 | position: 0 one voice, 1 eight voices, evenly spaced | Voices per key |
| Unison detune | 95 | 0 to 100 cents | How far apart they are tuned |

### Touch (per layer unless said)

| Knob | # | Range | What it does |
|---|---|---|---|
| Hit to bright | 50 / 54 | 0 to 6 octaves | Harder hit, brighter |
| Hit to loud | 51 / 55 | 0 to 1 | Harder hit, louder |
| Press to bright | 52 / 56 | 0 to 6 octaves | Pressing harder, brighter |
| Press to loud | 53 / 57 | 0 to 1 | Pressing harder, louder |
| Hit to bend | 79 | 0 to 1200 cents, fine near zero | Hard hits slide up into the note |
| Press to LFO speed | 80 | 0 to 6 octaves | Pressing speeds up the LFO |
| Press to vibrato | 81 | 0 to 600 cents, fine near zero | Pressing adds vibrato |
| Press to wah | 82 | 0 to 6 octaves | Pressing adds wah |
| Bend range | 62 | 0 to 24 semitones | How far the pitch wheel reaches |

### Movement

| Knob | # | Range | What it does |
|---|---|---|---|
| LFO speed | 44 | 0.02 to 200 Hz, multiplying | Speed of the slow wave |
| LFO shape | 77 | position: 0 sine, 0.25 ramp down, 0.5 ramp up, 0.75 square, 1 noise | Its shape; noise is a rough random one |
| LFO per note | 78 | position: 0 shared, 1 own | One shared wave, or one per note |
| LFO to pitch | 45 | 0 to 1200 cents, fine near zero | Vibrato |
| LFO to filter | 46 | 0 to 6 octaves | Wah |
| LFO to volume | 47 | 0 to 1 | Pulsing |
| Tremolo | 83 | 0 to 1 | Volume swinging |
| Tremolo speed | 84 | 0.05 to 50 Hz, multiplying | How fast |
| Tremolo width | 85 | 0 to 1 | 0: together; 1: left and right take turns |

### Whole sound

| Knob | # | Range | What it does |
|---|---|---|---|
| Brightness | 60 | -6 to 6 octaves | Moves all filters at once |
| Resonance | 61 | 0 to 1 | Adds resonance to all filters |
| Key follow | 58 | 0 to 1.5 | Higher notes open the filters more |
| Note spread | 59 | 0 to 1 | Small random differences per note |
| Low keys bright | 96 | -2 to 2 octaves | Brighter or darker towards low notes |
| High keys bright | 97 | -2 to 2 octaves | The same for high notes |
| Low keys loud | 98 | -1 to 1 | Louder or quieter towards low notes |
| High keys loud | 99 | -1 to 1 | The same for high notes |

### Voice differences

| Knob | # | Range | What it does |
|---|---|---|---|
| Vary pitch | 71 | 0 to 1, fine near zero | Each voice tuned a little differently |
| Vary width | 72 | 0 to 1, fine near zero | Pulse width differs |
| Vary cut-off | 73 | 0 to 1, fine near zero | Filters differ |
| Vary reso | 74 | 0 to 1, fine near zero | Resonance differs |
| Vary times | 75 | 0 to 1, fine near zero | Envelope speeds differ |
| Vary touch | 76 | 0 to 1, fine near zero | Response to touch differs |

### Ring modulator and glide

| Knob | # | Range | What it does |
|---|---|---|---|
| Ring amount | 63 | 0 to 1 | How metallic |
| Ring speed | 64 | 0.1 to 8000 Hz, multiplying | Its pitch |
| Ring sweep | 65 | 0 to 8 octaves | How far the pitch climbs |
| Ring rise | 66 | 0.001 to 20 s, multiplying | Time to climb |
| Ring fall | 67 | 0.01 to 30 s, multiplying | Time to come back |
| Glide | 68 | 0 to 6 s per octave, fine near zero | Slide between notes, seconds per octave |
| Glide steps | 69 | position: 0 smooth, 1 steps | Smooth slide or in semitones |

### Chorus, echo, reverb

| Knob | # | Range | What it does |
|---|---|---|---|
| Chorus | 48 | 0 to 1 | Width and thickness |
| Chorus speed | 49 | 0.05 to 20 Hz, multiplying | How fast it sways |
| Chorus depth | 112 | 0 to 1 | How far it sways; high values bend the pitch audibly |
| Echo | 102 | 0 to 1 | How loud the repeats |
| Echo time | 103 | 0.02 to 4 s, multiplying | Gap between repeats; changing it bends their pitch |
| Echo repeats | 104 | 0 to 0.98 | How many |
| Echo tone | 105 | 0 to 1 | Dull to clear |
| Echo wobble | 106 | 0 to 1 | Tape-like unsteadiness |
| Echo sides | 107 | 0 to 1 | Bounce left and right |
| Reverb | 108 | 0 to 1 | How much room |
| Reverb length | 109 | 0.3 to 30 s, multiplying | How long it rings |
| Reverb tone | 110 | 0 to 1 | Dark to bright room |
| Reverb gap | 111 | 0 to 0.2 s | Silence before the room answers |

### Analog

| Knob | # | Range | What it does |
|---|---|---|---|
| Drive | 113 | 0 to 1 | Overload on each note: thicker, grittier |
| Warmth | 114 | 0 to 1 | Fuller lows, softer highs |
| Drift | 115 | 0 to 1 | Slow wandering of pitch and brightness, up to 6 cents |
| Bass | 116 | 0 to 1 | Low end, up to 12 dB more |

### Pan

| Knob | # | Range | What it does |
|---|---|---|---|
| Pan sweep | 117 | 0 to 1 | How far the sound moves between left and right |
| Pan speed | 118 | 0.02 to 40 Hz, multiplying | How fast |
| Layers apart | 119 | 0 to 1 | Layer 1 to the left, layer 2 to the right |
| Pan per note | 120 | position: 0 shared, 1 own | All notes move together, or each on its own |
| Press to pan | 121 | 0 to 1 | Pressing harder adds sweep |

### Output and pedals

| Knob | # | Range | What it does |
|---|---|---|---|
| Master gain | 70 | -48 to 6 dB | Loudness of this synth |
| Sustain kind | 100 | position: 0 I, 1 II | II: a new chord cuts off the fading one |
| Pedal to wah | 101 | 0 to 4 octaves | The expression pedal closes the filters too |

## 9. Ready-made sounds

These 19 are in the project. A build on one computer may have more (`engine/presets_local.inc`, not in git), so an
app should rely only on these.

| Kind | Names |
|---|---|
| Brass | Sweep brass (the starting sound), Brass, Copper horns |
| Strings and pads | Strings, Night strings, Slow swell, Slow tide, Dust choir |
| Leads | Hollow lead, Neon lead, Flute |
| Keys, plucks and bells | Electric piano, Organ, Glass harp, Iron bells, Gong |
| Low, plain and noise | Floor bass, Pure sine, Wind |

## 10. Pairing data with sound

This is an artistic experiment, to be refined by ear. These are places to start, not rules.

| If the data says... | Try |
|---|---|
| how much, how dense | number of notes held; "Reverb"; "2 Level" |
| hot or energetic | "Brightness" (the biggest single change in character) |
| far away | lower velocity and level, lower "Brightness", more "Reverb" and "Reverb gap" |
| large or heavy | lower notes, longer "Attack" and "Release", "Reverb length" |
| pulsing, rotating, periodic | "LFO speed" with "LFO to filter", or "Tremolo" and "Tremolo width" |
| unstable, turbulent | "Noise", "Vary pitch", "Vary cut-off", "Note spread" |
| exotic, violent | "Ring amount" with "Ring speed" |
| an event | a new note on a plucked or bell sound, in its own `SynthStream` |
| motion, rising or falling, towards or away | pitch bend: down as it recedes, up as it nears, like a passing siren |
| pressure, gravity, intensity of one body | `set_pressure` on its note, with a "Press ..." knob up |
| kind or category | a different ready-made sound, mode or home note |

A few things that help: keep notes in a mode so any data sounds musical; let one number move two or three knobs
gently and not one knob wildly; ease jumpy data over seconds in the app.

**What we tried** (add to this as we go):
