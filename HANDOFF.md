# GT83: handoff

**How the engine works and how an app uses it: `ENGINE.md`.** Keep it current when knobs or Godot calls change.

Rewritten 2026-12-13 for a fresh session. Keep it current: change what is out of date instead of adding notes at the end.

## Read this first
- **GT83** is Tamas's synth, inspired by the Yamaha CS-80: a Bitwig plug-in first, plus a Godot demo app. The name is his initials (family name first) and birth year. **Not "The Cosmic Key"**: he may use that for a game.
- So far the focus was the Bitwig plug-in. **Now: the Godot side as a reusable sound engine** (see Next below). Desktop only for now.
- This folder is its **own git repo**: `git@github.com:tomgreg83/hangszer.git` (private, branch `main`). The game around it (`~/Desktop/dev/The Cosmic Key/`) is a separate repo, and the `CLAUDE.md` one folder up is about that game, not GT83.
- **Do not touch `~/Desktop/dev/OutRev`.**

## State right now
- Committed and pushed to `origin/main` (2026-12-13): ring modulator and gliding, the new panel look, master gain, the GT83 rename, chords in the Godot demo, the presets in their own file and 31 new knobs. Commit and push only when he asks.
- He tested in Bitwig the build with ring modulator, gliding and the new look: "it works great". He has not yet confirmed the GT83 rename in Bitwig.
- **Built and installed 2026-12-13:** the presets in their own file, and 31 new knobs (see below). He is about to test them; no verdict yet on the sound or the panel.
- Ways back (git-ignored): `bin/before-gt83/` (the tested build and its source), `bin/before-presets/` (plug-in before the presets), `bin/before-movement/` (source and plug-in before the 31 new knobs), `bin/before-more-presets/` (before the last eight presets), `bin/before-effects/` (before echo and reverb).

## Who this is for
Tamas is an art director and graphic designer with some coding knowledge, new to music programming.
- Plain language, short answers, the literal ask. Ask when something is vague. Say what a command is for before running several.
- He dislikes wasted effort, extra tools, workarounds and vague proposals. If something fails, fix the real cause.
- Before a change that could break something (a rename, say), say plainly what is at risk and keep a way back.
- **He judges looks as an art director: show him a picture.**
- **The point is knobs:** he designs sounds himself. Add controls that widen the range; do not tune sounds back and forth with him.
- No multi-gigabyte downloads on this Mac.
- Tests run headless, with a wall-clock limit, one or two processes at a time.

