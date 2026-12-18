# GT83: handoff

Rewritten 2026-12-14 for a fresh session. Keep it current: change what is out of date instead of adding notes at the end.

**How the engine works and how an app uses it: `ENGINE.md`.** Keep it current when knobs or Godot calls change.

## The foundation fix (2026-12-14): read before touching the sound
**The main culprit behind the long-standing metallic, tinny, painful sound:** the plain reverb, used by almost every
sound, boosted the *difference* between left and right until it was three times stronger than what they shared. The two
speakers then got largely opposite signals, which cancel and sound hollow, metallic and "detuned". Fixed in
`engine/effects.h`: width 100 % now means two unrelated sides, never opposed. The Cloud reverb had the same flaw above
67 % width, capped there. Second fault: saw and square let out-of-tune tones through on high notes (better smoothing of
their corners, `blep` in `synth.h`). After these, and matching the drones to his reference recordings by measurement,
he judged it: "much better, much more musical, much more pleasant".

**Rules that follow:** left and right must never be set against each other (measure it: their agreement stays above 0);
nothing may add tones that are not in the note; and no clip goes to him before it is compared with his reference by
numbers. `plugin/test_plugin.cpp` checks the first two.

The rest of the engine was then checked by measurement (tuning, every sample rate, random knob settings, clicks): also
fixed were stray tones from the square wave with "VCO Curve" up, and clicks when a held key was struck again or the
volume jumped. **Left alone, mild:** Drive (25 % in most sounds) adds faint stray tones on high notes with the filter
open (48 dB under the note), as do the triangle and the curved saw on very high notes (43 to 52 dB under). Mending
Drive would change how every sound is.

## Read this first
- **GT83** is Tamas's synth, inspired by the Yamaha CS-80: a C++ engine, a Bitwig plug-in and a Godot demo app. The name is his initials (family name first) and birth year. **Not "The Cosmic Key"**: he may use that for a game.
- The plug-in came first. **The focus now is the engine inside Godot**, to make sound that reacts to what an app is doing (see "Where this is going").
- This folder is its **own git repo**: `git@github.com:tomgreg83/hangszer.git` (branch `main`; **public**: he asked for it to be private, which waits until he can sign in to GitHub; pushing from this Mac works without that). The game around it (`~/Desktop/dev/The Cosmic Key/`) is a separate repo, and the `CLAUDE.md` one folder up is about that game, not GT83.
- **Do not touch `~/Desktop/dev/OutRev`.**

## Where we stopped (2026-12-14)
- **Last work, committed and pushed:** the drone's layers, rhythm, gong, saving and its "Blue memory" and "Time" sounds, and the foundation fix above. The Godot library and the plug-in installed on this Mac are built from this code. All headless tests passed: plug-in 196, demo 85, drone 81, instrument 18, music 27. Those tests measure the synths before Godot's bus, so they cannot see what the phaser adds: check output levels with an `AudioEffectCapture` on Master.
- **His ear:** the new plug-in in Bitwig "sounds good"; the Blue memory and Time clips "much better". **Not judged yet:** the drone played live in the app, its Layers and Rhythm tabs, saving, the rhythm patterns and the Great gong.
- Before that: the noise heard with several keys held is fixed (commit `65110f6`, pushed). He judged the rendered clips **clean**, and then tried it live: **clean**.
- What it was: the limiter pushed the volume down in instant steps as a chord started. Now `HEADROOM` in `synth.h` keeps ordinary chords away from it, and it eases down when very big ones reach it. **Do not add look-ahead:** he wants latency as low as possible.
- **It cost loudness:** every sound is **6 dB quieter**. The Godot drone's three levels are now **7 dB lower** than after that change, because its phaser clipped at the output (his yes, 2026-12-14). He has been told it is quieter. The plug-in's Volume knob reaches +6 dB.
- **Not checked:** GitHub's Windows and Linux builds since `978fcb9` (no `gh` on this Mac).

- **The demo's new look and piano** (`skin.gd`, `title_art.gd`, `piano.gd`, `demo.gd`, `demo.tscn`, `synth_panel.gd`). `test_demo.gd` passes (82). He tried it and tuned the softness in small steps until committed on 2026-12-14: treat those numbers as his.
  - His design calls for the app: the main panel stands **out**, every part inside it sinks **in**, and GT83 is engraved at its top right. Brushed metal very subtle, noticed only when looked for (`GRAIN` in `skin.gd`), and soft sunk edges. The VST's three colours, **no pink**.
  - A **flat piano, two octaves on the desktop** "for now". All keys free by default; a mode (1-7, 0 = none) greys out and silences the other keys, for MIDI too. Chords only in a mode.
  - VR will differ (more room): other keyboard layouts as options, one like the Cosmic Key in the film. Not started.
