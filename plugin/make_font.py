# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
# GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
# Turns the two TeX Gyre Heros fonts in plugin/fonts/ (a free twin of Helvetica) into plugin/font_heros.h: the letters as
# shapes, so the panel can draw text the same way on every computer without loading a font. Run again only if a font
# changes:
#   python3 plugin/make_font.py
import pathlib
import struct

here = pathlib.Path(__file__).parent
data, tables = b"", {}
u16 = lambda at: struct.unpack_from(">H", data, at)[0]
i16 = lambda at: struct.unpack_from(">h", data, at)[0]
u32 = lambda at: struct.unpack_from(">I", data, at)[0]


def character_map():
    cmap = tables["cmap"]
    for i in range(u16(cmap + 2)):
        at = cmap + u32(cmap + 4 + 8 * i + 4)
        if u16(at) != 4:
            continue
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
    raise SystemExit("no usable character map")


# ---- CFF outlines (cubic curves, each turned into four simpler ones)
def cff_index(at):
    count = u16(at)
    if not count:
        return [], at + 2
    size = data[at + 2]
    offsets = [int.from_bytes(data[at + 3 + size * i:at + 3 + size * (i + 1)], "big") for i in range(count + 1)]
    base = at + 3 + size * (count + 1) - 1
    return [(base + offsets[i], base + offsets[i + 1]) for i in range(count)], base + offsets[count]


def cff_dict(span):
    at, end = span
    found, stack = {}, []
    while at < end:
        b = data[at]
        at += 1
        if b <= 21:
            if b == 12:
                b = 1200 + data[at]
                at += 1
            found[b], stack = stack, []
        elif b == 28:
            stack.append(i16(at))
            at += 2
        elif b == 29:
            stack.append(struct.unpack_from(">i", data, at)[0])
            at += 4
        elif b == 30:
            while data[at] & 0x0F != 0x0F and data[at] >> 4 != 0x0F:
                at += 1
            at += 1
            stack.append(0)
        elif b < 247:
            stack.append(b - 139)
        elif b < 251:
            stack.append((b - 247) * 256 + data[at] + 108)
            at += 1
        else:
            stack.append(-(b - 251) * 256 - data[at] - 108)
            at += 1
    return found


def cff_setup():
    base = tables["CFF "]
    _, at = cff_index(base + data[base + 2])
    tops, at = cff_index(at)
    _, at = cff_index(at)
    global_subrs, at = cff_index(at)
    top = cff_dict(tops[0])
    charstrings, _ = cff_index(base + top[17][0])
    local_subrs = []
    if 18 in top:
        size, offset = top[18]
        private = cff_dict((base + offset, base + offset + size))
        if 19 in private:
            local_subrs, _ = cff_index(base + offset + private[19][0])
    return charstrings, local_subrs, global_subrs


