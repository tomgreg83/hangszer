# GT83: handoff

Rewritten 2026-12-13 for a fresh session. Keep it current: change what is out of date instead of adding notes at the end.

**How the engine works and how an app uses it: `ENGINE.md`.** Keep it current when knobs or Godot calls change.

## Read this first
- **GT83** is Tamas's synth, inspired by the Yamaha CS-80: a C++ engine, a Bitwig plug-in and a Godot demo app. The name is his initials (family name first) and birth year. **Not "The Cosmic Key"**: he may use that for a game.
- The plug-in came first. **The focus now is the engine inside Godot**, to make sound that reacts to what an app is doing (see "Next").
- This folder is its **own git repo**: `git@github.com:tomgreg83/hangszer.git` (branch `main`; **public** as of 2026-12-13: he asked for it to be private, which waits until he can sign in to GitHub; pushing from this Mac works without that). The game around it (`~/Desktop/dev/The Cosmic Key/`) is a separate repo, and the `CLAUDE.md` one folder up is about that game, not GT83.
- **Do not touch `~/Desktop/dev/OutRev`.**

## State right now
- Commit and push only when he asks. Check `git status` for what is where.
- **Clock and arpeggiator, 2026-12-13** (`engine/arp.h`, knobs 122-125, `note_on_beat` in Godot). Built, tested by measurement, installed, committed; **not tried by him**, not checked inside Bitwig itself. Before it: `bin/before-clock/`. Ready-made sounds leave the arpeggiator alone.
- **Linux and Windows, 2026-12-13** (he wants GT83 on all three, and chose to keep Windows). One set of code: the panel draws itself (`plugin/paint.h`, `panel_art.h`, `panel_view.h`) and each system has only a window file. **GitHub now builds both and the plug-in tests pass** (`89e22c8`), with the Godot library; downloads `gt83-windows` and `gt83-linux` are on the run's page (kept until 2027-03-14). **Neither has been opened on a real computer**: no window, mouse or host has been tried there. Windows compiles with clang: with MinGW 16 notes took 36% of a core, with clang 16.8%. A failed build prints its error lines as public annotations.
- **Panel redone for reading and looks, 2026-12-13** (installed, committed and pushed, not checked inside Bitwig; he said "this is great, it's getting there"): he could not read the Michroma text, headings least of all. All text is now TeX Gyre Heros (free Helvetica twin, GUST licence in `plugin/fonts/`, shipped with the plug-in), regular and bold; only the GT83 logo is unchanged; Michroma is gone. He asked for no divider lines under section names ("less is more"), and for graphs that are not black screens but stand off the brushed metal with a drop shadow, "breaking the fourth wall": a metal-bar version was tried and dropped: each graph is now one line, the same width (1.75) and colour as the knob rings (rings halved, he asked), with no fill, floating on its shadow; its points are hollow rings in the same colour, the line stopping at their edge, and the blue is more saturated (0x3AA3FF, he asked). Before all this: `bin/before-heros/`.
- **Ambient drone for his astronomy app, 2026-12-13** (`ambient_drone.gd`, screen `ambient.tscn`, `test_ambient.gd`; guide: ENGINE.md section 11). The app is **Physis** (on his GitHub and PC; earlier written Universum/Univerzum; do not download or touch it until he says). He wants: droney, relaxing, wide, spacey (Vangelis, Cosmos as inspiration); two or three alternating bass notes, a very slow simple melody; a mode per scale (solar system, interstellar, galaxy and beyond) with slow change so it never repeats; at the galactic centre a slightly quicker, elegant arpeggio in a couple of layers over the bass; every engine knob reachable from Godot and moved by waves of different speeds or by what the app is doing. Theory and timing of the drone live in GDScript, the arpeggio's beat in the engine. **He heard it (2026-12-13): nice but thin, no CS-80-like depth, too little movement on a held note.** Cause measured: the filters were almost closed on low notes (KBD Follow closes them further), hiding the movement in the overtones. A one-note clip with filters opened, slow filter sweeps, more resonance and Godot's phaser he called **beautiful** (`bin/listen/drone/GT83 one note, three ways.m4a`, third part); that is now the drone's `Deep swell`. Added the same day at his request: the phaser, and glides of a second or more that come and go by view (`gliding`). **He has not yet heard the drone with these.** Before them: `bin/before-deep/`. His Bitwig audio exports came out silent (probably nothing on the arrange timeline; not confirmed). His own GT83 sound that day was Night strings with Volume +6 and wide pan: one key peaks over full scale, the held note moves little (about 2 dB) and is very wide; Deep swell with the phaser moves about twice as much or more.
- **Four new sounds, 2026-12-13:** Bright bell, Temple bell (very large reverb), Sweep pad (slow filter sweep, hold a low key) and Bright strings, set by measurement from recordings he gave (not in the repo). He loves the bell and the pad most and wants the bell maybe brighter still. In the drone, `ring_bell()` is for **selecting something in the astronomy app**: one bright strike, deep reverb; on its own it rings only rarely. **He has not yet judged the four** (`bin/listen/sounds/`, his recording then GT83). The bells are two near-sines through the ring modulator at a fixed 205 Hz. **He then listened:** Sweep pad and Bright strings great. Bright bell sounded like two hits (layer I blipped, dipped 19 dB, came back): fixed with a long decay on layer I, and **he says it is good**. **Temple bell is not there**: what he hears in the recording is wide, pleasant and spacey; ours sounds flat, cheap and painful to him. Turning knobs (unison, chorus, vibrato, tone) did not get there, so it was left as first made. In the recording each tone is a small cloud of pitches wobbling about 4 times a second; ours are single thin lines. **Then fixed, 2026-12-13:** a second reverb in the engine, knob **Reverb Cloud** (the newest, at the end of the list): shimmer before the room, 16 drifting echoes, softer highs, narrow. He heard the test version and said it makes it **a lot better**. Temple bell uses it; every other sound has it at 0. Possible next knobs he was told about: shimmer speed and width (fixed now). Do not tune it by scores for long: give him a few clearly different versions.
- **Later idea, needs planning with him first:** the Godot instrument app becomes a **VR instrument**: controllers moving in 3D play it and shape every setting, a new intuitive way instead of knobs. Separate from the astronomy app. Do not build it unasked.
- **His computer:** he works and records on it. Never run anything that uses many cores (build with `-j1`, one test at a time; it heated up and he was upset), and open no window without asking.
- **Warmth work, 2026-12-13,** after he said the sounds were thin, not warm, and off even with Detune 0. Causes found: the saw was upside down against the square and sine and cancelled the lowest tone (up to 34 dB); chords overloaded the output's soft clipper; the chorus bent pitch about 32 cents with no depth control. Fixed, and added Chorus depth, Drive, Warmth and Drift. Every preset but Pure sine got depth 0.35, Drive 0.25, Warmth 0.4, Drift 0.2.
- **Bass, pan and limits, same day,** after he said it still lacked bass. The sounds converted from slider positions (5 from the manual, 8 local) had filters far too closed and some envelope times far too long: cut-offs, envelope depth and times redone; key follow 0.75 instead of 1. Added Bass and the Pan section (sweep left and right, layers apart). Raised many knob limits (he finds low caps pointless; long attacks are welcome) and made resonance ring much harder at the top. **He has not heard it yet; he means to test it on 2026-12-13.** Before and after clips: `bin/listen/`.
- **Width and depth, 2026-12-13** (he said the sounds lacked wide depth and asked for it built as a sound designer would). Cause: effects settings, not the voices. Most converted sounds had no chorus, short reverbs and a short narrow echo. Now: chorus moves as a triangle from a shorter delay and leaves the bass centred; the reverb's two sides are independent and wider; every sound but Pure sine has chorus, reverb and/or delay. **He listened and says it is much better** (2026-12-13); not yet judged sound by sound. Clips: `bin/listen/width/`. Before it: `bin/before-space/`.
- **Names are now the CS-80's** (he wants names every musician knows): VCO, VCF HPF/RES H/LPF/RES L, VCF EG IL/AL, VCA, Sub Osc (LFO), Feet, Touch, Portamento, Delay. Knob numbers did not change, so Bitwig projects still load; the Godot demo's Save keys changed (no saved sound existed). A beginner's picture guide he asked for: `bin/guide/GT83 how it works.html`.
- **Naming, brainstorm only:** he likes "The Cosmic Key" for the synth and engine too, told apart from the possible game. Suggested "Cosmic Key CK-83". Rename nothing until he decides.
- Still possibly "off" by design: "Note spread" tunes each note a few cents apart, and PWM sounds like slight detuning. Both are knobs.
- The history was rewritten on 2026-12-13. A clone made before that day must be deleted and cloned again, never pushed from.
- The plug-in installed on this Mac is the latest build.
- **He has confirmed little of the recent work by ear or eye.** He tested the build with ring modulator, gliding and the new look ("it works great"). No verdict yet on the 31 movement and playing knobs, echo and reverb, the newer presets, the Presets menu or the GT83 name in Bitwig.
- Ways back (git-ignored): `bin/before-gt83/`, `bin/before-presets/`, `bin/before-movement/`, `bin/before-more-presets/`, `bin/before-effects/`, `bin/before-warmth/` (the engine with all local presets, and the plug-in as installed before), `bin/before-bass/` (the same, after the warmth work), `bin/before-space/` (before the width work and the new names), and `bin/before-history-clean.bundle`.

