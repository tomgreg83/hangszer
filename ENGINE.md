# GT83 engine guide

How the sound is made, what can be changed, and how a Godot app talks to it. Read this when building an app on GT83.
Project status and history are in `HANDOFF.md`. If this file and the code disagree, the code is right: fix this file.

## 1. The short picture

The engine (`engine/`, plain C++) makes sound and keeps time. You tell it which notes to play and where its 128
knobs stand. It has a clock and an arpeggiator. Modes, chords, patterns and data belong to the app: the engine
answers "when and how it sounds", the app "what is played".

```
each note, up to 16 at once, in two layers:
  VCO (saw, square, triangle, noise) -> HPF -> drive -> LPF -> + sine -> VCA
then all notes together:
  ring modulator -> bass and warmth -> limiter -> chorus -> tremolo -> delay -> reverb -> volume -> left, right
```

## 2. The elements

- **Voices.** 16 notes can sound at once. A 17th takes over a fading one first, and a held key only when nothing else is left. Unison gives one key up to 8 voices.
- **Two layers.** Every note is two complete sounds on top of each other, each with its own sources, filters and
  envelopes. Layer 2 can be detuned, and either layer moved by octaves or a fifth.
- **VCO.** Saw and triangle, square (its width is "PW", which PWM moves on its own), noise, and a
  pure sine that skips the filters.
- **VCF.** The HPF (high-pass) removes the lows, then the LPF (low-pass) removes the highs. "RES H" and "RES L" make
  them whistle at their edge. "I VCF Slope" makes both steeper.
- **VCF EG.** Moves both filters through each note: from IL (below) up to AL (above), then back to where the
  cut-off knobs stand. On release it falls back to IL. This is the "opening up" of a brass note.
- **Volume shape.** Attack (fade in), decay down to the sustain level while held, release after letting go.
- **LFO.** One slow wave that wobbles pitch (vibrato), filters (wah) and volume. Shared by all notes, or one each.
- **Touch.** A harder hit (velocity) makes a note brighter and louder, and can bend into its pitch. A hit of 0.75
  leaves the brightness as the knobs say.
- **Voice differences.** Each of the 16 voices can be slightly off in its own fixed way, like analog hardware.
- **Analog.** "Drive" overloads each note a little, between its two filters. "Bass" lifts the low end, "Warmth" fills out
  the lows and softens the highs of the whole sound. "Drift" lets each voice wander slowly in pitch and brightness.
- **Pan.** Sweeps the sound between left and right (all notes together or each on its own), and can set the two
  layers on opposite sides.
- **Clock.** Counts beats from the sound itself, so it does not drift. A DAW's tempo and beats drive it in the plug-in;
  an app sets the tempo.
- **Arpeggiator.** With it on, held keys play one at a time in step with the clock: up, down, up-down, as played or
  random, over 1 to 4 octaves. In a playing DAW its steps fall on the song's beats; otherwise they start with your key.
- **Headroom and limiter.** Notes are mixed quietly enough that ordinary chords simply add up and nothing turns them
  down. Very big chords meet a limiter with no latency: it eases down over a few milliseconds, holds for half a second
  and lets go over about two. A volume that jumps, or moves with the beating of a chord, is heard as noise.
- **Ring modulator.** Multiplies everything by a sine: metallic, bell-like, alien. Its speed can climb and fall.
- **Portamento.** A new note slides in from the one before.
- **Chorus, tremolo, delay, reverb.** Most of the width. The chorus is two late copies whose delay sways in opposite
  directions left and right, with the bass kept in the middle; the delay can ping-pong. The reverb has two kinds, a
  plain room and a "Cloud", faded between by "Reverb Cloud", and "Reverb Width" sets how far apart its sides are.

## 3. Using it from Godot

The class is `SynthStream` (`godot_ext/synth_stream.cpp`). Give it to an `AudioStreamPlayer`, start the player once,
then send notes. It is silent until a note arrives.

