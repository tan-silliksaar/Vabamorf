#!/usr/bin/env python3
"""Emit a C file with the analyzer lexicon as a byte array."""

import pathlib
import sys


def main() -> int:
    if len(sys.argv) != 3:
        print("usage: embed_dict.py <et.dct> <out.c>", file=sys.stderr)
        return 2
    src = pathlib.Path(sys.argv[1])
    dst = pathlib.Path(sys.argv[2])
    data = src.read_bytes()
    dst.parent.mkdir(parents=True, exist_ok=True)
    with dst.open("w", encoding="ascii") as out:
        out.write("/* Generated from %s. Do not edit. */\n" % src.name)
        out.write("const unsigned char vabamorf_et_dct[] = {\n")
        for i in range(0, len(data), 12):
            chunk = data[i : i + 12]
            hexes = ", ".join("0x%02x" % b for b in chunk)
            out.write("  %s,\n" % hexes)
        out.write("};\n")
        out.write("const unsigned int vabamorf_et_dct_len = %d;\n" % len(data))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
