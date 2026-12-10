#!/usr/bin/env python3
"""De-obfuscate a Fujifilm X-E1 v2.71 firmware update for static analysis.

Reader-supplied input: the official X-E1 2.71 update file (FWUP0001.DAT).
This script does not contain, and must never contain, any firmware bytes.
It verifies the input by SHA-256 before doing anything, then writes a
de-obfuscated payload ready to load in Ghidra.

    python3 extract.py /path/to/FWUP0001.DAT [outdir]

Container (see static-analysis.md for detail):
  0x000  u32    record/ID count
  0x004  0x200  ASCII-hex table of 8-digit IDs
  0x204  u32    payload format version = 2
  0x208  u32    field = 0x71
  0x20C  u32    header value 0x9B6DDC66 (integrity check; verified in boot ROM)
  0x210  u32    field = 1
  0x214  ...    body, stored as a bitwise NOT of the real image

Load in Ghidra as ARM:LE:32:v7, image base 0x00FBFFA8.
"""
import hashlib
import json
import os
import re
import struct
import sys

EXPECTED_SHA256 = "2cd3be7c65a3c269a1be230180d6da9634c37755389963705c35ae1081090a63"
PAYLOAD_OFF = 0x204
INVERT_FROM = 0x214
BASE = 0xFBFFA8


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    src = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else "."
    d = open(src, "rb").read()

    got = hashlib.sha256(d).hexdigest()
    if got != EXPECTED_SHA256:
        sys.exit(f"SHA-256 mismatch.\n  expected {EXPECTED_SHA256}\n  got      {got}\n"
                 "This is not the recognised X-E1 2.71 update; aborting.")

    os.makedirs(out, exist_ok=True)
    # Only the body (from 0x214) is inverted; the four header words are plaintext.
    payload = d[PAYLOAD_OFF:INVERT_FROM] + bytes(b ^ 0xFF for b in d[INVERT_FROM:])
    open(os.path.join(out, "xe1_payload.bin"), "wb").write(payload)

    # payload index 0 maps to file offset 0x204, so VA = index + BASE.
    landmarks = {}
    for pat in [b"PROVIA", b"ASTIA", b"Velvia", b"PRO Neg. Std", b"PRO Neg. Hi",
                b"MONOCHROME", b"SEPIA", b"OSD DEBUG MODE SCREEN SELECT",
                b"Software Version:", b"Script Version:", b"AUTO_ACT"]:
        m = re.search(re.escape(pat) + b"\x00", payload) or re.search(re.escape(pat), payload)
        if m:
            landmarks[pat.decode()] = hex(m.start() + BASE)

    info = {
        "load_base": hex(BASE),
        "ghidra_language": "ARM:LE:32:v7",
        "anchors": {
            "film_sim_menu_builder": "0x01439520",
            "debug_screen_handler": "0x0144AFD4",
            "text_draw_helper": "0x01455DA4",
            "settings_struct_ptr": "0x012854E4",
            "film_sim_index_offset": "0x748",
        },
        "landmarks": landmarks,
    }
    json.dump(info, open(os.path.join(out, "xe1_landmarks.json"), "w"), indent=2)
    print(json.dumps(info, indent=2))


if __name__ == "__main__":
    main()