| Call | What it does |
|---|---|
| `note_on(id, midi_note, velocity)` | Starts a note. `id` is any number you choose to name it. 60 = middle C. Velocity 0..1. |
| `note_off(id)` | Lets that note go. `-1` lets everything go, so use ids of 0 or more. |
| `move_note(id, midi_note)` | Changes a held note's pitch at once, without starting it again. |
| `set_note_bend(id, semitones)` | Bends one note by any amount, fractions too. `-1`: every sounding note. |
| `set_pitch_wheel(amount)` | Bends the whole synth, -1..1, as far as the "Pitch Bend Range" knob says (0 to 24 semitones). |
| `set_pressure(id, amount)` | How hard one note is pressed, 0..1. `-1`: the whole keyboard. |
| `set_sustain(down)` | The sustain pedal. |
| `set_expression(amount)` | The expression pedal: overall level, 0..1. It starts at 1. |
| `set_tempo(bpm)` | Beats a minute, 20 to 300. It starts at 120. `get_tempo()` reads it. |
| `get_beat()` | The clock, in beats since the sound started, for keeping pictures in time. Updated about every hundredth of a second. |
| `set_beat(beat)` | Moves the clock. Call it on two synths in the same frame to put them on the same beat. |
| `note_on_beat(id, midi_note, velocity, grid, length = 0)` | Starts the note on the next beat line, lines being `grid` beats apart (1 = quarter note, 4 = a bar of 4/4). It lasts `length` beats, or with 0 until `note_off`. |
| `set_param(index, position)` | Turns a knob. `position` is always 0..1, whatever the knob measures. |
| `get_param(index)` | Where a knob stands, 0..1. |
| `get_param_count()` | 128. |
| `get_param_info(index)` | `{ "name": ..., "section": ... }`. |
| `get_param_text(index, position)` | That position in words, such as "700 Hz" or "1.2 s". |
| `get_preset_names()` | The ready-made sounds. |
| `load_preset(name)` | Sets every knob except master gain and the arpeggiator's. An unknown name does nothing, silently. |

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
	turn("Brilliance", lerpf(-2.0, 2.0, amount), -6.0, 6.0)


## Turns an evenly spaced knob to a real value. `low` and `high` are its range in the table below.
func turn(knob_name: String, value: float, low: float, high: float) -> void:
	synth.set_param(knob[knob_name], inverse_lerp(low, high, value))


## For knobs marked "multiplying" in the table (Hz and seconds), such as "Delay Time" in time with a tempo.
func turn_log(knob_name: String, value: float, low: float, high: float) -> void:
	synth.set_param(knob[knob_name], log(value / low) / log(high / low))
```

**Events: at once or in time.** `note_on` plays immediately, for things that should feel instant (a touch, a
collision). `note_on_beat` waits for the next line, for things that should sound musical. A note queued with
`note_on_beat` is cancelled by `note_off` for its id before it starts. Up to 64 notes can be waiting at once; more are dropped, so queue a bar or two ahead.

```gdscript
synth.set_tempo(72.0)
synth.note_on_beat(1, 38, 0.6, 4.0, 4.0)    # a low D from the next bar, for one bar
synth.note_on(2, 74, 0.8)                    # something happened: a high D right now

# The arpeggiator: switch it on, then hold notes as usual. Do this after load_preset.
turn("Arp Mode", 1, 0, 5)     # 0 off, 1 up, 2 down, 3 up-down, 4 as played, 5 random
turn("Arp Rate", 4, 0, 8)     # 1/1, 1/2, 1/4, 1/4T, 1/8, 1/8T, 1/16, 1/16T, 1/32
```

Ask for knobs by name, as above. The names are unique, and new knobs are only ever added at the end.

**Bending.** A note bend is per note and only reaches notes already sounding: a new note starts unbent, so bend it
after its `note_on`. The pitch wheel stays where you put it and applies to new notes too, but every ready-made sound
sets its own "Pitch Bend Range", so set that knob after `load_preset`. Both can be called every frame.

**Pressure** only does something if a "After ..." knob is above zero.

**A sound designed by ear** can be kept: the demo app's Save button asks for a name and writes all 128 knobs to
`user://sounds/<name>.json`, one `"Section / Name": position` entry each, which an app can read and apply with
`set_param`. Your sounds are listed under the ready-made ones; saving under the same name replaces one, and Delete
removes it. It names knobs by section and name, so a sound saved before the CS-80 naming no longer loads.