## Who this is for
Tamas is an art director and graphic designer with some coding knowledge, new to music programming.
- Plain language, short answers, the literal ask. Ask when something is vague. Say what a command is for before running several.
- He dislikes wasted effort, extra tools, workarounds and vague proposals. If something fails, fix the real cause.
- Say "not built yet", not "cannot", when something is only missing.
- Before a change that could break something (a rename, say), say plainly what is at risk and keep a way back.
- **He judges looks as an art director: show him a picture.**
- **The point is knobs:** he designs sounds himself. Add controls that widen the range; do not tune sounds back and forth with him.
- No multi-gigabyte downloads on this Mac.
- Tests run headless, with a wall-clock limit, one or two processes at a time.

## What GT83 is now
- **The engine:** two layers per note, 16 voices, 122 knobs, echo and reverb. `ENGINE.md` describes all of it. About 8% of one core on the M5 Pro for 16 notes, 10% with every feature on.
- **Presets:**
  - 23 in the project: 11 in `engine/presets.h` (five of them converted from the CS-80 manual's patch charts) and 12 designed on GT83's knobs in `engine/presets_own.inc` (Copper horns, Night strings, Slow tide, Neon lead, Glass harp, Floor bass, Iron bells, Dust choir, Bright strings, Sweep pad, Bright bell, Temple bell).
  - **8 more on this Mac only**, in `engine/presets_local.inc`: git-ignored, so **never push it**, and git does not back it up. `presets.h` includes it when it is there.
- **Plug-in:** input from notes, pitch wheel, sustain and expression pedals, channel and per-note pressure, and Bitwig's note expressions. The mod wheel does nothing (he maps it in Bitwig). Its "Presets" menu shows the preset last picked and is saved with the project.
- **Panel** (all systems), 1384 x 728: a row per layer, a master column beside them, and three shared rows. Brushed metal, raised plates, raised metal graphs with points to drag, metal knobs (silver = what you reach for while playing), its own preset menu. Drag up/down, Shift for fine, double-click resets.
  - His design calls (2026-12-13): **three colours only**, muted ochre (makes the sound), mint (shapes and moves it), marine blue (loudness and playing); no pink. **Readable comes first**: Helvetica-like text, headings included. Short graphs. He judges from pictures: show one before asking.
  - `plugin/make_font.py` turns the fonts into shapes (`font_heros.h`), so nothing loads a font at run time. Title: Microgramma Extd D Bold as outlines. Graph shadows must stay within the area `panel_view.h` cleans up (knobs start just below); `test_view` catches it.
  - Windows and Linux follow the host's screen scale; small text at 100% scale on a 1080p screen is untried.
- **Godot:** `SynthStream` has notes, knobs, presets, per-note bend, pitch wheel, pressure, and the sustain and expression pedals. The playing controls were checked once by recording Godot's audio; no test in the project covers them. The demo's sliders show **layer 1 only**.

## Files
| Where | What |
|---|---|
| `ENGINE.md` | The guide: sound, knobs, Godot calls, pairing data with sound. |
| `engine/params.h`, `synth.h`, `effects.h`, `presets*` | The sound. Plain C++: **never include Godot or plug-in code here.** `params.h` lists every knob. |
| `plugin/hangszer_clap.cpp` | The CLAP plug-in (19 knob pages for Bitwig, saved with the project). |
| `plugin/panel_layout.h` | Where everything sits, plain C++. |
| `plugin/panel_view.h`, `panel_art.h`, `paint.h` | What the panel looks like and does, on every system. |
| `plugin/panel_mac.mm`, `panel_win.cpp`, `panel_x11.cpp` | One window file per system: change these only for window or mouse plumbing. |
| `plugin/build.sh`, `.github/workflows/build.yml` | Build and test here; GitHub builds Windows and Linux. |
| `plugin/test_plugin.cpp`, `test_view.cpp`, `test_panel_mac.mm` | Headless tests. `test_view` writes `bin/panel_view.bmp` and `panel_menu.bmp`; the Mac one `bin/panel.png`. |
| `godot_ext/`, `synth.gdextension` | The engine as a Godot extension (Windows and Linux libraries build on GitHub; never loaded in Godot there). |
| `demo.*`, `synth_panel.gd` | Godot demo. |
| `modal_instrument.gd`, `music_state.gd`, `instrument_recipe.gd`, `recipe_panel.gd` | The mode-based instrument, modes and chords, and the older overtone sound, in GDScript. |

## Rules that are easy to break
- **The engine only creates sound** (his decision). Modes, chords, tempo and anything else that chooses or times notes is a layer on top: in the app, or the DAW's own tools.
- **Add new knobs only at the END** of the list in `params.h`, and give every preset a value in **all three** of `presets.h`, `presets_own.inc` and `presets_local.inc` (a missing one becomes 0 without warning). Then update the knob count in `test_demo.gd` and the tables in `ENGINE.md`.
- **Keep the plug-in id `dev.hangszer.synth`** and the file name `HangszerSynth.clap`: hosts find the plug-in by the id. "hangszer" (Hungarian for instrument) is the old name, kept on purpose.
- He is not worried about older saved sounds yet: no compatibility code.
- In panel code, mind words the systems already own: macOS types (`Point`, `Handle`), Windows macros (`small`, `near`, `far`), X11's (`None`, `Window`).

## Build and test (run from this folder)
Plug-in: build, test, and replace the one installed copy in `~/Library/Audio/Plug-Ins/CLAP/`. Leave off `install` to only build and test. He restarts Bitwig afterwards.
```bash
sh plugin/build.sh install
```
Godot extension, after changes in `engine/` or `godot_ext/`:
```bash
PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=thirdparty/scons python3 -m SCons arch=arm64 -j1
```
Godot tests:
```bash
for t in test_demo test_modal_instrument test_music_state test_recipe; do perl -e 'alarm 90; exec @ARGV' /Applications/Godot.app/Contents/MacOS/Godot --headless --path . --script $t.gd; done
```
Tools in `thirdparty/` (git-ignored): godot-cpp `godot-4.5-stable` (runs in Godot 4.7.1), SCons 4.11.1, CLAP 1.2.11. Compiler: Apple Command Line Tools. A fresh clone needs them again, and one `--headless --import`.

## The CS-80 manual
Yamaha's owner's manual is in `thirdparty/reference/cs80/` (copyrighted, never commit). Signal diagram p. 41, filter and envelope p. 33-35, factory patch charts p. 28-30, ring modulator p. 13-14 and 37, time ranges p. 49. No circuit values or filter frequencies, so sound is judged by ear. No trusted service manual found.

## Next
**The goal:** plug GT83 into **Universum**, his VR-first astronomy app based on real science (Godot, GDScript, on GitHub, on his Windows PC, not on this Mac: do not touch it until he says). Layers of star and galaxy data drive the engine's knobs and notes. He calls it an artistic experiment to refine as we go, and says it will definitely use pitch bend.

Suggested steps, **none agreed yet**:
1. **Try the Windows Godot library** on his PC, and make release builds: `synth.gdextension` lists debug ones only.
2. A **drop-in folder** (`addons/gt83/`: extension, binaries, a few GDScript helpers) that copies into any Godot project.
3. Delay time and LFO speed locked to the clock (not asked for yet).

**Music playing by itself: not to be started.** He has not thought out how it should work.

### Decided earlier about generated music (November), still useful
- The mood comes from the mode (Lydian bright, Mixolydian open, Dorian warm, Aeolian sad, Phrygian tense, Locrian unstable).
- Usually the host app changes the mode; handing it to the player can come later.
- Sound: two sweeping pad layers plus sparse other sounds. Rules (step or leap, rests, note lengths, chords as scale degrees, tempo) were to live in a JSON file.
- When a key is outside the mode it should still play, moved into the mode (his words: a silent key is bad UX).

## Also open (not started)
- Sound: he is open to going beyond the CS-80 (a third oscillator, anything). Not built: sample-and-hold, tempo sync and left/right movement for the LFO; phaser, distortion and other effects; key pressure cannot bring in a silent layer.
- Not tried on real hardware: the pressure knobs (he has a keyboard with aftertouch, apart from the Keystation 61 at the Mac).
- Try the Windows and Linux plug-ins on real machines.
- godot-cpp, CLAP and Godot are MIT-licensed, which allows closed-source use.

Older handoff notes are in git history (`git log -- HANDOFF.md`).
