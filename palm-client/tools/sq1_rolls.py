#!/usr/bin/env python3
"""
What src/sq1_roll.c should draw for meshseq's test vectors, for
tests/test_sq1.c: drawn here from the notes and drum hits the vectors list,
not from the payload, so the decoder is checked too.

    python3 tools/sq1_rolls.py path/to/test-vectors.json > tests/sq1_rolls.h

A picture is kept as the FNV-1a hash of its bitmap. The sizes are the
player's row (91 x 14), the same in large text with many voices (80 x 7), and
the strip in a conversation (125 x 16).
"""
import json
import sys

DRUM_ROW = (3, 2, 0, 0, 0, 1, 1, 0)
SIZES = ((91, 14), (80, 7), (125, 16))
THICK = 2


def blank(w, h):
    return [[0] * w for _ in range(h)]


def bar(pic, x0, x1, y, dotted=False):
    for yy in range(y, y + THICK):
        for x in range(x0, x1 + 1):
            if x < len(pic[0]) and not (dotted and (x + yy) % 2):
                pic[yy][x] = 1


def notes(pic, voice, lo, hi, length, dotted=False):
    w, h = len(pic[0]), len(pic)
    for start, n, pitch in voice["notes"]:
        x0, x1 = start * w // length, ((start + n) * w - 1) // length
        if x1 > x0:
            x1 -= 1
        bar(pic, x0, x1, h - THICK - (pitch - lo) * (h - THICK) // max(1, hi - lo), dotted)


def drums(pic, hits, length):
    w, h = len(pic[0]), len(pic)
    for step, sound, _ in hits:
        if step < length:
            bar(pic, step * w // length, step * w // length, DRUM_ROW[sound] * (h - THICK) // 3)


def fnv(pic):
    h = 0x811C9DC5
    for row in pic:
        bits = row + [0] * (128 - len(row))
        for i in range(0, 128, 8):
            h = ((h ^ int("".join(map(str, bits[i:i + 8])), 2)) * 0x01000193) & 0xFFFFFFFF
    return h


def main():
    print("/* Made by tools/sq1_rolls.py from meshseq's test-vectors.json (MIT, (c) 2026 gurton-thego). */")
    print("/* Don't edit: run the tool again. */")
    print("/* vector, size (w, h), part (-1 drums, -2 all), voice, instrument, hash */")
    print("static const struct { int vector, w, h, part, voice, instrument; unsigned long hash; } kRolls[] = {")
    for k, v in enumerate(json.load(open(sys.argv[1], encoding="utf-8"))["vectors"]):
        e = v["expect"]
        if "error" in e or not v.get("hex"):
            continue
        voices = sorted((p for p in e.get("voices", []) if p.get("notes")), key=lambda p: p["voice"])
        hits, length = (e.get("drums") or {}).get("hits", []), e["length_steps"]
        for w, h in SIZES:
            def row(part, voice, instrument, pic):
                print("\t{ %d, %d, %d, %d, %d, %d, 0x%08XUL }," % (k, w, h, part, voice, instrument, fnv(pic)))
            pitches = [n[2] for p in voices for n in p["notes"]]
            both = blank(w, h)
            for i, p in enumerate(voices):
                mine, pic = [n[2] for n in p["notes"]], blank(w, h)
                notes(pic, p, min(mine), max(mine), length)
                row(i, p["voice"], p["instrument"], pic)
                notes(both, p, min(pitches), max(pitches), length, dotted=i > 0)
            pic = blank(w, h)
            drums(pic, hits, length)
            row(-1, 1 if any(s < length for s, _, _ in hits) else 0, 0, pic)
            row(-2, 0, 0, both if voices else pic)
    print("};")


if __name__ == "__main__":
    main()