## 4. What changes a sounding note

**At once** (good for data that keeps moving): sources, levels, cut-offs, resonance, brightness, envelope and sweep
times, pulse width and PWM, detune, octaves, LFO, ring modulator, chorus, tremolo, echo, reverb, drive, bass, warmth, drift, pan, master gain. Knob
moves are smoothed over a few milliseconds, so they do not click.

**Only new notes** pick up: velocity, "Unison Voices", "Unison Detune", "Vary Touch", "Vary EG Times", "Initial Pitch Bend", where the
sweep starts from, and "Portamento".

## 5. Rules and limits

- **One `SynthStream` is one sound.** Its knobs apply to all its notes. For a pad and a lead at the same time, make
  two, each with its own player. Never give one stream to two players.
- **CPU:** 16 held notes take about 8% of one Mac core, about 10% with every feature on (the Cloud reverb adds about half a percent). Each extra synth adds its own.
- **Loudness:** keep "Volume" at 0 dB or below (position 0.889 or lower); above that the output can clip.
- **In a headset**, high resonance and a loud ring modulator can be piercing. Limit the range an app may reach.
- **Timing:** notes and knobs take effect at the start of the next block of sound (roughly a hundredth of a second),
  and GDScript itself runs once per frame. For anything in rhythm use `note_on_beat` or the arpeggiator: the engine
  starts those on the exact sample.
- **Queue:** up to 256 note messages can wait at once; more are dropped.

## 6. Not there yet

- **Delay and LFO do not follow the clock.** Delay Time and LFO Speed can be set to match a tempo, but they do not lock
  to the beat.
- **Used on Mac only.** GitHub builds Windows and Linux (`.github/workflows/build.yml`) and the plug-in tests pass
  there, but neither has been opened on a real computer. Release builds of the Godot library are also needed for an
  exported app.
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

The names follow the Yamaha CS-80: VCO, VCF (HPF, LPF), VCF EG (IL, AL), VCA, Sub Osc (the LFO), Feet, Touch.
"#" is the index; where there are two, the second is layer 2, whose name starts with "II" instead of "I" ("II VCF LPF").
The two "Feet" knobs read in organ footage: 8' is at pitch, 16' an octave down, 4' an octave up.
Ranges are the real values. Evenly spaced unless marked: "multiplying" knobs use `turn_log`, and for
"fine near zero" knobs the position is `sqrt(inverse_lerp(low, high, value))`.

### VCO (per layer)

| Knob | # | Range | What it does |
|---|---|---|---|
| I VCO Saw | 0 / 19 | 0 to 1 | Bright, full, buzzy |
| I VCO Square | 1 / 20 | 0 to 1 | Hollow, reedy |
| I VCO PW | 2 / 21 | 0.05 to 0.5 | Thin (low) to hollow (0.5); square only |
| I VCO Triangle | 87 / 88 | 0 to 1 | Soft, flute-like |
| I VCO Sine | 3 / 22 | 0 to 1 | Pure low body; skips the filters |
| I VCO Noise | 4 / 23 | 0 to 1 | Hiss, breath, wind |
| I PWM Speed | 40 / 42 | 0.05 to 60 Hz, multiplying | How fast the pulse width moves |
| I PWM Depth | 41 / 43 | 0 to 1 | How far it moves: thickness, shimmer |
| VCO Curve | 86 | 0 to 1 | Bends saw and square like real circuits (both layers) |

