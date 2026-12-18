# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
# GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
extends RefCounted
## Reads a standard MIDI file into plain notes, and splits them into a few voices. No Godot MIDI player is involved:
## the drone plays the notes itself, on its own synths.

const MusicState := preload("music_state.gd")    # beside this file: its MODES are the scales a key is matched against
const KEY_NAMES := ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"]
## A voice a piece is split into: `top` the highest note sounding, `bass` the lowest, `inner` what is between.
const ROLES := ["top", "bass", "inner"]


## Every note of the file: { start, end, note, velocity (0 to 1), channel }, in seconds at the file's own tempo, sorted
## by start. `channels` limits it to some of the file's 16 (empty: all). An unreadable file gives [].
static func read(path: String, channels := []) -> Array:
	var data := FileAccess.get_file_as_bytes(path)
	return parse(data, channels)


static func parse(data: PackedByteArray, channels := []) -> Array:
	if data.size() < 14 or data.slice(0, 4).get_string_from_ascii() != "MThd":
		return []
	var tracks := _u16(data, 10)
	var division := _u16(data, 12)
	if division & 0x8000 or division == 0:    # time in frames, not beats: not used by music files
		return []
	var at := 8 + _u32(data, 4)
	var tempos := [[0, 500000]]    # [tick, microseconds a beat]
	var raw := []                  # [start tick, end tick, note, velocity, channel]
	for track in tracks:
		if at + 8 > data.size() or data.slice(at, at + 4).get_string_from_ascii() != "MTrk":
			break
		var end := mini(at + 8 + _u32(data, at + 4), data.size())
		var i := at + 8
		at = end
		var tick := 0
		var status := 0
		var sounding := {}
		while i < end:
			var read := _variable(data, i)
			tick += read[0]
			i = read[1]
			if i >= end:
				break
			var first := data[i]
			if first == 0xFF:
				if i + 2 >= end:
					break
				var length := _variable(data, i + 2)
				if data[i + 1] == 0x51 and length[0] == 3 and length[1] + 3 <= end:
					tempos.append([tick, data[length[1]] << 16 | data[length[1] + 1] << 8 | data[length[1] + 2]])
				i = length[1] + length[0]
				continue
			if first == 0xF0 or first == 0xF7:
				var length := _variable(data, i + 1)
				i = length[1] + length[0]
				continue
			if first & 0x80:
				status = first
				i += 1
			var kind := status & 0xF0
			var channel := status & 0x0F
			var size := 1 if kind == 0xC0 or kind == 0xD0 else 2
			if i + size > end:
				break
			var a := data[i]
			var b := data[i + 1] if size == 2 else 0
			i += size
			var key := channel * 128 + a
			if kind == 0x90 and b > 0:
				if sounding.has(key):    # struck again before it ended
					raw.append([sounding[key][0], tick, a, sounding[key][1], channel])
				sounding[key] = [tick, b]
			elif kind == 0x80 or (kind == 0x90 and b == 0):
				if sounding.has(key):
					raw.append([sounding[key][0], tick, a, sounding[key][1], channel])
					sounding.erase(key)
		for key in sounding:    # never let go: held to the end of the track
			raw.append([sounding[key][0], tick, key % 128, sounding[key][1], key / 128])
	tempos.sort_custom(func(x, y): return x[0] < y[0])
	var starts := [0.0]    # seconds at each tempo change
	for k in range(1, tempos.size()):
		starts.append(starts[k - 1] + float(tempos[k][0] - tempos[k - 1][0]) / division * tempos[k - 1][1] / 1e6)
	var seconds := func(t: int) -> float:
		var k := tempos.size() - 1
		while k > 0 and tempos[k][0] > t:
			k -= 1
		return starts[k] + float(t - tempos[k][0]) / division * tempos[k][1] / 1e6
	var notes := []
	for entry in raw:
		if (channels.is_empty() or channels.has(entry[4])) and entry[1] > entry[0]:
			notes.append({ "start": seconds.call(entry[0]), "end": seconds.call(entry[1]), "note": entry[2],
					"velocity": entry[3] / 127.0, "channel": entry[4] })
	notes.sort_custom(func(x, y): return x.start < y.start or (x.start == y.start and x.note < y.note))
	return notes


