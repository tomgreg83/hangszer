# Turns plugin/fonts/Michroma-Regular.ttf into plugin/font_michroma.h: the letters as shapes, so the panel can draw text
# the same way on every computer without loading a font. Run again only if the font changes:
#   python3 plugin/make_font.py
import pathlib
import struct

here = pathlib.Path(__file__).parent
data = (here / "fonts" / "Michroma-Regular.ttf").read_bytes()


def u16(at):
    return struct.unpack_from(">H", data, at)[0]


def i16(at):
    return struct.unpack_from(">h", data, at)[0]


def u32(at):
    return struct.unpack_from(">I", data, at)[0]


tables = {}
for i in range(u16(4)):
    tag, _, offset, _ = struct.unpack_from(">4sIII", data, 12 + 16 * i)
    tables[tag.decode()] = offset

units = u16(tables["head"] + 18)
long_offsets = i16(tables["head"] + 50) == 1
ascender = i16(tables["hhea"] + 4)
widths_count = u16(tables["hhea"] + 34)


def advance(glyph):
    return u16(tables["hmtx"] + 4 * min(glyph, widths_count - 1))


def glyph_range(glyph):
    loca = tables["loca"]
    if long_offsets:
        return u32(loca + 4 * glyph), u32(loca + 4 * glyph + 4)
    return 2 * u16(loca + 2 * glyph), 2 * u16(loca + 2 * glyph + 2)


def character_map():
    cmap = tables["cmap"]
    for i in range(u16(cmap + 2)):
        at = cmap + u32(cmap + 4 + 8 * i + 4)
        if u16(at) == 4:
            count = u16(at + 6) // 2
            ends, starts = at + 14, at + 16 + 2 * count
            deltas, ranges = starts + 2 * count, starts + 4 * count
            found = {}
            for k in range(count):
                for code in range(u16(starts + 2 * k), min(u16(ends + 2 * k), 255) + 1):
                    offset = u16(ranges + 2 * k)
                    glyph = u16(ranges + 2 * k + offset + 2 * (code - u16(starts + 2 * k))) if offset else code
                    if glyph or not offset:
                        found[code] = (glyph + u16(deltas + 2 * k)) & 0xFFFF
            return found
    raise SystemExit("no character map this script can read")


def contours(glyph):
    """The outlines of a glyph: lists of (x, y, on the curve)."""
    start, end = glyph_range(glyph)
    if start == end:
        return []
    at = tables["glyf"] + start
    count = i16(at)
    at += 10
    if count < 0:    # made of other glyphs, moved into place
        out = []
        while True:
            flags, part = u16(at), u16(at + 2)
            at += 4
            if flags & 1:
                dx, dy = i16(at), i16(at + 2)
                at += 4
            else:
                dx, dy = struct.unpack_from(">bb", data, at)
                at += 2
            if flags & (8 | 64 | 128):
                raise SystemExit("a scaled part: not handled")
            out += [[(x + dx, y + dy, on) for x, y, on in c] for c in contours(part)]
            if not flags & 32:
                return out
    ends = [u16(at + 2 * i) for i in range(count)]
    at += 2 * count
    at += 2 + u16(at)    # the hinting instructions
    total = ends[-1] + 1
    flags = []
    while len(flags) < total:
        flag = data[at]
        at += 1
        flags.append(flag)
        if flag & 8:
            flags += [flag] * data[at]
            at += 1

    def coordinates(short, same):
        nonlocal at
        value, values = 0, []
        for flag in flags:
            if flag & short:
                value += data[at] if flag & same else -data[at]
                at += 1
            elif not flag & same:
                value += i16(at)
                at += 2
            values.append(value)
        return values

    xs = coordinates(2, 16)
    ys = coordinates(4, 32)
    points = [(xs[i], ys[i], bool(flags[i] & 1)) for i in range(total)]
    out, first = [], 0
    for last in ends:
        out.append(points[first:last + 1])
        first = last + 1
    return out


def steps(glyph):
    """The outlines as moves (0), lines (1) and curves with one control point (2)."""
    out = []
    for points in contours(glyph):
        middle = lambda a, b: ((a[0] + b[0]) // 2, (a[1] + b[1]) // 2, True)
        on = next((i for i, p in enumerate(points) if p[2]), None)
        if on is None:
            points = [middle(points[0], points[-1])] + points
            on = 0
        points = points[on:] + points[:on]
        out.append((0, points[0][0], points[0][1], 0, 0))
        control = None
        for point in points[1:] + points[:1]:
            if point[2]:
                if control:
                    out.append((2, control[0], control[1], point[0], point[1]))
                    control = None
                else:
                    out.append((1, point[0], point[1], 0, 0))
            else:
                if control:
                    half = middle(control, point)
                    out.append((2, control[0], control[1], half[0], half[1]))
                control = point
    return out


characters = character_map()
all_steps, letters = [], []
for code in range(32, 127):
    glyph = characters.get(code, 0)
    shape = steps(glyph)
    letters.append((len(all_steps), len(shape), advance(glyph)))
    all_steps += shape

lines = [
    "// Made by make_font.py from fonts/Michroma-Regular.ttf; do not edit.",
    "// Michroma: Copyright 2011 The Michroma Project Authors, SIL Open Font License 1.1 (fonts/OFL.txt).",
    "#pragma once",
    "#include <cstdint>",
    "",
    "namespace michroma {",
    "",
    f"inline constexpr float UNITS = {units};     // the size of the square the letters are drawn in",
    f"inline constexpr float ASCENDER = {ascender};    // from the baseline to the top of a line",
    "",
    "// kind 0: move to (a, b). 1: line to (a, b). 2: curve over (a, b) to (c, d). y upwards from the baseline.",
    "struct Step {",
    "\tuint8_t kind;",
    "\tint16_t a, b, c, d;",
    "};",
    "struct Letter {",
    "\tint first, count, advance;",
    "};",
    "",
    "inline constexpr Step STEPS[] = {",
]
for i in range(0, len(all_steps), 6):
    lines.append("\t" + " ".join("{%d,%d,%d,%d,%d}," % s for s in all_steps[i:i + 6]))
lines += ["};", "", "// The characters from the space (32) to the tilde (126).", "inline constexpr Letter LETTERS[] = {"]
for i in range(0, len(letters), 6):
    lines.append("\t" + " ".join("{%d,%d,%d}," % s for s in letters[i:i + 6]))
lines += ["};", "", "}", ""]
(here / "font_michroma.h").write_text("\n".join(lines))
print(f"{len(letters)} letters, {len(all_steps)} steps, {units} units, ascender {ascender}")