### VCF (per layer)

| Knob | # | Range | What it does |
|---|---|---|---|
| I VCF HPF | 5 / 24 | 20 to 16000 Hz, multiplying | Removes what is below: thinner |
| I VCF RES H | 6 / 25 | 0 to 1 | Whistle at the high-pass edge; rings hard above 0.8 |
| I VCF LPF | 7 / 26 | 20 to 20000 Hz, multiplying | Removes what is above: darker when low |
| I VCF RES L | 8 / 27 | 0 to 1 | Whistle at the low-pass edge; rings hard above 0.8 |
| I VCF Slope | 89 / 90 | position: 0 gentle, 1 steep | Gentle or steep filters |

### VCF EG (per layer)

| Knob | # | Range | What it does |
|---|---|---|---|
| I VCF IL | 9 / 28 | -8 to 0 octaves | Where the filters begin, below the knobs |
| I VCF AL | 10 / 29 | 0 to 8 octaves | How far above the knobs they reach |
| I VCF Attack | 11 / 30 | 0.001 to 60 s, multiplying | Time from start to peak |
| I VCF Decay | 12 / 31 | 0.005 to 60 s, multiplying | Time from peak back to the knobs |
| I VCF Release | 13 / 32 | 0.005 to 60 s, multiplying | Time back to start after release |

### VCA (per layer)

| Knob | # | Range | What it does |
|---|---|---|---|
| I VCA Attack | 14 / 33 | 0.001 to 60 s, multiplying | Fade in |
| I VCA Decay | 15 / 34 | 0.005 to 60 s, multiplying | Time down to the sustain level |
| I VCA Sustain | 16 / 35 | 0 to 1 | Level while held; 0 makes a pluck |
| I VCA Release | 17 / 36 | 0.005 to 60 s, multiplying | Fade out after letting go |
| I VCA Level | 18 / 37 | 0 to 1 | The layer's loudness |

### Feet

| Knob | # | Range | What it does |
|---|---|---|---|
| Detune CH II | 38 | 0 to 100 cents | Layer 2 against layer 1: width, beating |
| Feet I / Feet II | 91 / 39 | -3 to 3 octaves, whole steps | Moves the layer by octaves |
| I Fifth | 92 / 93 | position: 0 off, 1 on | Moves the layer up a fifth |
| Unison Voices | 94 | position: 0 one voice, 1 eight voices, evenly spaced | Voices per key |
| Unison Detune | 95 | 0 to 100 cents | How far apart they are tuned |

### Touch (per layer unless said)

| Knob | # | Range | What it does |
|---|---|---|---|
| I Initial Brilliance | 50 / 54 | 0 to 6 octaves | Harder hit, brighter |
| I Initial Level | 51 / 55 | 0 to 1 | Harder hit, louder |
| I After Brilliance | 52 / 56 | 0 to 6 octaves | Pressing harder, brighter |
| I After Level | 53 / 57 | 0 to 1 | Pressing harder, louder |
| Initial Pitch Bend | 79 | 0 to 1200 cents, fine near zero | Hard hits slide up into the note |
| After LFO Speed | 80 | 0 to 6 octaves | Pressing speeds up the LFO |
| After VCO | 81 | 0 to 600 cents, fine near zero | Pressing adds vibrato |
| After VCF | 82 | 0 to 6 octaves | Pressing adds wah |
| Pitch Bend Range | 62 | 0 to 24 semitones | How far the pitch wheel reaches |

### Sub Osc (LFO) and tremolo