- **Named user sounds in the demo (built 2026-12-16, not yet judged by him):** Save asks for a name (`user://sounds/<name>.json`), they are listed under the ready-made ones, Delete removes one. It replaced the one-slot Save/Load. `test_demo.gd` passes. The drone's Layers tab lists only ready-made sounds. The dialogs' look (`skin.gd`) has not been seen by anyone.

- **Hover turning (asked and built 2026-12-16; he tried it with the Dial: works):** scrolling over a knob turns it without a click, in the Mac plug-in (`wheel()` in `panel_view.h`) and the demo (`hover_turn.gd`). Made for his Surface Dial, whose app is in `~/Desktop/dev/SurfaceDial`; a mouse wheel does it too. 1800 points are the whole range in both: keep them the same. Not wired up on Windows and Linux. The plug-in before it is in `bin/before-hover/`.

- **License (his choice, 2026-12-14): the same as his TD Vector app**, AGPL-3.0-or-later with attribution terms (`LICENSE`, `ADDITIONAL_TERMS.md`, `THIRD_PARTY.md`). New source files get the three-line header the others have. He is the owner, so his own private apps are not bound by it; anyone else's contribution would be, so ask him before taking one in. The legal notice is on screen too (top of the plug-in's panel, bottom of the app): the terms require it to stay.

- **Real music in the drone (asked 2026-12-17; rebuilt the same day after he heard the first version; **"Wandering" is parked the same day** (still works through `set_music("wandering")`, not offered, not the default: `MENU` lists what is offered, and `test_ambient.gd` checks the sky views in it first): "incredibly painful"; not heard by him yet in its new form, not committed):** a third kind of music beside "wandering" and "progression", called **Compositions** everywhere (his name for it, 2026-12-17: not "human-made", not "whistle"). A MIDI piece is slowed (`slow`, default 4, up to 8), kept to 1 to 4 voices, and played on the drone's own synths. `midi_file.gd` reads files, detects the key (`detect_key`) and builds the voices; `test_midi.gd` tests it. **What he said went wrong with the first try:** the pieces were Bach's, whose counterpoint a rule that strips voices can only wreck; it sounded mechanical and boring; and the instruments, above all the high ones above the drone, sound flat and he hates them. **So the Bach pieces are gone** (also from `midi/`), and the only piece is his own whistled melody `whistle-20261217-180120.mid` (copied to the git-ignored `midi/`, from his Desktop; 72 notes, one line, 52 s at 120 bpm, D with E-flat, F-sharp and B-flat, so a D major or lydian reading is only the nearest of the seven modes). **His plan:** use only his own simple MIDI files from now on (he is practising and has made ambient drones he likes), with the right instruments chosen for each, and he wants warm, reverby, slow, sweeping. For a single line the voices are made: a bass on the root of each phrase's chord and the chord's third and fifth as inner voices (`Midi.harmonize`), and a note that leads on to the next slides to it (`legato`) instead of being struck again. A **"Compositions" view** (`PLACES.compositions` and `VIEWS.compositions`) plays it in the sounds of the Time drone (Deep strings, Far lead) with slow filter sweeps on the pad and melody. Measured, not heard: rms 0.064 against 0.074 for the progression in the same mood. A clip is in `bin/listen/human/whistle_slow4_3voices.wav` (before the phaser). **I cannot hear audio, only measure it**: he had hoped I could listen to his exports, and was annoyed. The melody's sound (Far lead) is still the open question; he says the engine's high instruments sound flat and may need work and reverb. **Key detection (asked 2026-12-17):** `piece_key()` gives tonic, mode, score; the panel shows it, the drone and the demo's keys follow it (`mode_changed`, `playing_key()`), and a "Key" choice moves a piece into the drone's key. Short melodies can be misread; show the score. **He wants chords under a melody to be good**: `harmonize` is a first, simple version (one chord a phrase), not judged. **The app's panel was slimmed at his request** (font 15 to 14, thinner buttons, `skin.gd`; `PANEL_ROOM` 284 in `demo.gd`); he has not seen it. The plug-in's panel was not touched.

