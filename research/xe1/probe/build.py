#!/usr/bin/env python3
"""Build the X-E1 2.71 settings-probe RAM overlay.

usage: build.py STOCK_FFUSER_BIN OUT_DIR [--watch] [--wide] [--apply]

--watch builds the readout variant: each photo shows the words listed under
WATCH in probe.c instead of the changes. --wide watches 14 sibling settings objects
(0x400 bytes each) instead of the default two regions. --apply writes the
APPLY list in probe.c into the live settings on the first photo.

STOCK_FFUSER_BIN is the ffuser.bin of an unmodified 2.71 startup card (the RAM
image at address 0); it supplies the stock words each edit checks. Writes
OUT_DIR/overlay.json for `fujimod-sd-card sd-boot-v1-startup --ram-overlay`.
Needs clang, ld.lld and llvm-objcopy. The overlay is generated, not committed:
it is mostly firmware-replacing code words.

What the overlay changes (RAM only, nothing is flashed):
- The debug settings screen at 0x1438FE4..0x143D600, reachable only from the
  factory debug menu tables, becomes the probe code, its configuration and its
  snapshot buffers.
- The metadata setup at 0x151A9E4 runs on every capture instead of once, and
  calls the probe to write the EXIF Software text instead of
  "Digital Camera X-E1 Ver2.71".
"""
import json, os, struct, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
CAVE = (0x1438FE4, 0x143D600)
BUFFERS = 0x1439C00  # first runtime buffer (the seen bitmap in probe.c)
SETUP = 0x151A9E4
ONCE_BRANCH = 0x151AA00   # beq 0x151aa98: skip when already built
HOOK = 0x151AA2C  # mov r0, r6 / movw r1 / movt r1 / mov r2, #0xf: copy "Digital Camera "
AFTER_SOFTWARE = 0x151AA70
STOCK = {ONCE_BRANCH: 0x0A000024, HOOK: 0xE1A00006, HOOK + 4: 0xE30A1AB4, HOOK + 8: 0xE3401151,
         HOOK + 12: 0xE3A0200F}


def branch(at, to, link):
    offset = (to - (at + 8)) >> 2
    return (0xEB000000 if link else 0xEA000000) | (offset & 0xFFFFFF)


def build(work, defines=()):
    flags = ["--target=armv7a-none-eabi", "-marm", "-mcpu=cortex-r4", "-mfloat-abi=soft",
             "-Os", "-fno-unroll-loops", "-ffreestanding", "-fno-builtin", "-nostdlib",
             "-fno-stack-protector", "-fno-pic", *defines]
    obj, elf, out = (os.path.join(work, n) for n in ("probe.o", "probe.elf", "probe.bin"))
    subprocess.run(["clang", *flags, "-c", os.path.join(HERE, "probe.c"), "-o", obj], check=True)
    subprocess.run(["ld.lld", "-e", "probe", "-T", os.path.join(HERE, "probe.ld"), obj, "-o", elf], check=True)
    subprocess.run(["llvm-objcopy", "-O", "binary", elf, out], check=True)
    sections = subprocess.run(["llvm-objdump", "-h", elf], check=True, capture_output=True,
                              text=True).stdout
    spans = []
    for line in sections.splitlines():
        parts = line.split()
        if len(parts) >= 4 and parts[1] in (".text", ".config", ".data"):
            size, address = int(parts[2], 16), int(parts[3], 16)
            spans.append((address, address + size))
    return open(out, "rb").read(), spans


def main():
    stock_path, out_dir = sys.argv[1:3]
    defines = [f"-D{f[2:].upper()}" for f in sys.argv[3:] if f in ("--watch", "--wide", "--apply")]
    ram = open(stock_path, "rb").read()
    word = lambda a: struct.unpack_from("<I", ram, a)[0]
    for at, value in STOCK.items():
        if word(at) != value:
            sys.exit(f"stock word at {at:#x} is {word(at):#x}, expected {value:#x}: not X-E1 2.71")
    with tempfile.TemporaryDirectory() as work:
        blob, spans = build(work, defines)
    edits = []
    for start, end in spans:
        if not (CAVE[0] <= start and end <= BUFFERS):
            sys.exit(f"probe section {start:#x}..{end:#x} reaches the runtime buffers or leaves the cave")
        for at in range(start & ~3, (end + 3) & ~3, 4):
            new = struct.unpack_from("<I", blob, at - CAVE[0])[0]
            edits.append({"address": at, "old": word(at), "new": new,
                          "what": "settings probe in the debug settings screen"})
    edits += [
        {"address": ONCE_BRANCH, "old": STOCK[ONCE_BRANCH], "new": 0xE320F000,
         "what": "metadata setup runs on every capture"},
        {"address": HOOK, "old": STOCK[HOOK], "new": 0xE59B1000,
         "what": "r1 = the setup's return address (ldr r1, [fp])"},
        {"address": HOOK + 4, "old": STOCK[HOOK + 4], "new": 0xE1A00006,
         "what": "r0 = the Software text buffer (mov r0, r6)"},
        {"address": HOOK + 8, "old": STOCK[HOOK + 8], "new": branch(HOOK + 8, CAVE[0], True),
         "what": "Software text comes from the settings probe"},
        {"address": HOOK + 12, "old": STOCK[HOOK + 12],
         "new": branch(HOOK + 12, AFTER_SOFTWARE, False),
         "what": "skip the stock Software text"},
    ]
    os.makedirs(out_dir, exist_ok=True)
    with open(os.path.join(out_dir, "overlay.json"), "w") as f:
        json.dump({"regions": [], "edits": edits}, f, indent=1)
    print(f"{len(edits)} word edits -> {out_dir}/overlay.json")


if __name__ == "__main__":
    main()