def cff_steps(glyph, charstrings, local_subrs, global_subrs):
    out, stack = [], []
    x = y = 0.0
    stems, start, done = 0, None, False
    bias = lambda s: 107 if len(s) < 1240 else 1131 if len(s) < 33900 else 32768

    def close():
        nonlocal start
        if start and (x, y) != start:
            out.append((1, start[0], start[1], 0, 0))
        start = None

    def move(dx, dy):
        nonlocal x, y, start
        close()
        x, y = x + dx, y + dy
        start = (x, y)
        out.append((0, x, y, 0, 0))

    def line(dx, dy):
        nonlocal x, y
        x, y = x + dx, y + dy
        out.append((1, x, y, 0, 0))

    def curve(a, b, c, d, e, f):
        nonlocal x, y
        p = [(x, y), (x + a, y + b), (x + a + c, y + b + d), (x + a + c + e, y + b + d + f)]
        x, y = p[3]
        halve = lambda m, n: ((m[0] + n[0]) / 2, (m[1] + n[1]) / 2)

        def split(q):
            ab, bc, cd = halve(q[0], q[1]), halve(q[1], q[2]), halve(q[2], q[3])
            abc, bcd = halve(ab, bc), halve(bc, cd)
            mid = halve(abc, bcd)
            return [q[0], ab, abc, mid], [mid, bcd, cd, q[3]]

        for half in split(p):
            for q in split(half):
                cx = (3 * q[1][0] - q[0][0] + 3 * q[2][0] - q[3][0]) / 4
                cy = (3 * q[1][1] - q[0][1] + 3 * q[2][1] - q[3][1]) / 4
                out.append((2, cx, cy, q[3][0], q[3][1]))

    def run(span):
        nonlocal stems, done, stack
        at, end = span
        while at < end and not done:
            b = data[at]
            at += 1
            if b >= 32 or b == 28:
                if b == 28:
                    stack.append(i16(at))
                    at += 2
                elif b < 247:
                    stack.append(b - 139)
                elif b < 251:
                    stack.append((b - 247) * 256 + data[at] + 108)
                    at += 1
                elif b < 255:
                    stack.append(-(b - 251) * 256 - data[at] - 108)
                    at += 1
                else:
                    stack.append(struct.unpack_from(">i", data, at)[0] / 65536)
                    at += 4
                continue
            if b in (1, 3, 18, 23):  # stem hints
                stems += len(stack) // 2
                stack = []
            elif b in (19, 20):  # hint mask
                stems += len(stack) // 2
                stack = []
                at += (stems + 7) // 8
            elif b == 21:
                move(stack[-2], stack[-1])
                stack = []
            elif b == 22:
                move(stack[-1], 0)
                stack = []
            elif b == 4:
                move(0, stack[-1])
                stack = []
            elif b == 5:
                for i in range(0, len(stack) - 1, 2):
                    line(stack[i], stack[i + 1])
                stack = []
            elif b in (6, 7):
                across = b == 6
                for v in stack:
                    line(v, 0) if across else line(0, v)
                    across = not across
                stack = []
            elif b == 8:
                for i in range(0, len(stack) - 5, 6):
                    curve(*stack[i:i + 6])
                stack = []
            elif b == 24:
                i = 0
                while len(stack) - i >= 8:
                    curve(*stack[i:i + 6])
                    i += 6
                line(stack[i], stack[i + 1])
                stack = []
            elif b == 25:
                i = 0
                while len(stack) - i >= 8:
                    line(stack[i], stack[i + 1])
                    i += 2
                curve(*stack[i:i + 6])
                stack = []
            elif b in (26, 27):
                i, extra = 0, 0
                if len(stack) % 4:
                    extra, i = stack[0], 1
                while i + 3 < len(stack):
                    a, c, d, e = stack[i:i + 4]
                    curve(extra, a, c, d, 0, e) if b == 26 else curve(a, extra, c, d, e, 0)
                    extra = 0
                    i += 4
                stack = []
            elif b in (30, 31):
                across = b == 31
                i = 0
                while len(stack) - i >= 4:
                    last = stack[i + 4] if len(stack) - i == 5 else 0
                    a, c, d, e = stack[i:i + 4]
                    curve(a, 0, c, d, last, e) if across else curve(0, a, c, d, e, last)
                    across = not across
                    i += 4
                stack = []
            elif b in (10, 29):
                subrs = local_subrs if b == 10 else global_subrs
                run(subrs[int(stack.pop()) + bias(subrs)])
            elif b == 11:
                return
            elif b == 14:
                done = True
            elif b == 12:
                kind = data[at]
                at += 1
                s = stack
                if kind == 35:  # flex
                    curve(*s[0:6]), curve(*s[6:12])
                elif kind == 34:
                    curve(s[0], 0, s[1], s[2], s[3], 0), curve(s[4], 0, s[5], -s[2], s[6], 0)
                elif kind == 36:
                    curve(s[0], s[1], s[2], s[3], s[4], 0), curve(s[5], 0, s[6], s[7], s[8], -(s[1] + s[3] + s[7]))
                elif kind == 37:
                    dx, dy = sum(s[0:10:2]), sum(s[1:10:2])
                    curve(*s[0:6])
                    curve(s[6], s[7], s[8], s[9], s[10] if abs(dx) > abs(dy) else -dx, -dy if abs(dx) > abs(dy) else s[10])
                else:
                    raise SystemExit("an operator this script does not know: 12 %d" % kind)
                stack = []
            else:
                raise SystemExit("an operator this script does not know: %d" % b)

    run(charstrings[glyph])
    close()
    return out


def notice():
    names = tables["name"]
    for i in range(u16(names + 2)):
        platform, _, _, key, length, offset = struct.unpack_from(">6H", data, names + 6 + 12 * i)
        if key == 0:
            at = names + u16(names + 4) + offset
            return data[at:at + length].decode("utf-16-be" if platform == 3 else "latin1")
    return ""


lines = []
for face, file in (("heros_regular", "texgyreheros-regular.otf"), ("heros_bold", "texgyreheros-bold.otf")):
    data = (here / "fonts" / file).read_bytes()
    tables = {}
    for i in range(u16(4)):
        tag, _, offset, _ = struct.unpack_from(">4sIII", data, 12 + 16 * i)
        tables[tag.decode("latin1")] = offset
    widths = u16(tables["hhea"] + 34)
    characters, cff = character_map(), cff_setup()
    steps, letters = [], []
    for code in range(32, 127):
        glyph = characters.get(code, 0)
        shape = cff_steps(glyph, *cff)
        letters.append((len(steps), len(shape), u16(tables["hmtx"] + 4 * min(glyph, widths - 1))))
        steps += [(k, round(a), round(b), round(c), round(d)) for k, a, b, c, d in shape]
    if not lines:
        lines = [
            "// Made by make_font.py from the fonts in fonts/; do not edit.",
            "// TeX Gyre Heros, under the GUST Font License (fonts/GUST-FONT-LICENSE.txt), its outlines turned into shapes.",
            "// " + " ".join(notice().split()),
            "#pragma once",
            "#include <cstdint>",
            "",
            "namespace paint {",
            "struct Step { uint8_t kind; int16_t a, b, c, d; };    // 0 move, 1 line, 2 curve with one control point",
            "struct Letter { uint16_t first, count, advance; };    // for characters 32 to 126",
            "struct Face { int units; const Step *steps; const Letter *letters; };",
        ]
    lines.append("static const Step %s_steps[] = {" % face)
    lines += ["\t" + " ".join("{%d,%d,%d,%d,%d}," % s for s in steps[i:i + 6]) for i in range(0, len(steps), 6)]
    lines.append("};")
    lines.append("static const Letter %s_letters[] = {" % face)
    lines += ["\t" + " ".join("{%d,%d,%d}," % l for l in letters[i:i + 8]) for i in range(0, len(letters), 8)]
    lines.append("};")
    lines.append("static const Face %s = { %d, %s_steps, %s_letters };" % (face.upper(), u16(tables["head"] + 18), face, face))
    print(face, len(letters), "letters,", len(steps), "steps")
lines += ["}", ""]
(here / "font_heros.h").write_text("\n".join(lines))