## Gives each note a voice from `ROLES` and drops the ones that fit none, leaving at most `voices` (1 to 4) sounding at
## once: the top line, then the bass, then up to two inner voices counted down from the top. A note struck at the same
## time on the same key twice (two instruments doubling) counts once. A note alone that lies in the bottom quarter of the
## piece is a bass note, not a top one.
static func split(notes: Array, voices: int) -> Array:
	for k in notes.size():
		notes[k]["id"] = k    # notes that look alike are still two notes
	if _is_one_line(notes):
		return accompany(notes, voices)
	var pitches := notes.map(func(n): return n.note)
	pitches.sort()
	var low_cut: int = pitches[pitches.size() / 4] if not pitches.is_empty() else 0
	var kept := []
	var active := []
	var next := 0
	for n in notes:
		while next < notes.size() and notes[next].start <= n.start + 0.001:
			active.append(notes[next])
			next += 1
		active = active.filter(func(m): return m.end > n.start + 0.001)
		var higher := 0
		var lower := 0
		var twin := false
		for m in active:
			if m.id == n.id:
				continue
			if m.note == n.note and absf(m.start - n.start) < 0.001:
				twin = twin or m.id < n.id
			elif m.note > n.note:
				higher += 1
			else:
				lower += 1
		if twin:
			continue
		var role := ""
		if higher == 0 and lower == 0:
			role = "bass" if n.note < low_cut and voices >= 2 else "top"
		elif higher == 0:
			role = "top"
		elif lower == 0:
			role = "bass"
		elif higher <= voices - 2:
			role = "inner"
		if role == "bass" and voices < 2:
			continue
		if role != "":
			kept.append({ "start": n.start, "end": n.end, "note": n.note, "velocity": n.velocity, "role": role, "legato": false, "glide": 0.0 })
	return kept


## The key and mode a piece sounds in, from how long each of the 12 notes is held: { tonic (0 is C), mode (a name from
## MusicState.MODES), name ("E minor", "D dorian"), score (how well it fits, 0 to 1), other (the next best name that
## is not just the same notes) }. Every mode of every tonic is tried. A mode's notes weigh 3, its third 4, its fifth 4.5
## and the home note 6, so the same notes can be told apart by where the piece rests. A piece that modulates, or that
## has few notes, may fit several about as well: look at `score` and `other`. Empty if there are no notes.
static func detect_key(notes: Array) -> Dictionary:
	var held := PackedFloat64Array()
	held.resize(12)
	for n in notes:
		held[n.note % 12] += n.end - n.start
	var found := []    # [score, tonic, mode]
	for mode in MusicState.MODES:
		if mode == "chromatic":
			continue
		var steps: Array = MusicState.MODES[mode]
		for tonic in 12:
			var weights := PackedFloat64Array()
			weights.resize(12)
			for pc in 12:
				var step := posmod(pc - tonic, 12)
				weights[pc] = 6.0 if step == 0 else (4.5 if step == steps[4] else (4.0 if step == steps[2] else (3.0 if steps.has(step) else 1.0)))
			found.append([_correlation(held, weights), tonic, mode])
	found.sort_custom(func(x, y): return x[0] > y[0])
	if is_nan(found[0][0]):
		return {}
	var best: Array = found[0]
	var notes_of := func(entry: Array) -> Array:
		var pcs: Array = MusicState.MODES[entry[2]].map(func(s): return (s + entry[1]) % 12)
		pcs.sort()
		return pcs
	var other: Array = found.filter(func(e): return notes_of.call(e) != notes_of.call(best))[0]
	return { "tonic": best[1], "mode": best[2], "name": key_name(best[1], best[2]), "score": best[0],
			"other": key_name(other[1], other[2]) }


## "E minor", "G major" or "D dorian".
static func key_name(tonic: int, mode: String) -> String:
	return "%s %s" % [KEY_NAMES[tonic], "minor" if mode == "aeolian" else ("major" if mode == "ionian" else mode)]


static func _correlation(a: PackedFloat64Array, b: PackedFloat64Array) -> float:
	var mean_a := 0.0
	var mean_b := 0.0
	for i in a.size():
		mean_a += a[i] / a.size()
		mean_b += b[i] / b.size()
	var top := 0.0
	var low_a := 0.0
	var low_b := 0.0
	for i in a.size():
		top += (a[i] - mean_a) * (b[i] - mean_b)
		low_a += pow(a[i] - mean_a, 2)
		low_b += pow(b[i] - mean_b, 2)
	return top / sqrt(low_a * low_b) if low_a > 0.0 and low_b > 0.0 else NAN


