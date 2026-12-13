# Modal instrument + generative ambient music (Godot first): handoff

Written 2026-11-12 so a fresh Claude session can continue this work. It was split out of a long session that was mostly about a separate app (WhistleToMidi, in `~/Desktop/dev/WhistleToMidi`). Nothing here has to do with the OutRev game: **do not touch `~/Desktop/dev/OutRev`.**

## Who this is for
Tamas is an art director and graphic designer with some coding knowledge, new to music programming and to a lot of dev concepts. Explain in plain language first, details second. Keep answers short, do the literal ask, ask questions when something is vague (he invited that), narrate before running several commands, and don't pad. He is sensitive about wasted effort, extra tools or random workarounds: if something fails, fix the real cause and tell him only what he needs. Tests run headless only, with a wall-clock watchdog, one or two processes at a time.

## The idea
A VR app (Godot, maybe also a GameMaker game later) with:
1. **A keyed instrument** the player holds. Pressing a key plays the right pitch, in a chosen key and mode.
2. **Generative ambient background music** that plays notes and harmonies almost randomly under a rule set, in a chosen mode. There is no single mood: **the mood comes from the mode** (Lydian bright/floating, Mixolydian relaxed/open, Dorian warm, Aeolian sad, Phrygian dark/tense, Locrian unstable). Style: a couple of sweeping pad layers plus some other sparse sounds.

## Music basics already explained to him (keep consistent)
- Pitch is a ratio. An octave doubles the frequency. Equal temperament splits the octave into 12 equal steps, each x 2^(1/12) = 1.0595. `Hz = 130.81 x 2^(steps/12)` from C3 (negative steps go down, i.e. divide by 1.0595 per step). A4 = 440 Hz is a convention; octave numbering varies (middle C = C4 here).
- MIDI note n: `Hz = 440 x 2^((n-69)/12)`.
- Modes are step lists in semitones: ionian 0,2,4,5,7,9,11; dorian 0,2,3,5,7,9,10; phrygian 0,1,3,5,7,8,10; lydian 0,2,4,6,7,9,11; mixolydian 0,2,4,5,7,9,10; aeolian 0,2,3,5,7,8,10; locrian 0,1,3,5,6,8,10.
- Harmony that stays in the mode moves by scale steps, not fixed semitones (a third above = two scale steps up). Chords = every other scale step.
- Just intonation (pure ratios like 3/2) vs equal temperament: optional, interesting for modal/ambient work. Cents = 1/100 semitone.
- Changing pitch of a sound: generate from a note number, or play a sample faster/slower (`pitch_scale` ratio 2^(semitones/12)); keeping length while shifting needs special algorithms (Rubber Band etc.).

## Handoff design for game engines (agreed direction)
Not MIDI and not a separate program. Three things:
1. A **rules file (JSON)**: modes, how often to step vs leap, rest probability, note lengths, chord patterns as scale degrees (e.g. 1-4-5), tempo range. Both Godot and GameMaker read JSON natively.
2. A **small generator script per engine** (about 100 lines): keeps the current scale degree, favours small moves, returns to the home note now and then, converts degree -> semitone -> pitch ratio. GDScript first; GML port later.
3. **Samples** he makes in Bitwig.

## Godot facts checked (4.7.1.stable, headless probe)
`AudioStreamPlayer3D` (has `pitch_scale`, `max_polyphony`), `AudioStreamWAV`, `AudioStreamGenerator`, `AudioStreamPolyphonic`, `AudioStreamRandomizer`, `XRController3D`, `XRHandModifier3D` all exist. **No `AudioStreamMIDI`** (no built-in MIDI file playback). `OS.open_midi_inputs` exists. Godot: `/Applications/Godot.app/Contents/MacOS/Godot`.

## What exists here
- `modal_instrument.gd`: a `Node3D` script. Children `Area3D` = keys, left to right. Exports: `mode`, `root_note` (MIDI note of first key; 50 = D3), `samples` (`Dictionary[int, AudioStream]`: MIDI note the sample was recorded at -> sound; each key uses the nearest and is pitch-scaled), `keys_parent`, `finger_group` (default `finger`), `volume_db`, `attack_s`, `release_s`, `keyboard_test` (A S D F G H J K L ; press keys 0-9 on a flat screen). Signals `note_on(midi_note, key_index)` / `note_off`. Public `press(key, velocity)`, `release(key)`, `retune()`, `note_for_key`, static `note_to_hz`, `make_tone`. With no samples it generates a looping soft tone in code (260 Hz exactly, whole cycles, so it loops cleanly) and pitch-scales it. Touch: any node in group `finger` entering a key's `Area3D` (body or area) presses it; two fingers on one key release only when both leave.
- `test_modal_instrument.gd`: headless test, 18 checks passing. Run: `perl -e 'alarm 60; exec @ARGV' /Applications/Godot.app/Contents/MacOS/Godot --headless --path . --script test_modal_instrument.gd`
- `project.godot`: minimal, so the folder runs headless and opens in Godot.
- Not yet heard in VR or by ear; the generated tone is a placeholder.

