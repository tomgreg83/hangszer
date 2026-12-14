# GT83: handoff

Rewritten 2026-12-13 for a fresh session. Keep it current: change what is out of date instead of adding notes at the end.

**How the engine works and how an app uses it: `ENGINE.md`.** Keep it current when knobs or Godot calls change.

## Read this first
- **GT83** is Tamas's synth, inspired by the Yamaha CS-80: a C++ engine, a Bitwig plug-in and a Godot demo app. The name is his initials (family name first) and birth year. **Not "The Cosmic Key"**: he may use that for a game.
- The plug-in came first. **The focus now is the engine inside Godot**, to make sound that reacts to what an app is doing (see "Next").
- This folder is its **own git repo**: `git@github.com:tomgreg83/hangszer.git` (branch `main`; **public** as of 2026-12-13: he asked for it to be private, which waits until he can sign in to GitHub; pushing from this Mac works without that). The game around it (`~/Desktop/dev/The Cosmic Key/`) is a separate repo, and the `CLAUDE.md` one folder up is about that game, not GT83.
- **Do not touch `~/Desktop/dev/OutRev`.**

## State right now
- Commit and push only when he asks. Check `git status` for what is where. GitHub's Windows and Linux builds passed on every push up to `978fcb9`.
- **What he has judged by ear:** likes the ring modulator, gliding and the new look, the width work ("much better"), Sweep pad, Bright strings, Bright bell, the Cloud reverb ("a lot better") and the phaser on a drone note ("beautiful"). **Not judged yet:** the warmth and bass work, the arpeggiator, Reverb Width, the drone as a whole with phaser and glides, and most older ready-made sounds.
- **Clock and arpeggiator** (`engine/arp.h`, knobs 122-125, `note_on_beat` in Godot). Tested by measurement; **not tried by him**, not checked inside Bitwig. Before it: `bin/before-clock/`. Ready-made sounds leave the arpeggiator alone.
- **Linux and Windows, 2026-12-13** (he wants GT83 on all three, and chose to keep Windows). One set of code: the panel draws itself (`plugin/paint.h`, `panel_art.h`, `panel_view.h`) and each system has only a window file. **GitHub builds both and the plug-in tests pass**, with the Godot library; downloads `gt83-windows` and `gt83-linux` are on the run's page (kept until 2027-03-14). **Neither has been opened on a real computer**: no window, mouse or host has been tried there. Windows compiles with clang: with MinGW 16 notes took 36% of a core, with clang 16.8%. A failed build prints its error lines as public annotations.
- **Panel redone for reading and looks, 2026-12-13** (he said "this is great, it's getting there" and has used it in Bitwig since): he could not read the Michroma text, headings least of all. All text is now TeX Gyre Heros (free Helvetica twin, GUST licence in `plugin/fonts/`, shipped with the plug-in), regular and bold; only the GT83 logo is unchanged; Michroma is gone. He asked for no divider lines under section names ("less is more"), and for graphs that are not black screens but stand off the brushed metal with a drop shadow, "breaking the fourth wall": a metal-bar version was tried and dropped: each graph is now one line, the same width (1.75) and colour as the knob rings (rings halved, he asked), with no fill, floating on its shadow; its points are hollow rings in the same colour, the line stopping at their edge, and the blue is more saturated (0x3AA3FF, he asked). Before all this: `bin/before-heros/`.
- **Ambient drone for his astronomy app, 2026-12-13** (`ambient_drone.gd`, the demo's Drone tab `drone_panel.gd`, `test_ambient.gd`; guide: ENGINE.md section 11). The app is **Physis** (on his GitHub and PC; earlier written Universum/Univerzum; do not download or touch it until he says). He wants: droney, relaxing, wide, spacey (Vangelis, Cosmos as inspiration); two or three alternating bass notes, a very slow simple melody; a mode per scale (solar system, interstellar, galaxy and beyond) with slow change so it never repeats; at the galactic centre a slightly quicker, elegant arpeggio in a couple of layers over the bass; every engine knob reachable from Godot and moved by waves of different speeds or by what the app is doing. Theory and timing of the drone live in GDScript, the arpeggio's beat in the engine. **He heard it (2026-12-13): nice but thin, no CS-80-like depth, too little movement on a held note.** Cause measured: the filters were almost closed on low notes (KBD Follow closes them further), hiding the movement in the overtones. A one-note clip with filters opened, slow filter sweeps, more resonance and Godot's phaser he called **beautiful** (`bin/listen/drone/GT83 one note, three ways.m4a`, third part); that is now the drone's `Deep swell`. Added the same day at his request: the phaser, and glides of a second or more that come and go by view (`gliding`). **Not judged by him with these yet** (he went to try the Godot app at the end of 2026-12-13). Before them: `bin/before-deep/`. His Bitwig audio exports came out silent (probably nothing on the arrange timeline; not confirmed).
- **Four newest sounds** (Bright bell, Temple bell, Sweep pad, Bright strings), set by measurement from recordings he gave (not in the repo). He likes all four now. He loves the bell and the pad most and may want the bell brighter still. The bells are two near-sines through the ring modulator at a fixed 205 Hz. Bright bell first sounded like two hits because layer I blipped and dipped before arriving: give a bell layer a long decay.
- **The Cloud reverb** (knobs **Reverb Cloud** and **Reverb Width**): a shimmer into 16 drifting echoes with softer highs. It came from Temple bell sounding flat and cheap to him however the knobs were turned: in his recording each tone is a cloud of pitches wobbling about 4 times a second, ours were single thin lines, and the plain reverb barely moves. Only Temple bell has Cloud up (Width 10%; every other sound 60%). Its tail is quieter than the plain room's at the same Mix. Shimmer speed is fixed; a knob for it was offered, not asked for.
- **Ringing a bell:** in the drone, `ring_bell()` is for selecting something in the astronomy app, one bright strike in a deep room; on its own it rings only rarely.
- **Tuning sounds with him:** he cannot use scores. Give him a few clearly different versions, and check a change can be heard before sending it.
- **His computer:** he works and records on it. Never run anything that uses many cores (build with `-j1`, one test at a time; it heated up and he was upset), and open no window without asking.
- **Earlier sound work** (after he said thin, not warm, no bass, no wide depth): the saw was upside down against square and sine and cancelled the lowest tone; chords overloaded the soft clipper; the chorus bent pitch with no depth control; converted sounds had filters far too closed and dry, narrow effects. Added Chorus Depth, Drive, Warmth, Drift, Bass and the Pan section; raised many knob limits (he finds low caps pointless). Before and after clips: `bin/listen/`, `bin/listen/width/`.
- **Names are now the CS-80's** (he wants names every musician knows): VCO, VCF HPF/RES H/LPF/RES L, VCF EG IL/AL, VCA, Sub Osc (LFO), Feet, Touch, Portamento, Delay. Knob numbers did not change, so Bitwig projects still load; the Godot demo's Save keys changed (no saved sound existed). A beginner's picture guide he asked for: `bin/guide/GT83 how it works.html`.
- **Naming, brainstorm only:** he likes "The Cosmic Key" for the synth and engine too, told apart from the possible game. Suggested "Cosmic Key CK-83". Rename nothing until he decides.
- Still possibly "off" by design: "Voice Detune" tunes each note a few cents apart, and PWM sounds like slight detuning. Both are knobs.
- The history was rewritten on 2026-12-13. A clone made before that day must be deleted and cloned again, never pushed from.
- The plug-in installed on this Mac is the latest build.
- Ways back (git-ignored): the `bin/before-*/` folders, one per stretch of work, and `bin/before-history-clean.bundle`.

## Roadmap (his open items, none started unless said)
1. **Noise with several keys held: fixed 2026-12-14**, confirmed by his ear on clips, not yet live. It was the limiter pushing the volume down in instant steps as a chord started. Now `HEADROOM` in `synth.h` keeps ordinary chords away from it, and it eases down when very big ones reach it. Do not add look-ahead: he wants **latency** (his word for it) as low as possible. Seen on the way, not fixed: `pick()` takes the oldest voice even if its key is still held.
2. **Tinny, metallic sound in the Godot app.** One cause fixed (computer keys and clicks hit at full force; now 0.75): he says maybe better, not sure, not gone. Suspects, not proven: the plain reverb (every sound but Temple bell; only 2 of its 8 echoes move, where the Cloud he liked has 16 drifting) and the drone's phaser. Cloud is on the Effects tab.
3. **The drone is too repetitive and boring** (2026-12-13; a good baseline, he knows it needs work). Wanted: melody that walks slowly **up and down the scale** (stepwise motion) instead of jumping between a few far-apart notes, and a **chord progression**, which he says should definitely be built in.
4. **Save button** at the top of the plug-in that keeps the knobs as his own sound and lists it. Parked: he said leave it if Bitwig's own preset saving works (it should; not checked in Bitwig). Automatic names are simple, typing a name is fiddly in a hand-drawn panel. The Godot demo has a one-slot Save.
5. **Tempo control** for the arpeggio in the Godot app (fixed at 120; offered, not answered).
6. **Full screen** in the Godot app: not confirmed by him. In-editor play was switched off for this project so that it opens in its own window.
7. **VR instrument, needs planning with him first:** controllers moving in 3D play it and shape every setting, instead of knobs. Separate from the astronomy app. Do not build it unasked.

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
- **The engine:** two layers per note, 16 voices, 128 knobs, echo and two kinds of reverb. `ENGINE.md` describes all of it. About 8% of one core on the M5 Pro for 16 notes, 10% with every feature on; the Cloud reverb adds about half a percent.
- **Presets:**
  - 23 in the project: 11 in `engine/presets.h` (five of them converted from the CS-80 manual's patch charts) and 12 designed on GT83's knobs in `engine/presets_own.inc` (Copper horns, Night strings, Slow tide, Neon lead, Glass harp, Floor bass, Iron bells, Dust choir, Bright strings, Sweep pad, Bright bell, Temple bell).
  - **8 more on this Mac only**, in `engine/presets_local.inc`: git-ignored, so **never push it**, and git does not back it up. `presets.h` includes it when it is there.
- **Plug-in:** input from notes, pitch wheel, sustain and expression pedals, channel and per-note pressure, and Bitwig's note expressions. The mod wheel does nothing (he maps it in Bitwig). Its "Presets" menu shows the preset last picked and is saved with the project.
- **Panel** (all systems), 1384 x 728: a row per layer, a master column beside them, and three shared rows. Brushed metal, raised plates, raised metal graphs with points to drag, metal knobs (silver = what you reach for while playing), its own preset menu. Drag up/down, Shift for fine, double-click resets.
  - His design calls (2026-12-13): **three colours only**, muted ochre (makes the sound), mint (shapes and moves it), marine blue (loudness and playing); no pink. **Readable comes first**: Helvetica-like text, headings included. Short graphs. He judges from pictures: show one before asking.
  - `plugin/make_font.py` turns the fonts into shapes (`font_heros.h`), so nothing loads a font at run time. Title: Microgramma Extd D Bold as outlines. Graph shadows must stay within the area `panel_view.h` cleans up (knobs start just below); `test_view` catches it.
  - Windows and Linux follow the host's screen scale; small text at 100% scale on a 1080p screen is untried.
- **Godot:** `SynthStream` has notes, knobs, presets, per-note bend, pitch wheel, pressure, and the sustain and expression pedals. The playing controls were checked once by recording Godot's audio; no test in the project covers them. The demo shows every knob.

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
| `demo.*`, `synth_panel.gd`, `drone_panel.gd` | Godot demo, the project's main scene: **one screen** (he wants one instrument, not separate screens). Keys (computer keyboard, mouse, MIDI keyboard) above a panel of all knobs in tabs, a Play drone button (the drone plays **the sound picked on the panel**, never switches it: he asked), an arpeggio row like the VST's (patterns, rate, octaves, gate) and the Drone settings tab (test bed before it goes into his astronomy app). **He hated a "Knobs for: keys / drone / arpeggios" selector**: pressing it made no sound. Every control must be heard or visibly do something. Use music-app words (automate, depth, shape). Ask before leaving out features a music app would have. |
| `ambient_drone.gd`, `test_ambient.gd` | The ambient drone and its test. |
| `modal_instrument.gd`, `music_state.gd` | The mode-based instrument (the keys), modes and chords, in GDScript. The older overtone sound and its panel were removed at his wish (in git history). |

## Rules that are easy to break
- **The engine only creates sound** (his decision). Modes, chords, tempo and anything else that chooses or times notes is a layer on top: in the app, or the DAW's own tools.
- **Add new knobs only at the END** of the list in `params.h`, and give every preset a value in **all three** of `presets.h`, `presets_own.inc` and `presets_local.inc` (a missing one becomes 0 without warning). Then update the knob count in `test_demo.gd` and the counts and tables in `ENGINE.md`. A new panel knob must keep the panel under 1400 points wide (tested): the shared rows are nearly full.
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
for t in test_demo test_modal_instrument test_music_state test_ambient; do perl -e 'alarm 280; exec @ARGV' /Applications/Godot.app/Contents/MacOS/Godot --headless --path . --script $t.gd; done
```
Tools in `thirdparty/` (git-ignored): godot-cpp `godot-4.5-stable` (runs in Godot 4.7.1), SCons 4.11.1, CLAP 1.2.11. Compiler: Apple Command Line Tools. A fresh clone needs them again, and one `--headless --import`.

## The CS-80 manual
Yamaha's owner's manual is in `thirdparty/reference/cs80/` (copyrighted, never commit). Signal diagram p. 41, filter and envelope p. 33-35, factory patch charts p. 28-30, ring modulator p. 13-14 and 37, time ranges p. 49. No circuit values or filter frequencies, so sound is judged by ear. No trusted service manual found.

## Next
**The goal:** GT83 in **Physis**, his VR-first astronomy app based on real science (Godot, GDScript, on GitHub, on his Windows PC, not on this Mac: do not touch it until he says). Layers of star and galaxy data drive the engine's knobs and notes; the ambient drone is the first piece built for it. He calls it an artistic experiment to refine as we go, and says it will definitely use pitch bend. It is wired into that app in ways not seen here, so change nothing there without looking first.

Suggested steps, **none agreed yet**:
1. **Try the Windows Godot library** on his PC, and make release builds: `synth.gdextension` lists debug ones only.
2. Copy the drone into Physis (ENGINE.md section 11 says which files), or make a **drop-in folder** (`addons/gt83/`) that any Godot project can take.
3. Delay time and LFO speed locked to the clock (not asked for yet).

**Music playing by itself:** only the drone he asked for. Do not start more generated music unasked.

### Decided earlier about generated music (November), still useful
- The mood comes from the mode (Lydian bright, Mixolydian open, Dorian warm, Aeolian sad, Phrygian tense, Locrian unstable).
- Usually the host app changes the mode; handing it to the player can come later.
- Sound: two sweeping pad layers plus sparse other sounds. Rules (step or leap, rests, note lengths, chords as scale degrees, tempo) were to live in a JSON file.
- When a key is outside the mode it should still play, moved into the mode (his words: a silent key is bad UX).

## Also open (not started)
- Sound: he is open to going beyond the CS-80 (a third oscillator, anything). Not built: sample-and-hold, tempo sync and left/right movement for the LFO; a phaser in the engine (the drone uses Godot's), distortion beyond Drive, and other effects; key pressure cannot bring in a silent layer.
- Not tried on real hardware: the pressure knobs (he has a keyboard with aftertouch, apart from the Keystation 61 at the Mac).
- Try the Windows and Linux plug-ins on real machines.
- godot-cpp, CLAP and Godot are MIT-licensed, which allows closed-source use.

Older handoff notes are in git history (`git log -- HANDOFF.md`).