| Knob | # | Range | What it does |
|---|---|---|---|
| LFO Speed | 44 | 0.02 to 200 Hz, multiplying | Speed of the slow wave |
| LFO Function | 77 | position: 0 sine, 0.25 ramp down, 0.5 ramp up, 0.75 square, 1 noise | Its shape; noise is a rough random one |
| LFO per note | 78 | position: 0 shared, 1 own | One shared wave, or one per note |
| LFO VCO | 45 | 0 to 1200 cents, fine near zero | Vibrato |
| LFO VCF | 46 | 0 to 6 octaves | Wah |
| LFO VCA | 47 | 0 to 1 | Pulsing |
| Tremolo | 83 | 0 to 1 | Volume swinging |
| Tremolo Speed | 84 | 0.05 to 50 Hz, multiplying | How fast |
| Tremolo Stereo | 85 | 0 to 1 | 0: together; 1: left and right take turns |

### Whole sound

| Knob | # | Range | What it does |
|---|---|---|---|
| Brilliance | 60 | -6 to 6 octaves | Moves all filters at once |
| Resonance | 61 | 0 to 1 | Adds resonance to all filters |
| KBD Follow | 58 | 0 to 1.5 | Higher notes open the filters more |
| Voice Detune | 59 | 0 to 1 | Small random differences per note |
| KBD Brilliance Low | 96 | -2 to 2 octaves | Brighter or darker towards low notes |
| KBD Brilliance High | 97 | -2 to 2 octaves | The same for high notes |
| KBD Level Low | 98 | -1 to 1 | Louder or quieter towards low notes |
| KBD Level High | 99 | -1 to 1 | The same for high notes |

### Voice variation

| Knob | # | Range | What it does |
|---|---|---|---|
| Vary VCO Pitch | 71 | 0 to 1, fine near zero | Each voice tuned a little differently |
| Vary PW | 72 | 0 to 1, fine near zero | Pulse width differs |
| Vary VCF Cutoff | 73 | 0 to 1, fine near zero | Filters differ |
| Vary VCF Resonance | 74 | 0 to 1, fine near zero | Resonance differs |
| Vary EG Times | 75 | 0 to 1, fine near zero | Envelope speeds differ |
| Vary Touch | 76 | 0 to 1, fine near zero | Response to touch differs |

### Ring modulator and portamento

| Knob | # | Range | What it does |
|---|---|---|---|
| Ring Modulation | 63 | 0 to 1 | How metallic |
| Ring Speed | 64 | 0.1 to 8000 Hz, multiplying | Its pitch |
| Ring Depth | 65 | 0 to 8 octaves | How far the pitch climbs |
| Ring Attack Time | 66 | 0.001 to 20 s, multiplying | Time to climb |
| Ring Decay Time | 67 | 0.01 to 30 s, multiplying | Time to come back |
| Portamento | 68 | 0 to 6 s per octave, fine near zero | Slide between notes, seconds per octave |
| Glissando | 69 | position: 0 smooth, 1 steps | Smooth slide or in semitones |

### Chorus, delay, reverb

| Knob | # | Range | What it does |
|---|---|---|---|
| Chorus | 48 | 0 to 1 | Width and thickness |
| Chorus Speed | 49 | 0.05 to 20 Hz, multiplying | How fast it sways |
| Chorus Depth | 112 | 0 to 1 | How far it sways; high values bend the pitch audibly |
| Delay Mix | 102 | 0 to 1 | How loud the repeats |
| Delay Time | 103 | 0.02 to 4 s, multiplying | Gap between repeats; changing it bends their pitch |
| Delay Feedback | 104 | 0 to 0.98 | How many |
| Delay Tone | 105 | 0 to 1 | Dull to clear |
| Delay Wow | 106 | 0 to 1 | Tape-like unsteadiness |
| Delay Ping-Pong | 107 | 0 to 1 | Bounce left and right |
| Reverb Mix | 108 | 0 to 1 | How much room |
| Reverb Decay | 109 | 0.3 to 30 s, multiplying | How long it rings |
| Reverb Tone | 110 | 0 to 1 | Dark to bright room |
| Reverb Pre-Delay | 111 | 0 to 0.2 s | Silence before the room answers |
| Reverb Cloud | 126 | 0 to 1 | From the plain reverb (0) to the cloud reverb (1) |
| Reverb Width | 127 | 0 to 1 | The reverb's left to right: 0 mono, 0.6 the plain room's usual, 1 wider |

