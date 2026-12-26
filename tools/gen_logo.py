#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 hacha
"""The start's wordmark (app/engine/logo.c) as tables: LUMA over GRAFT, drawn here as polygons.

    python3 tools/gen_logo.py > app/engine/logo_shape.h

Two outlines: the letters, and the same with their edges 1 px in (what is between the two is the line thrown out when
the halves meet). Each as slabs: from one corner's height to the next no edge starts, ends or crosses another, so a row
in it meets the same edges in the same order: pairs of x, in and out of the letters. Units: 1/64 px of the 240 x 240
screen."""
S = 26                                   # a stroke; a letter is 100 high
LETTERS = {                              # its width, its outline, its hole
    "L": (62, [(0, 0), (S, 0), (S, 74), (62, 74), (62, 100), (0, 100)], []),
    "U": (76, [(0, 0), (S, 0), (S, 74), (50, 74), (50, 0), (76, 0), (76, 78), (54, 100), (0, 100)], []),
    "M": (104, [(0, 0), (29, 0), (52, 40), (75, 0), (104, 0), (104, 100), (78, 100), (78, 45), (59, 78), (45, 78),
                (26, 45), (26, 100), (0, 100)], []),
    "A": (80, [(22, 0), (80, 0), (80, 100), (54, 100), (54, 80), (26, 80), (26, 100), (0, 100), (0, 22)],
          [(33, 24), (54, 24), (54, 57), (26, 57), (26, 31)]),
    "G": (78, [(22, 0), (78, 0), (78, 24), (33, 24), (26, 31), (26, 76), (52, 76), (52, 64), (41, 64), (41, 43),
               (78, 43), (78, 100), (0, 100), (0, 22)], []),
    "R": (80, [(0, 0), (58, 0), (80, 22), (80, 50), (66, 63), (82, 100), (54, 100), (41, 68), (26, 68), (26, 100),
               (0, 100)], [(26, 24), (48, 24), (54, 30), (54, 42), (49, 47), (26, 47)]),
    "F": (62, [(0, 0), (62, 0), (62, 24), (26, 24), (26, 43), (57, 43), (57, 66), (26, 66), (26, 100), (0, 100)], []),
    "T": (72, [(0, 0), (72, 0), (72, 24), (49, 24), (49, 100), (23, 100), (23, 24), (0, 24)], []),
}
GAP = 8                                  # between letters
SIZE = 0.90
WIDTH = 216 * SIZE
WORDS = (("LUMA", 120 - 72 * SIZE, 74 * SIZE), ("GRAFT", 120 + 8 * SIZE, 64 * SIZE))
INSET = 1.0


def area(p):
    return sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(p, p[1:] + p[:1])) / 2


def moved(p, d):
    """the polygon with every edge d further in (d < 0: out)"""
    s = 1 if area(p) > 0 else -1
    lines = []
    for a, b in zip(p, p[1:] + p[:1]):
        dx, dy = b[0] - a[0], b[1] - a[1]
        n = (dx * dx + dy * dy) ** 0.5
        nx, ny = -dy / n * s, dx / n * s
        lines.append((nx, ny, nx * a[0] + ny * a[1] + d))
    out = []
    for (a, b, c), (d_, e, f) in zip(lines[-1:] + lines[:-1], lines):
        k = a * e - b * d_
        out.append(((c * e - b * f) / k, (a * f - c * d_) / k))
    return out


def outlines(inset):
    words = []
    for word, y, h in WORDS:
        k = WIDTH / (sum(LETTERS[c][0] for c in word) + GAP * (len(word) - 1))
        x, polys = (240 - WIDTH) / 2, []
        for c in word:
            w, line, hole = LETTERS[c]
            for p, d in ((line, inset), (hole, -inset)):
                if p:
                    q = [(x + a * k, y + b * h / 100) for a, b in p]
                    polys.append(moved(q, d) if inset else q)
            x += (w + GAP) * k
        words.append(polys)
    return words


def slabs(polys):
    ys = sorted({round(y * 64) for p in polys for _, y in p})
    out = []
    for y0, y1 in zip(ys, ys[1:]):
        cross = []
        for p in polys:
            for (ax, ay), (bx, by) in zip(p, p[1:] + p[:1]):
                if round(ay * 64) == round(by * 64):
                    continue
                if ay > by:
                    ax, ay, bx, by = bx, by, ax, ay
                if round(ay * 64) <= y0 and round(by * 64) >= y1:
                    at = [ax + (bx - ax) * (min(max(y / 64, ay), by) - ay) / (by - ay) for y in (y0, y1)]
                    cross.append((round(at[0] * 64), round(at[1] * 64)))
        cross.sort(key=lambda c: (c[0] + c[1], c[0]))
        assert len(cross) % 2 == 0 and all(a[0] <= b[0] and a[1] <= b[1] for a, b in zip(cross, cross[1:])), (y0, cross)
        out.append((y0, y1, cross))
    return out


def main():
    print("/* SPDX-License-Identifier: GPL-3.0-only\n * Copyright (C) 2026 hacha */")
    print("/* Made by tools/gen_logo.py: change it there. 1/64 px */")
    xs, rows, first = [], [], [0]
    for inset in (0, INSET):
        for polys in outlines(inset):
            for y0, y1, cross in slabs(polys):
                rows.append((y0, y1, len(xs), len(cross)))
                xs += cross
            first.append(len(rows))
    print("/* a slab: its rows, the first of its edges, how many */")
    print("static const struct { int16_t y0, y1; uint16_t at, n; } LOGO_SLAB[] = {")
    for r in rows:
        print("    {%d, %d, %d, %d}," % r)
    print("};\n/* an edge: its x at the slab's top and bottom */\nstatic const int16_t LOGO_X[][2] = {")
    for i in range(0, len(xs), 8):
        print("    " + " ".join("{%d, %d}," % x for x in xs[i:i + 8]))
    print("};\n/* LUMA, GRAFT; the two 1 px in: each one's first slab */")
    print("static const uint8_t LOGO_FIRST[] = {%s};" % ", ".join(map(str, first)))
    k = WIDTH / (sum(LETTERS[c][0] for c in "LUMA") + 3 * GAP)
    print("/* the middle of the M: what the end goes through */")
    print("#define LOGO_MX %.2ff\n#define LOGO_MY %.2ff" % ((240 - WIDTH) / 2 + (62 + 76 + 2 * GAP + 52) * k,
                                                            WORDS[0][1] + 0.57 * WORDS[0][2]))


if __name__ == "__main__":
    main()
