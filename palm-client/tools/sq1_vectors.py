#!/usr/bin/env python3
"""
Turns meshseq's test-vectors.json (github.com/gurton-thego/meshseq, MIT,
(c) 2026 gurton-thego) into tests/sq1_vectors.h for tests/test_sq1.c.

    python3 tools/sq1_vectors.py path/to/test-vectors.json > tests/sq1_vectors.h

Only what the Visor's decoder reports is kept: the header values, the
sequence length, loop, pickup, swing, the message, and the notes and swung
starts of the voice it plays (the first with notes).
"""
import json
import sys


def cstr(s):
    """A C string literal with every non-alphanumeric byte octal-escaped (no trigraphs, no greedy \\x)."""
    if s is None:
        return "NULL"
    out = []
    for b in s.encode("utf-8"):
        c = chr(b)
        out.append(c if c.isascii() and c.isalnum() else "\\%03o" % b)
    return '"' + "".join(out) + '"'


def main():
    vectors = json.load(open(sys.argv[1], encoding="utf-8"))["vectors"]
    print("/* Made by tools/sq1_vectors.py from meshseq's test-vectors.json (MIT, (c) 2026 gurton-thego). */")
    print("/* Don't edit: run the tool again. */")
    tables = []
    rows = []
    for k, v in enumerate(vectors):
        e = v["expect"]
        notes, swung, voice = [], [], 0
        for part in sorted(e.get("voices", []), key=lambda p: p["voice"]):
            if part.get("notes"):
                voice = part["voice"]
                notes = part["notes"]
                swung = part.get("swung_starts", [])
                break
        if notes:
            tables.append("static const long kNotes%d[] = { %s };" % (
                k, ", ".join("%d, %d, %d" % tuple(n) for n in notes)))
        if swung:
            # in 1/300 steps, which the decoder works in exactly
            tables.append("static const long kSwung%d[] = { %s };" % (
                k, ", ".join(str(round(x * 300)) for x in swung)))
        rows.append("\t{ %s, %s, %s, %d, %d, %d, %d, %d, %d, %d, %d, %d, %s, %d, %d, %s, %d, %s }," % (
            cstr(v["name"]), cstr(v.get("text")), cstr(v.get("hex")), 1 if "error" in e else 0,
            e.get("bpm", 0), e.get("grid", 0), e.get("bar_steps", 0), e.get("length_steps", 0),
            1 if e.get("loop") else 0, e.get("pickup", 0), e.get("swing", 0), 1 if e.get("swing16") else 0,
            cstr(e.get("message")), voice, len(notes), "kNotes%d" % k if notes else "NULL",
            len(swung), "kSwung%d" % k if swung else "NULL"))
    print("\n".join(tables))
    print("static const Sq1Vector kVectors[] = {")
    print("\n".join(rows))
    print("};")


if __name__ == "__main__":
    main()