### Analog

| Knob | # | Range | What it does |
|---|---|---|---|
| Drive | 113 | 0 to 1 | Overload on each note: thicker, grittier |
| Warmth | 114 | 0 to 1 | Fuller lows, softer highs |
| Drift | 115 | 0 to 1 | Slow wandering of pitch and brightness, up to 6 cents |
| Bass | 116 | 0 to 1 | Low end, up to 12 dB more |

### Auto-pan

| Knob | # | Range | What it does |
|---|---|---|---|
| Auto-Pan Depth | 117 | 0 to 1 | How far the sound moves between left and right |
| Auto-Pan Speed | 118 | 0.02 to 40 Hz, multiplying | How fast |
| Pan I/II | 119 | 0 to 1 | Layer 1 to the left, layer 2 to the right |
| Pan per note | 120 | position: 0 shared, 1 own | All notes move together, or each on its own |
| After Pan | 121 | 0 to 1 | Pressing harder adds sweep |

### Arpeggiator

| Knob | # | Range | What it does |
|---|---|---|---|
| Arp Mode | 122 | 0 off, 1 up, 2 down, 3 up-down, 4 as played, 5 random | Switches it on and sets the order |
| Arp Rate | 123 | 0 to 8, whole steps: 1/1 to 1/32 | Length of a step |
| Arp Octaves | 124 | 1 to 4, whole steps | How far the pattern climbs |
| Arp Gate | 125 | 0.05 to 1 | How much of each step the note is held |

### Output and pedals

| Knob | # | Range | What it does |
|---|---|---|---|
| Volume | 70 | -48 to 6 dB | Loudness of this synth |
| Sustain Mode | 100 | position: 0 I, 1 II | II: a new chord cuts off the fading one |
| EXP Wah | 101 | 0 to 4 octaves | The expression pedal closes the filters too |

## 9. Ready-made sounds

These 23 are in the project. A build on one computer may have more (`engine/presets_local.inc`, not in git), so an
app should rely only on these.

| Kind | Names |
|---|---|
| Brass | Sweep brass (the starting sound), Brass, Copper horns |
| Strings and pads | Strings, Night strings, Bright strings, Slow swell, Slow tide, Sweep pad, Dust choir |
| Leads | Hollow lead, Neon lead, Flute |
| Keys, plucks and bells | Electric piano, Organ, Glass harp, Iron bells, Gong, Bright bell, Temple bell |
| Low, plain and noise | Floor bass, Pure sine, Wind |

Bright bell and Temple bell ring every key through the ring modulator at a fixed 205 Hz, so their overtones are not in
tune with the key: that is the bell. Bright bell sounds a fifth and two octaves above the key; Temple bell at the key and
two octaves up. Sweep pad is made for low keys held long.

**Reverb Cloud** (0 to 1) fades the reverb from its plain room into a second kind: a shimmer that turns each tone into a
small cloud of pitches, then a larger room whose echoes all drift, with softer highs. Mix, Decay,
Tone, Pre-Delay and Width work on both. Temple bell keeps Width narrow (0.1). Only Temple bell has Cloud up; it is worth trying on any sound that seems thin.

## 10. Pairing data with sound

This is an artistic experiment, to be refined by ear. These are places to start, not rules.