## A tune that is a single line (a whistled melody, say) has no bass or inner voices to find, so they are made: the
## melody is the top voice, a bass note on the root of each chord from `harmonize()`, and the chord's third and fifth as
## the inner voices. A note leading straight into the next one, a step or a small leap away, is marked `legato`, so that a
## player can slide to it; `glide` is the time since the note before, as the file has it.
static func accompany(notes: Array, voices: int) -> Array:
	var events := []
	var previous: Dictionary = {}
	for i in notes.size():
		var n: Dictionary = notes[i]
		var following: Dictionary = notes[i + 1] if i + 1 < notes.size() else {}
		var joins: bool = not following.is_empty() and following.start - n.end < 0.35 and absi(following.note - n.note) <= 7 and following.note != n.note
		events.append({ "start": n.start, "end": n.end, "note": n.note, "velocity": n.velocity, "role": "top", "legato": joins,
				"glide": n.start - previous.get("start", n.start - 1.0) })
		previous = n
	if voices >= 2 and not notes.is_empty():
		var chords := harmonize(notes)
		for i in chords.size():
			var c: Dictionary = chords[i]
			var stop: float = chords[i + 1].start + 1.5 if i + 1 < chords.size() else c.end
			var bass := 36 + posmod(c.root - 36, 12)    # 36 to 47: C2 up to B2
			events.append({ "start": c.start, "end": stop, "note": bass, "velocity": 0.7, "role": "bass", "legato": false, "glide": 0.0 })
			if voices >= 3:
				for interval in [c.third, c.fifth]:
					events.append({ "start": c.start, "end": stop, "note": 45 + posmod(c.root + interval - 45, 12), "velocity": 0.6,
							"role": "inner", "legato": false, "glide": 0.0 })
	events.sort_custom(func(x, y): return x.start < y.start)
	return events


## The chords under a melody, one for each phrase (a rest of 1.2 seconds or more ends one, and a phrase over 12 seconds is
## cut at its longest rest): { start, end, root (0 is C), third (3 or 4 semitones above the root), fifth (6 or 7) }. Each is
## the triad on a note of the melody that holds the most of the phrase's notes, counting the long ones and the last one
## for more, and leaning a little to the home note of the piece, to the fifth above it, and to staying where it was.
static func harmonize(notes: Array) -> Array:
	var whole := PackedFloat64Array()
	whole.resize(12)
	for n in notes:
		whole[n.note % 12] += n.end - n.start
	var key := detect_key(notes)
	var tonic: int = key.tonic if not key.is_empty() else 0
	var phrases := [[]]
	var reach := -1e9
	for n in notes:
		if not phrases.back().is_empty() and n.start - reach >= 1.2:
			phrases.append([])
		phrases.back().append(n)
		reach = maxf(reach, n.end)
	var cut := []
	for phrase in phrases:
		if phrase.back().end - phrase[0].start > 12.0:
			var at := 1
			var most := -1.0
			for i in range(1, phrase.size()):
				var rest: float = phrase[i].start - phrase[i - 1].end
				if rest > most:
					most = rest
					at = i
			cut.append(phrase.slice(0, at))
			cut.append(phrase.slice(at))
		else:
			cut.append(phrase)
	var chords := []
	var before := tonic
	for phrase in cut:
		var held := PackedFloat64Array()
		held.resize(12)
		var total := 0.0
		for i in phrase.size():
			var weight: float = pow(phrase[i].end - phrase[i].start, 1.5) * (2.0 if i == phrase.size() - 1 else 1.0)
			held[phrase[i].note % 12] += weight
			total += weight
		var best := {}
		var best_score := -1e9
		for root in 12:
			if whole[root] <= 0.0 and root != tonic:
				continue
			var third := 3 if whole[(root + 3) % 12] > whole[(root + 4) % 12] else 4
			var fifth := 6 if whole[(root + 7) % 12] <= 0.0 and whole[(root + 6) % 12] > 0.0 else 7
			var covered: float = held[root] + 0.8 * held[(root + third) % 12] + 0.7 * held[(root + fifth) % 12]
			var outside: float = total - held[root] - held[(root + third) % 12] - held[(root + fifth) % 12]
			var score := covered - 0.15 * outside
			score += total * (0.10 if root == tonic else (0.05 if root == (tonic + 7) % 12 else 0.0))
			score += total * (0.06 if root == before else 0.0)
			if score > best_score:
				best_score = score
				best = { "root": root, "third": third, "fifth": fifth }
		before = best.root
		chords.append({ "start": phrase[0].start, "end": phrase.back().end, "root": best.root, "third": best.third, "fifth": best.fifth })
	return chords


static func _is_one_line(notes: Array) -> bool:
	var reach := -1e9
	for n in notes:
		if n.start < reach - 0.05:
			return false
		reach = maxf(reach, n.end)
	return not notes.is_empty()


static func _u16(data: PackedByteArray, at: int) -> int:
	return data[at] << 8 | data[at + 1]


static func _u32(data: PackedByteArray, at: int) -> int:
	return data[at] << 24 | data[at + 1] << 16 | data[at + 2] << 8 | data[at + 3]


## A number written in 7 bits at a time: [the number, where the next byte is].
static func _variable(data: PackedByteArray, at: int) -> Array:
	var value := 0
	while at < data.size():
		var b := data[at]
		at += 1
		value = value << 7 | (b & 0x7F)
		if not b & 0x80:
			break
	return [value, at]