## Decisions of 2026-12-17 (his words, in order of importance; not committed)
- **Simplicity, less is more**, in the panel and in the music. His own pieces are often one instrument: a bass and a melody on the same sound, with a sweeping reverb. **Compositions now plays that**: both voices on the one sound picked on the panel (`PLACES.compositions.sound` and `melody_sound` are empty), 2 voices by default, and a slow sweep on the filters and Reverb Mix. Layers beyond that may come later from interactivity.
- **Done:** the random bells are gone (the `ring_bell()` call stays); Wandering is parked (`MENU`); the metal texture is dialled back (`skin.gd`: `GRAIN` 0.16, shallower shadows, flatter knobs); the panel keeps one size (`PANEL_HEIGHT` 279 in `synth_panel.gd`, the piece controls are dimmed instead of hidden, the two status labels sit in the switches row at a fixed width; `test_demo.gd` checks the size on every page).
- **Done the same day (he said "yes, both"):** (a) the demo app no longer switches views: the view buttons are gone from the Drone settings page and the app sits in one new view, `studio` (`demo.gd`; progression chords in aeolian and dorian, every voice on the panel's sound, a slow reverb sweep). The sky views stay in the engine for Physis, and `set_view` now always sends `mode_changed`. (b) The Sound menu lists only `Drone.SOUNDS`: pads (Deep swell, Sweep pad, Deep pad, Wide strings), leads (Sine lead, Hollow lead, Neon lead, Brass), percussion (Gong, Great gong, Iron bells, Temple bell), instruments (Harp, Flute, Electric piano, Glass harp), under a header each, then your own sounds. **I picked them by name without hearing any; he should swap what he dislikes** (a name in `SOUNDS`). The engine still has all 32 ready-made sounds, so the plug-in is unchanged and no name in the engine may be saved over. The app starts on Deep swell. The Layers tab's lists were not cut. **Still open:** the electric piano is too low (measure, then fix in the engine), the high sounds still sound flat to him, and the Drone settings page is a "mishmash" (a picture of a regrouped layout first).
- **Tests:** `test_ambient.gd` takes five minutes or more and heats the machine: run it only after engine or drone changes, and say so; run `test_demo.gd` and `test_midi.gd` (quick) for panel and file changes.

## Next phase (agreed 2026-12-17): make the generated music musical
He finds the drone **robotic, flat and boring** and wants a machine to be able to do better; he believes it can, with the right musical conventions (he has "faith"), and he is happy to brainstorm and research. The five missing things, which he agreed with, roughly by impact: **(1)** a tune that repeats and varies (a motif; now the melody walks the scale a step at a time with no theme); **(2)** chords that go somewhere (functional movement away from home and back; now drawn at random); **(3)** human touch (varied strength and tiny timing and length differences; now every note is equal and exact); **(4)** shape over minutes (build and fall away; now it is level); **(5)** better sounds, above all the high ones, which sound flat to him (movement per note, reverb). Method: research the conventions, then try **one thing at a time as short clips** and let him judge by ear; I cannot hear. He plans to keep making his own simple MIDI compositions, which may be what plays in the final app, so the generated music is also an experiment in what a machine can do. Do not start before he says which first.

## Roadmap (his open items, none started unless said)

- **Drone layers, rhythm, gong, "Blue memory" and "Time" drones, saving** (asked and built 2026-12-14; ENGINE.md section 11, clips in `bin/listen/layers/`; see "His ear" above for what is judged). His two reference recordings were kept out of the repo (never copy their notes) and measured for key, tempo, harmony, tone and width; he has since deleted or meant to delete them, so ask before expecting them. Deep swell was made less metallic (less resonance, chorus and pulse sweep, gentler phaser). Still missing against the references: a build-up and fade over minutes, and loose human timing.
- **Next big piece: recording with a track view** (planned with him 2026-12-16, not started). Godot app only.
  - A button swaps the knob area for the track view; the piano stays. Select a track, record onto it what the app plays.
  - Unmuted tracks play while recording and are what gets exported, as one mixdown. Export WAV, OGG and MP3.
  - First version: one take per track, all from zero, mute and volume. Build the data as tracks holding clips that point to a file (start time, part played), so splitting later never alters a recording. Design ideas may come from Tracktion Engine or Ardour, **no code** (GPL).
  - Godot records (`AudioEffectRecord`) and writes 16-bit WAV only: MP3 and OGG need LAME and libvorbis in the extension. Keep track playback off the recorded bus, and line takes up against output latency.
- **Later, Godot app only (asked 2026-12-14), not designed, plan with him first:**
  - **Import his own sample files** to play in the app.
    Samples are separate from the synth: not its 16 voices or layers. Open: pitched across the keys, one-shots, or both.
1. **The drone was too repetitive and boring** (2026-12-13). Built 2026-12-14, judged only inside the Blue memory and Time clips: a second kind of music beside the old "wandering" one (kept as it was), picked on the Drone settings tab: **Progression** (random chords per view in all seven modes, stepwise melody). **He will give more chords**: add them by name in `VIEWS` (ENGINE.md section 11). Clips: `bin/listen/progression/` (recorded turned down, so they are clean). The drone's clipping through its phaser is fixed by the lower levels (peaks now under 0.7). **Later, when he sends them:** his own MIDI files, played by the drone as a further choice (built, see "Real music in the drone"). Public-domain candidates, if wanted: Satie Gymnopédie 1, Bach Prelude in C and Air, on Mutopia (check each file's licence).
2. **Tinny, metallic sound:** solved, see "The foundation fix" at the top. The drone's phaser stays: he likes it.
3. **A held note being taken** when all 16 voices are busy: fixed 2026-12-14 (fading voices go first). The installed plug-in has it.
4. **Save button** at the top of the plug-in that keeps the knobs as his own sound and lists it. Parked: he said leave it if Bitwig's own preset saving works (it should; not checked in Bitwig). Automatic names are simple, typing a name is fiddly in a hand-drawn panel. The Godot demo saves named sounds (above).
5. **Tempo control** for the arpeggio in the Godot app (fixed at 120; offered, not answered).
6. **Full screen** in the Godot app: done (FullScreen button and key in `demo.gd`, `_toggle_full_screen`). In-editor play was switched off for this project so that it opens in its own window.
7. **VR instrument, needs planning with him first:** controllers moving in 3D play it and shape every setting, instead of knobs. Separate from the astronomy app. Do not build it unasked.

