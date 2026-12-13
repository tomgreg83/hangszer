# GT83: handoff

Rewritten 2026-12-13 for a fresh session. Keep it current: change what is out of date instead of adding notes at the end.

## Read this first
- **GT83** is Tamas's synth, inspired by the Yamaha CS-80: a Bitwig plug-in first, plus a Godot demo app. The name is his initials (family name first) and birth year. **Not "The Cosmic Key"**: he may use that for a game.
- So far the focus was the Bitwig plug-in. **Next: modes, and the Godot side as a reusable sound engine** (see Next below). Desktop only for now.
- This folder is its **own git repo**: `git@github.com:tomgreg83/hangszer.git` (private, branch `main`). The game around it (`~/Desktop/dev/The Cosmic Key/`) is a separate repo, and the `CLAUDE.md` one folder up is about that game, not GT83.
- **Do not touch `~/Desktop/dev/OutRev`.**

## State right now
- Everything up to and including this handoff is committed and pushed to `origin/main` (2026-12-13): ring modulator and gliding, the new panel look, master gain, the GT83 rename. Commit and push only when he asks.
- He tested in Bitwig the build with ring modulator, gliding and the new look: "it works great". He has not yet confirmed the GT83 rename in Bitwig.
- A copy of that tested build and its source is in `bin/before-gt83/` (git-ignored).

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
- **Shared:** one LFO, stereo chorus, ring modulator with its own speed sweep, gliding (smooth or semitone steps), master brightness and resonance, filters following the keyboard, small per-note differences, pitch wheel range, master gain. 16 notes (about 3% of one core on the M5 Pro).
- **71 knobs.** Ready-made sounds: Sweep brass (the starting one), Slow swell, Hollow lead, Wind, Gong, Pure sine. They do not move the master gain.
- **Plug-in input:** notes, pitch wheel, sustain pedal, channel and per-note pressure, per-note tuning and pressure from Bitwig's note expressions. The mod wheel does nothing (he maps it in Bitwig if wanted).
- **Panel** (Mac only), 1118 x 586: a row per layer and a shared row. Brushed metal, raised plates, sunken graphs with points to drag, metal knobs (silver = what you reach for while playing), saturated section colours, master gain bottom right. Drag up/down, Shift for fine, double-click resets. Title: Microgramma Extd D Bold as outlines, so no font file is shipped.

## Files
| Where | What |
|---|---|
| `engine/params.h`, `engine/synth.h` | The sound. Plain C++: **never include Godot or plug-in code here.** `params.h` lists every knob and ready-made sound. |
| `plugin/hangszer_clap.cpp` | The CLAP plug-in (10 knob pages for Bitwig, saved with the project). |
| `plugin/panel_layout.h` | Where everything sits, plain C++. |
| `plugin/panel_mac.mm`, `panel_art_mac.h`, `title_gt83.h` | Mac drawing and mouse. |
| `plugin/test_plugin.cpp`, `test_panel_mac.mm` | Headless tests; the panel test writes `bin/panel.png`. |
| `godot_ext/`, `synth.gdextension` | The engine as a Godot extension (Mac line only). |
| `demo.*`, `synth_panel.gd` | Godot demo. Its synth panel shows **layer 1 only**. |
| `modal_instrument.gd`, `music_state.gd`, `instrument_recipe.gd`, `recipe_panel.gd` | The older mode-based instrument and overtone sound, in GDScript. Starting point for Next. |

## Rules that are easy to break
- **Add new knobs only at the END** of the list in `params.h`, and give every ready-made sound a value for them (a missing one becomes 0 without warning). Then update the knob count in `test_demo.gd`.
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

## Next (asked 2026-12-13)
What he asked for:
1. **Update the Godot part** so the engine is **reusable in his astronomy app, or any app**: a built-in, own (proprietary) sound engine that can be interactive and **generate music using different modes, depending on settings or environment**. The approach is open: do whatever is best.
2. **Modes are the next feature**, in the engine, so the VST gets them too.

He gave freedom on how. Still show him a short, concrete plan before building.

### What exists today (checked in the code)
- Modes live only in GDScript: `music_state.gd` (ionian to locrian and chromatic, scale degree to MIDI note, `changed` signal). The C++ engine knows nothing about modes.
- `SynthStream` (the Godot class) offers: note on / off / move with velocity, knobs by index with name and section, ready-made sounds. **Not offered:** pressure, pitch bend, sustain pedal, per-note tuning (the engine has them all).
- Notes sent from GDScript take effect at the start of the next audio block, with no timestamp, so a rhythm driven from GDScript will be slightly uneven.
- One `SynthStream` is one sound. Several layers mean several players.
- `synth.gdextension` has **only the Mac debug line**. The astronomy app is on his Windows PC, so it needs a Windows build (and release builds for export) before it can use any of this.

### Suggested direction (mine, not yet agreed)
- Put modes, and later the note generator, in `engine/` as plain C++. Godot and the VST then share one implementation, timing is exact, and other apps can wrap the same code.
- Package the Godot side as one folder, `addons/gt83/` (extension, binaries, a few GDScript helpers), that copies into any Godot project. The host app only sets things like mode, home note and mood.
- godot-cpp, CLAP and Godot are MIT-licensed, which allows closed-source use.

### Ask him first
- In the VST, what should a mode do: keep played keys inside the mode, build chords from one key, play by itself, or several of these?
- What "environment" means in the astronomy app: which values the app would hand to the music.
- Which comes first, modes in the VST or the Godot packaging.

### Decided earlier about generated music (November), still useful
- The mood comes from the mode (Lydian bright, Mixolydian open, Dorian warm, Aeolian sad, Phrygian tense, Locrian unstable).
- Usually the host app changes the mode; handing it to the player can come later.
- Sound: two sweeping pad layers plus sparse other sounds. Rules (step or leap, rests, note lengths, chords as scale degrees, tempo) were to live in a JSON file.
- The astronomy app is Godot with GDScript, on GitHub, built mainly in VR. It is not on this Mac: do not touch it until he says.

## Also open (not started)
- Sound: more LFO shapes, pitch settings in fifths, tremolo, brightness and loudness balance across the keyboard.
- Not tried on real hardware: the pressure knobs (he has a keyboard with aftertouch, apart from the Keystation 61 at the Mac).
- At his Windows PC: a Windows build, its own plug-in panel drawing (only the layout carries over), and VR.
- Later: Linux build for Bitwig.

Older handoff notes are in git history (`git log -- HANDOFF.md`).