## What GT83 is now
- **Two layers per note**, each: saw + square + noise, high-pass, low-pass (both resonant), then the sine joins (it skips the filters, as on the CS-80), a filter sweep, a volume envelope, and how hit speed and key pressure change brightness and loudness.
- **Shared:** one LFO, stereo chorus, ring modulator with its own speed sweep, gliding (smooth or semitone steps), master brightness and resonance, filters following the keyboard, small per-note differences, pitch wheel range, master gain. 16 voices (about 4% of one core on the M5 Pro, 6% with every new feature on).
- **Added 2026-12-13 (31 knobs, all off unless turned up, so the presets sound as before):** voice differences (each of the 16 voices keeps its own offsets; our own numbers); LFO shapes and one LFO per note; hit speed to pitch bend; pressure to LFO speed, vibrato and wah; tremolo (together or side to side); wave curve, triangle, 12/24 dB filters, layer 1 octave, a fifth up per layer; unison (takes voices: 4 means 4 notes); brightness and loudness towards the ends of the keyboard; Sustain II; expression pedal (CC 11) and pedal to wah. Simpler than it could be: the noise LFO shape is one noise for all notes.
- **112 knobs.** 19 presets: Sweep brass (the starting one), Slow swell, Hollow lead, Wind, Gong, Pure sine, plus Strings, Brass, Flute, Electric piano and Organ, converted from the CS-80 manual's factory patch charts (2026-12-13; he has not heard them yet, and their Level was set by measurement so they do not distort). Both drop-downs read the one list. They do not move the master gain. None uses the new knobs yet.
- **GT83's own sounds**, in `engine/presets_own.inc` (2026-12-13, designed on its knobs, he has not heard them): Copper horns, Night strings, Slow tide, Neon lead, Glass harp, Floor bass, Iron bells, Dust choir.
- **Eight more presets on this Mac only**, in `engine/presets_local.inc` (git-ignored, so not on GitHub and not backed up by git). `presets.h` includes the file when it is there.
- **Echo and reverb** (added 2026-12-13, `engine/effects.h`, off by default): echo with time, repeats, tone, wobble, side to side; reverb with length, tone, gap. In the engine so a sound carries them into any app. Godot also has its own effects, and Bitwig's can be used instead. A soft limit holds peaks under full scale only while one of them is on. The Godot demo has no sliders for them.
- **Plug-in input:** notes, pitch wheel, sustain pedal, expression pedal (CC 11), channel and per-note pressure, per-note tuning and pressure from Bitwig's note expressions. The mod wheel does nothing (he maps it in Bitwig if wanted).
- **Panel** (Mac only), 1222 x 806: a row per layer and three shared rows. Brushed metal, raised plates, sunken graphs with points to drag, metal knobs (silver = what you reach for while playing), saturated section colours, master gain bottom right. Drag up/down, Shift for fine, double-click resets. Title: Microgramma Extd D Bold as outlines, so no font file is shipped.

## Files
| Where | What |
|---|---|
| `engine/params.h`, `engine/presets.h`, `engine/synth.h`, `engine/effects.h` | The sound. Plain C++: **never include Godot or plug-in code here.** `params.h` lists every knob, `presets.h` every preset. |
| `plugin/hangszer_clap.cpp` | The CLAP plug-in (16 knob pages for Bitwig, saved with the project). |
| `plugin/panel_layout.h` | Where everything sits, plain C++. |
| `plugin/panel_mac.mm`, `panel_art_mac.h`, `title_gt83.h` | Mac drawing and mouse. |
| `plugin/test_plugin.cpp`, `test_panel_mac.mm` | Headless tests; the panel test writes `bin/panel.png`. |
| `godot_ext/`, `synth.gdextension` | The engine as a Godot extension (Mac line only). |
| `demo.*`, `synth_panel.gd` | Godot demo. Its synth panel shows **layer 1 only**. |
| `modal_instrument.gd`, `music_state.gd`, `instrument_recipe.gd`, `recipe_panel.gd` | The older mode-based instrument and overtone sound, in GDScript. Starting point for Next. |

## Rules that are easy to break
- **The engine only creates sound** (his decision, 2026-12-13). Modes, chords and anything else that chooses notes is a separate layer on top: in the Godot app, or the DAW's own tools (Bitwig already has mode constraint and chords, so the plug-in needs neither).
- **Add new knobs only at the END** of the list in `params.h`, and give every preset in `presets.h` a value for them (a missing one becomes 0 without warning). Then update the knob count in `test_demo.gd`.
- **Keep the plug-in id `dev.hangszer.synth`** and the file name `HangszerSynth.clap`: hosts find the plug-in by the id. "hangszer" (Hungarian for instrument) is the old name, kept on purpose; he may rename the repo later.
- He is not worried about older saved sounds yet: no compatibility code.
- In the Mac panel code, avoid type names macOS already uses (`Point`, `Handle`).

## Build and test (run from this folder)
Plug-in: build, test, and replace the one installed copy in `~/Library/Audio/Plug-Ins/CLAP/`. Leave off `install` to only build and test. He restarts Bitwig afterwards.
```bash
sh plugin/build_mac.sh install
```
Godot extension, after engine changes:
```bash
PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=thirdparty/scons python3 -m SCons arch=arm64 -j12
```
Godot tests:
```bash
for t in test_demo test_modal_instrument test_music_state test_recipe; do perl -e 'alarm 90; exec @ARGV' /Applications/Godot.app/Contents/MacOS/Godot --headless --path . --script $t.gd; done
```
Tools in `thirdparty/` (git-ignored): godot-cpp `godot-4.5-stable` (runs in Godot 4.7.1), SCons 4.11.1, CLAP 1.2.11. Compiler: Apple Command Line Tools. A fresh clone needs them again, and one `--headless --import`.