## Working with Tamas
Art director and graphic designer with some coding knowledge, new to music programming.
- **Short, plain answers** and the literal ask. Ask when something is vague. Say what a command is for before running several.
- **Use the music word:** latency (not "delay"), stepwise motion, chord progression, automate, depth. A wrong term annoys him.
- He dislikes wasted effort, extra tools, workarounds and vague proposals. If something fails, fix the real cause.
- Say "not built yet", not "cannot", when something is only missing.
- Before a change that could break something (a rename, say), say plainly what is at risk and keep a way back.
- **He judges looks as an art director: show him a picture.**
- **He judges sound by ear, and his ear is better than the measurements.** For a noise you cannot find, send short clips at equal loudness, each with one ingredient removed, and ask which are clean. That is how the chord noise was found. He cannot use scores; for tuning, give a few clearly different versions and check the change can be heard first.
- **The point is knobs:** he designs sounds himself. Add controls that widen the range; do not tune sounds back and forth with him.
- **His computer:** he works and records on it. Never run anything that uses many cores (build with `-j1`, one test at a time; it heated up and he was upset), and open no window without asking.
- No multi-gigabyte downloads on this Mac.
- Commit and push only when he asks.

## What GT83 is now
- **The engine:** two layers per note, 16 voices, 128 knobs, arpeggiator and clock, echo and two kinds of reverb. `ENGINE.md` describes all of it. About 8% of one core on the M5 Pro for 16 notes, 10% with every feature on.
- **Presets:**
  - 23 in the project: 11 in `engine/presets.h` (five of them converted from the CS-80 manual's patch charts) and 12 designed on GT83's knobs in `engine/presets_own.inc`.
  - **8 more on this Mac only**, in `engine/presets_local.inc`: git-ignored, so **never push it**, and git does not back it up. `presets.h` includes it when it is there.
- **Plug-in:** input from notes, pitch wheel, sustain and expression pedals, channel and per-note pressure, and Bitwig's note expressions. The mod wheel does nothing (he maps it in Bitwig). Its "Presets" menu shows the preset last picked and is saved with the project.
- **Panel** (all systems), 1384 x 728: a row per layer, a master column beside them, three shared rows. Drag up/down, Shift for fine, double-click resets.
  - His design calls: **three colours only**, muted ochre (makes the sound), mint (shapes and moves it), marine blue (loudness and playing); no pink. **Readable comes first**: TeX Gyre Heros everywhere, headings included (GT83 logo unchanged). No divider lines under section names. Graphs stand off the brushed metal with a drop shadow: one thin line, no fill, hollow points.
  - `plugin/make_font.py` turns the fonts into shapes (`font_heros.h`), so nothing loads a font at run time. Graph shadows must stay within the area `panel_view.h` cleans up; `test_view` catches it.
- **Windows and Linux:** one set of code; GitHub builds them and the plug-in tests run there, with the Godot library; downloads are on the run's page. **Neither has been opened on a real computer.** Windows compiles with clang (MinGW was twice as slow).
- **Godot:** `SynthStream` has notes, knobs, presets, per-note bend, pitch wheel, pressure and both pedals. No test covers the playing controls. The demo shows every knob.

## What he has judged by ear
Likes: the ring modulator, gliding, the new look, the width work, Sweep pad, Bright strings, Bright bell, Temple bell, the Cloud reverb, and the phaser on a drone note ("beautiful"). **Not judged yet:** warmth and bass, the arpeggiator (also never tried inside Bitwig), Reverb Width, the drone as a whole with phaser and glides, and most older ready-made sounds.

## Sounds and the drone: what was learned
- **Ambient drone for his astronomy app** (`ambient_drone.gd`, its settings tab `drone_panel.gd`, `test_ambient.gd`; guide: ENGINE.md section 11). He wants: droney, relaxing, wide, spacey (Vangelis, Cosmos); two or three alternating bass notes, a very slow simple melody; a mode per scale of view (solar system, interstellar, galaxy and beyond) with slow change; at the galactic centre a slightly quicker, elegant arpeggio over the bass; every knob reachable from Godot and moved by waves or by what the app is doing.
- **"Thin" meant closed filters:** low notes with KBD Follow closed them and hid the movement in the overtones. Opened filters, slow sweeps, resonance and a phaser fixed it (`Deep swell`). He wants glides of a second or more that come and go.
- **Ringing a bell:** `ring_bell()` is for selecting something in the astronomy app, one bright strike in a deep room. **The bell no longer rings on its own** (he had the random strikes removed, 2026-12-17: randomness is not musical).
- **The bells** are two near-sines through the ring modulator at a fixed 205 Hz. Give a bell layer a long decay, or it sounds like two hits. He may want Bright bell brighter.
- **The Cloud reverb** (Reverb Cloud, Reverb Width): a shimmer into 16 drifting echoes, made because the plain reverb barely moves. Only Temple bell has Cloud up. A shimmer speed knob was offered, not asked for.
- "Voice Detune" and PWM sound like slight detuning by design.

## Files
| Where | What |
|---|---|
| `ENGINE.md` | The guide: sound, knobs, Godot calls, pairing data with sound. |
| `engine/params.h`, `synth.h`, `effects.h`, `arp.h`, `presets*` | The sound. Plain C++: **never include Godot or plug-in code here.** `params.h` lists every knob. |
| `plugin/hangszer_clap.cpp` | The CLAP plug-in (knob pages for Bitwig, saved with the project). |
| `plugin/panel_layout.h` | Where everything sits, plain C++. |
| `plugin/panel_view.h`, `panel_art.h`, `paint.h` | What the panel looks like and does, on every system. |
| `plugin/panel_mac.mm`, `panel_win.cpp`, `panel_x11.cpp` | One window file per system: change these only for window or mouse plumbing. |
| `plugin/build.sh`, `.github/workflows/build.yml` | Build and test here; GitHub builds Windows and Linux. |
| `plugin/test_plugin.cpp`, `test_view.cpp`, `test_panel_mac.mm` | Headless tests. |
| `godot_ext/`, `synth.gdextension` | The engine as a Godot extension (debug libraries only listed). |
| `demo.*`, `piano.gd`, `skin.gd`, `synth_panel.gd`, `drone_panel.gd` | Godot demo, the project's main scene: **one screen** (he wants one instrument). A two-octave piano (`piano.gd`: computer keyboard as A W S E D …, mouse, MIDI) above all knobs in tabs, a Play drone button (the drone plays **the sound picked on the panel**, never switches it: he asked), an arpeggio row (patterns, rate, octaves, gate) and the Drone settings tab. **He hated a selector that made no sound when pressed:** every control must be heard or visibly do something. Ask before leaving out features a music app would have. `skin.gd` repeats the look of `plugin/panel_art.h`, and `title_art.gd` is copied from `plugin/title_gt83.h`: change them together. The demo no longer uses `modal_instrument.gd` (kept for VR). |
| `ambient_drone.gd`, `layer_pages.gd`, `test_ambient.gd` | The ambient drone, its Layers and Rhythm tabs, and its test. |
| `modal_instrument.gd`, `music_state.gd` | The keys, modes and chords, in GDScript. |
| `bin/` (git-ignored) | `before-*/` folders and `before-history-clean.bundle` are ways back; `listen/` has clips; `guide/GT83 how it works.html` is a picture guide he asked for. |

## Rules that are easy to break
- **The engine only creates sound** (his decision). Modes, chords, tempo and anything else that chooses or times notes is a layer on top: in the app, or the DAW's own tools.
- **Add new knobs only at the END** of the list in `params.h`, and give every preset a value in **all three** of `presets.h`, `presets_own.inc` and `presets_local.inc` (a missing one becomes 0 without warning). Then update the knob count in `test_demo.gd` and the counts and tables in `ENGINE.md`. A new panel knob must keep the panel under 1400 points wide (tested).
- **Keep the plug-in id `dev.hangszer.synth`** and the file name `HangszerSynth.clap`: hosts find the plug-in by the id. "hangszer" (Hungarian for instrument) is the old name, kept on purpose.
- He is not worried about older saved sounds yet: no compatibility code.
- In panel code, mind words the systems already own: macOS types (`Point`, `Handle`), Windows macros (`small`, `near`, `far`), X11's (`None`, `Window`).
- The history was rewritten on 2026-12-13. A clone made before that day must be deleted and cloned again, never pushed from.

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
Yamaha's owner's manual is in `thirdparty/reference/cs80/` (copyrighted, never commit). Signal diagram p. 41, filter and envelope p. 33-35, factory patch charts p. 28-30, ring modulator p. 13-14 and 37, time ranges p. 49. No circuit values or filter frequencies, so sound is judged by ear.

## Where this is going
**`PHYSIS.md`** is the handoff for the session that plugs GT83 into the app. Keep it current with `ambient_drone.gd`.

**The goal:** GT83 in **Physis**, his VR-first astronomy app based on real science (Godot, GDScript, on GitHub, on his Windows PC, not on this Mac: **do not download or touch it until he says**). Layers of star and galaxy data drive the engine's knobs and notes; the ambient drone is the first piece built for it. He calls it an artistic experiment to refine as we go, and says it will definitely use pitch bend.

Suggested steps, **none agreed yet**:
1. Try the Windows Godot library on his PC, and make release builds.
2. Copy the drone into Physis (ENGINE.md section 11 says which files), or make a drop-in folder (`addons/gt83/`) that any Godot project can take.
3. Delay time and LFO speed locked to the clock (not asked for).

**Music playing by itself:** only the drone he asked for. Do not start more generated music unasked.

### Decided earlier about generated music (November), still useful
- The mood comes from the mode (Lydian bright, Mixolydian open, Dorian warm, Aeolian sad, Phrygian tense, Locrian unstable).
- Usually the host app changes the mode; handing it to the player can come later.
- Sound: two sweeping pad layers plus sparse other sounds. Rules (step or leap, rests, note lengths, chords as scale degrees, tempo) were to live in a JSON file.
- When a key is outside the mode it should still play, moved into the mode (his words: a silent key is bad UX).

## Also open (not started)
- Sound: he is open to going beyond the CS-80. Not built: sample-and-hold, tempo sync and left/right movement for the LFO; a phaser in the engine (the drone uses Godot's), distortion beyond Drive, and other effects; key pressure cannot bring in a silent layer.
- **Naming, brainstorm only:** he likes "The Cosmic Key" for the synth too. Rename nothing until he decides.
- Not tried on real hardware: the pressure knobs (he has a keyboard with aftertouch, apart from the Keystation 61 at the Mac).
- godot-cpp, CLAP and Godot are MIT-licensed, which allows closed-source use.

Older handoff notes are in git history (`git log -- HANDOFF.md`).