| If the data says... | Try |
|---|---|
| how much, how dense | number of notes held; "Reverb Mix"; "II VCA Level" |
| hot or energetic | "Brilliance" (the biggest single change in character) |
| far away | lower velocity and level, lower "Brilliance", more "Reverb Mix" and "Reverb Pre-Delay" |
| large or heavy | lower notes, longer "I VCA Attack" and "I VCA Release", "Reverb Decay" |
| pulsing, rotating, periodic | "LFO Speed" with "LFO VCF", or "Tremolo" and "Tremolo Stereo" |
| unstable, turbulent | "I VCO Noise", "Vary VCO Pitch", "Vary VCF Cutoff", "Voice Detune" |
| exotic, violent | "Ring Modulation" with "Ring Speed" |
| an event | a new note on a plucked or bell sound, in its own `SynthStream` |
| motion, rising or falling, towards or away | pitch bend: down as it recedes, up as it nears, like a passing siren |
| pressure, gravity, intensity of one body | `set_pressure` on its note, with a "After ..." knob up |
| kind or category | a different ready-made sound, mode or home note |

A few things that help: keep notes in a mode so any data sounds musical; let one number move two or three knobs
gently and not one knob wildly; ease jumpy data over seconds in the app.

**What we tried** (add to this as we go):

## 11. The ambient drone

`ambient_drone.gd` is a slow background drone built on the engine, for an app that shows the sky at several scales.
The demo app (`demo.tscn`) has it on its **Drone** tab (`drone_panel.gd`), and it plays the panel's one sound: whatever is picked
and set there, also while it plays. `test_ambient.gd` checks it without speakers.

```gdscript
var drone = preload("res://ambient_drone.gd").new()
add_child(drone)
drone.start()
drone.set_view("interstellar")                 # "solar", "interstellar", "galaxy", "center", "blue", "time" (and "studio", the demo app's one place: it sends mode_changed, so anything playing along follows)
drone.set_mode("lydian")                       # this view in another mode, at once
drone.set_home(41)                             # another key: the lowest home note
drone.set_music("progression")                 # or "wandering", which it starts with, or "compositions" (a MIDI piece)
drone.mode_changed.connect(func(mode): pass)   # the progression drifted to another mode; also drone.playing_mode()
drone.set_knob("I VCF LPF", 0.6)               # any knob in section 8, by name, position 0..1
drone.glide_knob("Reverb Mix", 0.8, 5.0)       # ...there over 5 seconds
drone.sway_knob("II VCA Level", 0.2, 30.0, "triangle")   # ...or keep it moving: sine triangle rise fall square random
drone.note_now()                               # a melody note at once, for something worth noticing
drone.ring_bell()                              # something was selected: one bright strike in a deep room
drone.set_bell_sound("Temple bell")            # or "Bright bell"; also drone.bell_db. The bell never rings on its own
drone.gliding = 1                              # 0 as each view likes, 1 always, 2 never; drone.glide_length
drone.phaser_speed = 2.0                       # also drone.phaser (on/off) and drone.phaser_strength
drone.note_glided.connect(func(from, to, seconds, part): pass)
drone.note_started.connect(func(note, part): pass)       # for visuals
drone.set_setting("rhythm", true)              # one of the view's own settings (table SETUP); also get_setting()
drone.set_setting("deep", "x.....x.x.....x.")  # a rhythm row: sixteen steps a bar
drone.strike_gong()                            # one boom of the "Great gong"
drone.stepped.connect(func(step): pass)        # the rhythm's sixteenth, for visuals
drone.save_settings("user://my_drone.json")    # everything; load_settings() takes it back, or a shipped file
```

- **Places and drones** (`VIEWS`): four places in the sky, and two to go to: `blue` ("Blue memory": C#, slow waltz,
  chords, no rhythm) and `time` ("Time": low A held, 76 a minute, rhythm after half a minute).
- **Layers**, each with its own synth: bass (sometimes two or three notes) and chords; melody (`melody_sound`); rumble;
  great gong; rhythm rows deep hit, soft drum, shaker and pulse (with its echo). The rhythm is placed by the
  engine's beat clock (`note_on_beat`), so frames cannot make it stumble. What each view switches on is `PLACES`; every
  setting is in `SETUP`. The panel's **Layers** and **Rhythm** tabs (`layer_pages.gd`) set them.