## Decisions and answers from Tamas
- Separate project from OutRev. (The folder `GodotInstrument` is just where it landed; ask if he wants it moved or renamed.)
- No finger-tracking gear yet: **test with controllers**. Plan: a small sphere `Area3D` on each controller tip, in group `finger`; finger tracking later puts the same kind of node on fingertips, so the instrument script does not change. Possible extra: a haptic buzz on `note_on`.
- **Samples are his own, made in Bitwig.** Advice given: export WAV; **pad samples should be single sustained notes, not chords** (so the generator builds chords from the mode); roughly one sample per octave; name files with the note, e.g. `pad_C3.wav`. Idea offered, not built: load a whole folder and fill `samples` from the file names.
- Self-generated sound: the built-in tone already counts. Richer generated sound is incremental (more waveforms, envelope settings, Godot's built-in audio bus effects such as reverb: verify the class names in 4.7 before using). A full synth engine is optional and bigger.

## Questions answered (2026-11-12)
1. Who changes the mode: normally the game (event, time or place); easy to hand to the player later.
2. Keys following the background mode: not required for now.
3. Layers: two pads plus one sparse sound.
He also said: this is only the basics; he is not sure how the app will go. **Keep it a simple baseline he can understand and see through: Godot, an instrument object (VR or not). Don't plan or build ahead of what he asks.**

## Built after those answers
- `music_state.gd`: a tiny Node holding `mode` and `root_note` (emits `changed`), plus `degree_to_note` (the mode maths, moved here from the instrument), `note_to_hz`, `is_in_scale`.
- `modal_instrument.gd` has an optional `state` export: if set, the keys follow it; if empty, nothing changes from before.
- `test_music_state.gd`: headless, all passed (prints each mode's notes from C and checks them). Run it the same way as the other test.

## Where this lives (2026-11-20)
- The folder was renamed `Instrument` and sits inside `~/Desktop/dev/The Cosmic Key/`, but it is its **own git repo**: `git@github.com:tomgreg83/hangszer.git` (private; "hangszer" is Hungarian for instrument), branch `main`. The Cosmic Key game is a separate repo; do not mix them.
- Tamas wants to continue on other computers and on his phone (a Claude cloud session on this repo). Commit and push before switching devices; pull on the other one.
- The test commands in this file point at the Mac's Godot (`/Applications/Godot.app/...`). A cloud session may not have Godot; say so rather than working around it.

## Sound recipe + sound panel (2026-11-21, built in a cloud session; tests run on the Mac 2026-11-25)
Built without Godot (the cloud session has none). On the Mac all four tests pass after two fixes in `test_recipe.gd` only: a `:=` that Godot could not type (value read from a runtime-loaded script), and an exact `== 0.05` on the attack slider, which snaps to 0.0499999 (now `is_equal_approx`). Run:
`perl -e 'alarm 60; exec @ARGV' /Applications/Godot.app/Contents/MacOS/Godot --headless --path . --script test_recipe.gd`
Tamas tried it (2026-12-12): nothing breaks, a good baseline for now.
- `instrument_recipe.gd`: a recipe = 6 overtone volumes (0-1), `attack_s`, `release_s`. Five presets (warm = the original tone, soft, bright, hollow, pure). Saves/loads JSON.
- `modal_instrument.gd`: new `apply_recipe(recipe)`; `make_tone(harmonics)` takes the volumes (no argument = the original tone, unchanged), with a gain limit so loud settings never clip. Affects only the generated tone, not recorded `samples`. A key already held keeps its old tone until pressed again (a player's stream is reset by `retune()`; not checked whether that cuts a held note).
- `recipe_panel.gd`: panel with preset menu, 6 overtone sliders, attack, release, Save/Load (file `user://my_sound.json`). Controls do not take keyboard focus, so A S D F ... keep playing. Added to the top right in `demo.gd`.
- `test_recipe.gd`: headless test of all of the above.
- Not checked: how the panel looks (layout/overlap with the label), and how it sounds.

## Demo scene to hear it (2026-11-13)
- `demo.tscn` (the project's main scene) + `demo.gd`: 10 box keys, a camera, a `MusicState` node the instrument is linked to, a label. Play with A S D F G H J K L ; and switch mode with number keys 1-7. Run: `/Applications/Godot.app/Contents/MacOS/Godot --path ~/Desktop/dev/GodotInstrument` or open the folder in Godot and press F5.
- `test_demo.gd`: headless, 14 checks passing. It puts an `AudioEffectCapture` on the Master bus and measures the level and pitch of the real output (works with the headless Dummy audio driver): A = D3 146.83 Hz, lydian's 4th key = G#3 207.65 Hz, five notes together peak 0.62.
- Found and fixed through that test: `AudioStreamPlayer3D` defaults to `unit_size = 10` (normal volume at 10 m), so keys 1 m away were boosted until chords clipped. The instrument now sets `unit_size = 1.0` and `max_db = 0.0` on each key's player.
- Tamas has not yet confirmed hearing it in a window; the sound is still the generated placeholder tone.

## Proposed next steps (only step 1 is built; wait for his go on each)
1. (done, see above) A shared **music state** (home note + mode) that both the instrument and the generator read.
2. A **pad layer**: slow chord movement within the current mode, built from single-note pad samples.
3. A **sparse layer** (occasional bell/notes), and a smooth cross-fade when the mode changes.
4. Rules in JSON; a headless test that prints the notes the generator would play for a given mode and checks them.
5. Sample-folder loader; controller tip piece (with optional haptics).
6. Later: the same generator in GML for GameMaker.

Check what Godot 4.7 already offers before writing any custom mechanism, and say what was checked.

## Octave keys, window resizing, full screen (2026-12-12)
- Z / X move the keys down / up an octave (`octave_shift` on the instrument, -2 to +2; the shared key and mode are unchanged). The label shows the octave and note range. A held note moves with the change.
- The window can be any size; everything scales and all keys stay in view (`stretch` settings in `project.godot`, camera fit in `demo.gd`).
- Full screen: on-screen button or Enter; Esc leaves. If Godot shows the game embedded inside the editor, turn that embedding off to resize it.
- All four tests pass headless. Not yet tried in a real window.

## The bigger goal (Tamas, 2026-12-12)
A robust, reusable music base whose parts plug into his other apps. Example: in his astronomy app the music is generated from modes and shifts gently with where you are and what you are doing.
- Today's split: core = `music_state.gd`, `modal_instrument.gd`, `instrument_recipe.gd`; demo only = `demo.*`, `recipe_panel.gd`.
- The astronomy app is also Godot, on GitHub, built mainly in VR on a PC; not on this Mac. Do not touch it for now; it gets tied in later. So reuse = copy the core folder into it.

## Proposed roadmap (not agreed yet; brainstorm with him first)
1. Agree how a host app talks to the music (likely: it sets mode / mood on `MusicState`, the music reacts).
2. A first pad layer: slow chords in the current mode, using the generated tone, so there is something to hear.
3. Move the core into its own folder, ready to copy into another project.
4. Sparse layer and smooth cross-fade on mode change; rules in JSON.
5. His Bitwig samples; then VR controller tips.

## Desktop and VR in one app (asked 2026-12-12, proposed, not built)
- This app is **not VR yet**: the keys can be touched by `finger` nodes, but there is no XR rig and OpenXR is off.
- Proposal: one project, the instrument shared, two small front ends (desktop screen UI, VR rig with controllers and in-world UI). At start, if OpenXR (`XRServer.find_interface("OpenXR")`) is initialised, set `get_viewport().use_xr = true` and load the VR one; otherwise desktop. Needs `xr/openxr/enabled` on and `xr/openxr/startup_alert` off, plus a way to force desktop.
- Checked in 4.7.1 on the Mac: the OpenXR interface and those settings exist. Real headset detection is untested (no headset here); test on the PC.
- 2D `CanvasLayer` UI does not show in a headset; VR needs its UI as a panel in the 3D world.

## Sound direction (Tamas, 2026-12-12): the Yamaha CS-80 is the main inspiration
Other synths may follow. Wanted: 2 oscillators, noise, filters, LFOs, ADSR, ring modulator, and a UI in that spirit (own artwork, no Yamaha branding). Small, safe steps. Desktop only until he is at his PC (about a week), then VR. The self-playing background pad is parked.
- Layout to copy: two identical layers per note. Build one layer well, then use it twice.
- Measured (M5 Pro, GDScript, stripped-down 2-layer voice): 14.5 ms per second of sound per voice. The full version and VR leave little room, so C++ (GDExtension) is recommended for the sound engine; **not decided**. Godot's bus effects work per bus, not per note, so they do not cover this.

## Plug-in goal and C++ (2026-12-12)
- He also wants the synth as a plug-in for Bitwig, including on Linux, besides the Godot app.
- **Design rule:** the sound engine is plain C++ with no Godot in it. Two thin wrappers around it: a Godot GDExtension (for this app and the astronomy app, which stays GDScript) and a plug-in (CLAP first, which Bitwig supports on Linux; VST3 possible). The plug-in cannot use the Godot panel; it starts with Bitwig's own generic knobs.
- He approved C++ and the two downloads. In `thirdparty/` (ignored by git and by Godot): godot-cpp `godot-4.5-stable` and SCons 4.11.1 (`PYTHONPATH=thirdparty/scons python3 -m SCons`). Compiler: Apple Command Line Tools, already installed. **Nothing compiled yet**; loading a 4.5-built extension in 4.7 is unproven.

## Synth layer 1 (2026-12-12), in Godot and in Bitwig
- `engine/` = plain C++ (**never include Godot or plug-in code there**). `params.h` lists every knob once (0..1 outside) and the ready-made sounds; the Godot panel and Bitwig's knobs are built from it. **Only append new knobs at the end** (saved sounds and DAW projects use the order). `synth.h`: saw, square, sine, noise -> high-pass -> low-pass -> volume, a sweep moving both filters, 16 notes.
- Godot: `godot_ext/` (`SynthStream`), `synth_panel.gd` (sliders). The demo's button at the top right switches between this synth and the older overtone sound. The mode instrument only sends note signals (`own_sound` off), so the astronomy app can connect the two the same way.
- Plug-in: `plugin/hangszer_clap.cpp`, "Hangszer Synth" (knob pages, saves with the project).
- **One installed copy**, `~/Library/Audio/Plug-Ins/CLAP/HangszerSynth.clap`. After engine changes: `sh plugin/build_mac.sh install` (tests, then replaces it); he restarts Bitwig. The old test tone plug-in is removed.
- Godot build (Mac): `PYTHONPATH=thirdparty/scons python3 -m SCons arch=arm64 -j12`; built against godot-cpp 4.5, runs in 4.7.1. After a fresh clone open the project once in the editor (or `--headless --import`). CLAP 1.2.11 in `thirdparty/clap`.
- All tests pass headless (plug-in test + four Godot tests). 16 notes use about 1.5% of one core on the M5 Pro. He played it in Bitwig (2026-12-12): knobs work, but the sound is far duller than the CS-80 (one layer, one shared pitch, nothing moves, no chorus or stereo).
- Not done: Windows/Linux builds (`synth.gdextension` has only the Mac line).
- **The goal is knobs:** he designs his own sounds with them, in the app and the plug-in. Do not treat tuning as back-and-forth between him and Claude; add controls that widen the range.

## Layer 2, movement, chorus and the plug-in panel (2026-12-12)
- **Focus is the Bitwig plug-in for now** (agreed). Godot gets the same sound from the engine, but its panel shows layer 1 only until he asks for the rest.
- 50 knobs: two layers, detune, 2nd octave, PWM per layer, one LFO to pitch / filter / volume, stereo chorus. The first ready-made sound is what the synth starts with.
- Plug-in panel: **round knobs, not sliders** (his call), two rows (one per layer) in coloured sections, Volume and Sweep graphs (display only, not draggable), ready-made sounds menu, drag up/down, double-click resets, Shift-drag fine. 1064 x 412. `plugin/panel_layout.h` is plain C++; `panel_mac.mm` draws it (Mac only: Windows and Linux need their own drawing file).
- `sh plugin/build_mac.sh install` runs both tests; the panel test opens no window and saves a picture to `bin/panel.png`.
- Sound and panel are **not yet judged by him**. Next candidates: ring modulator, brightness from how hard a key is hit, key pressure (needs MIDI keyboard or VR), draggable graphs.

## Foundation from the CS-80 owner's manual (2026-12-13)
- Manual (Yamaha's, official): `thirdparty/reference/cs80/`, never committed. Signal diagram p. 41, filter and envelope p. 33-35, factory patch charts p. 28-30, time ranges p. 49. No circuit values or filter frequencies, so sound is judged by ear. No trusted service manual found.
- **63 knobs.** Added: filters follow the keyboard (measured from middle C), hit speed and key pressure change brightness and loudness per layer, note spread (each new note a little different), master brightness and resonance, pitch wheel range. The **sine now skips the filters**, as on the CS-80.
- The plug-in also takes pitch wheel, sustain pedal, channel and per-note pressure (MIDI, and Bitwig's note expressions) and per-note tuning. Godot uses hit speed only.
- Panel is now 1286 x 476. The Volume and Sweep graphs have **points to drag** (his ask: graphs he cannot edit are pointless); they and the knobs read the same settings. Double-click a point resets it, Shift-drag is fine. Shapes and drag points come from `graph_points` in `panel_layout.h`.
- **He is not worried about older saved sounds at this stage**: do not add compatibility code for them. Old projects still open; new knobs keep whatever they are at.
- **Not yet judged by him.** Next, in order: ring modulator and note gliding; then more LFO shapes, pitch settings in fifths, tremolo, brightness/level balance across the keyboard.