## The CS-80 manual
Yamaha's owner's manual is in `thirdparty/reference/cs80/` (copyrighted, never commit). Signal diagram p. 41, filter and envelope p. 33-35, factory patch charts p. 28-30, ring modulator p. 13-14 and 37, time ranges p. 49. No circuit values or filter frequencies, so sound is judged by ear. No trusted service manual found.

## Next (2026-12-13)
- **Make the Godot side reusable** in his astronomy app or any app: his own built-in sound engine. Suggested, not agreed: one folder, `addons/gt83/` (extension, binaries, a few GDScript helpers), that copies into any Godot project.
- **Modes and chords are on the Godot side, above the engine.** Chords (2026-12-13): `music_state.gd` `degree_to_chord` takes every other note of the mode; in the demo, C switches single / 3 / 4 notes (synth only). He has not tried it by ear. Which chord follows which belongs to generated music, later. `music_state.gd` has the modes, and mode switching in the demo works with the C++ synth (checked 2026-12-13, held notes follow too). Only raw note numbers (a piano or MIDI keyboard, which the demo does not take) would still need moving into the mode. When a key is outside the mode it should still play, moved into the mode (his words: a silent key is bad UX).
- **Music playing by itself: not to be started.** He has not thought out how it should work.
- Still unknown: what "environment" means in the astronomy app (which values it would hand to the music).
- `SynthStream` offers: note on / off / move with velocity, knobs, ready-made sounds. Since 2026-12-13 also per-note bend, pitch wheel, pressure, sustain and expression pedals (checked by measuring Godot's audio). He says the astronomy app (Universum) will use bend.
- Notes sent from GDScript take effect at the start of the next audio block, so a rhythm driven from GDScript will be slightly uneven. Deal with that when the generator is designed.
- One `SynthStream` is one sound. Several layers mean several players.
- `synth.gdextension` has **only the Mac debug line**. The astronomy app is on his Windows PC, so it needs a Windows build (and release builds for export).
- godot-cpp, CLAP and Godot are MIT-licensed, which allows closed-source use.

### Decided earlier about generated music (November), still useful
- The mood comes from the mode (Lydian bright, Mixolydian open, Dorian warm, Aeolian sad, Phrygian tense, Locrian unstable).
- Usually the host app changes the mode; handing it to the player can come later.
- Sound: two sweeping pad layers plus sparse other sounds. Rules (step or leap, rests, note lengths, chords as scale degrees, tempo) were to live in a JSON file.
- The astronomy app is Godot with GDScript, on GitHub, built mainly in VR. It is not on this Mac: do not touch it until he says.

## Where to take the sound (asked 2026-12-13, nothing agreed)
- He is open to going beyond the CS-80 (a third oscillator, anything).
- **Built 2026-12-13** ("Yes, build it"): everything the manual had and the engine lacked (p. 8-14), plus voice differences, wave curve, triangle, 12/24 dB and unison. The ribbon is left to the pitch wheel.
- **Not built:** sample-and-hold, tempo sync and left/right movement for the LFO; other effects (phaser, distortion and more); key pressure cannot bring in a silent layer.

## Also open (not started)
- Not tried on real hardware: the pressure knobs (he has a keyboard with aftertouch, apart from the Keystation 61 at the Mac).
- At his Windows PC: a Windows build, its own plug-in panel drawing (only the layout carries over), and VR.
- Later: Linux build for Bitwig.

Older handoff notes are in git history (`git log -- HANDOFF.md`).