- In the progression the melody keeps one short phrase and plays it again over each chord, changing its end now and then.

- What each view plays, which knobs it moves, its phaser speed and how often it glides is the table `VIEWS` at the top of
  the script. The drone's own sound is `Deep swell`: `Slow swell` with the knobs in `DEEP_KNOBS`. `SPACE` is what is
  laid over any other ready-made sound to make it wide.
- **Two kinds of music.** `"wandering"`: a few bass notes taking turns under an occasional melody note.
  `"progression"`: chords in time (`tempo`, `chord_beats`), drawn at random, the root in the bass and the other notes
  held above, each moving as little as it can, under a melody that walks the scale a step at a time. Every few chords
  it drifts to another of the view's modes, starting on that mode's home chord.
- **A third kind, `"compositions"` (working name):** a piece of music from a MIDI file, slowed down and cut to a few voices,
  played on the same synths as the rest (the bass and inner voices on the low synth, the top line on the melody's), so the
  Layers tab and the phaser apply. The `"compositions"` view plays it in the sounds of `"time"`. A piece that is a single
  line gets a bass and inner voices made under it from one chord a phrase (`Midi.harmonize`), and notes that lead on
  into each other slide instead of being struck again. `piece` is a key of `PIECES` (a file name and the MIDI channels that hold the music),
  `slow` is how many times slower than written (1 to 8), `voices` how many sound at once (1 to 4: the top line, then the
  bass, then up to two inner ones), `transpose` moves it by semitones. It plays in its own key and mode, not the view's, and
  starts again after a pause. **Key detection:** `piece_key()` gives `{ tonic, mode, name, score, other }` for the piece
  (`Midi.detect_key(notes)` does it for any notes: the 12 notes' held time against every mode of every tonic, major and
  minor being ionian and aeolian; a piece that modulates fits several about as well, so check `score`). In compositions
  music `playing_mode()` is the piece's mode and `playing_key()` its tonic (0 is C), and `mode_changed` is sent when it
  starts or the key moves, so the demo's keys take both. `piece_in_key = "the drone's"` moves the piece the shortest way
  to `home_note`. The files are looked for in `res://midi/`, then `user://midi/`. **They are not in git**
  (`midi/` is ignored): copy them in yourself, and use only music that is free to use or your own. `midi_file.gd` reads and splits
  any MIDI file; `composition_error` says why nothing plays. Add a piece by adding it to `PIECES`.
- **Adding chords:** write their names in a view's `chords` in `VIEWS`, under the mode they belong to, as if the home
  note were D (they move with it). A name is a root (`C`, `F#`, `Bb`) and one of `QUALITIES`: nothing (major), `m`,
  `dim`, `aug`, `sus2`, `sus4`, `7`, `m7`, `maj7`. The first one in a list is its home. A chord from outside the mode
  is fine: the melody's scale bends to it.
- The bell is its own synth, past the phaser. On its own it strikes rarely and never at the galactic centre; an app
  calls `ring_bell()` when something is selected, or `ring_bell(62)` to give different things their own notes. The
  signals name its part `"bell"`.
- The phaser is Godot's `AudioEffectPhaser` on a bus the drone adds (`Ambient drone`); the engine has none.
- A glide bends the held note (`set_note_bend`) as a short slide (a view's `glide_seconds`,
  stretched by `glide_length`), each part from its own last note. The engine's
  Portamento is not used: it slides from whatever was played last, in any part, and its time depends on the distance.
- Add `"arp"` as the last argument to reach the arpeggios' synth instead of the drone's.

**Moving it into another Godot project:** copy `ambient_drone.gd`, `music_state.gd` and `midi_file.gd` (keep them side by side), and
`synth.gdextension` with the libraries it lists in `bin/`. A Windows library is built by GitHub or with `scons` there;
only debug builds are listed, so an exported app needs release builds too.

