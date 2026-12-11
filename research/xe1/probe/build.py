#!/usr/bin/env python3
"""Build the X-E1 2.71 settings-probe RAM overlay.

usage: build.py STOCK_FFUSER_BIN OUT_DIR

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
SETUP = 0x151A9E4
ONCE_BRANCH = 0x151AA00   # beq 0x151aa98: skip when already built
COPY_SOFTWARE = 0x151AA30  # movw r1, #0xaab4 (r0 = Software text buffer)
AFTER_SOFTWARE = 0x151AA70
STOCK = {ONCE_BRANCH: 0x0A000024, COPY_SOFTWARE: 0xE30A1AB4, COPY_SOFTWARE + 4: 0xE3401151}


def branch(at, to, link):
    offset = (to - (at + 8)) >> 2
    return (0xEB000000 if link else 0xEA000000) | (offset & 0xFFFFFF)


def build(work):
    flags = ["--target=armv7a-none-eabi", "-marm", "-mcpu=cortex-r4", "-mfloat-abi=soft",
             "-Os", "-fno-unroll-loops", "-ffreestanding", "-fno-builtin", "-nostdlib",
             "-fno-stack-protector", "-fno-pic"]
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
    ram = open(stock_path, "rb").read()
    word = lambda a: struct.unpack_from("<I", ram, a)[0]
    for at, value in STOCK.items():
        if word(at) != value:
            sys.exit(f"stock word at {at:#x} is {word(at):#x}, expected {value:#x}: not X-E1 2.71")
    with tempfile.TemporaryDirectory() as work:
        blob, spans = build(work)
    edits = []
    for start, end in spans:
        if not (CAVE[0] <= start and end <= CAVE[1]):
            sys.exit(f"probe section {start:#x}..{end:#x} leaves the debug screen cave")
        for at in range(start & ~3, (end + 3) & ~3, 4):
            new = struct.unpack_from("<I", blob, at - CAVE[0])[0]
            edits.append({"address": at, "old": word(at), "new": new,
                          "what": "settings probe in the debug settings screen"})
    edits += [
        {"address": ONCE_BRANCH, "old": STOCK[ONCE_BRANCH], "new": 0xE320F000,
         "what": "metadata setup runs on every capture"},
        {"address": COPY_SOFTWARE, "old": STOCK[COPY_SOFTWARE],
         "new": branch(COPY_SOFTWARE, CAVE[0], True),
         "what": "Software text comes from the settings probe"},
        {"address": COPY_SOFTWARE + 4, "old": STOCK[COPY_SOFTWARE + 4],
         "new": branch(COPY_SOFTWARE + 4, AFTER_SOFTWARE, False),
         "what": "skip the stock Software text"},
    ]
    os.makedirs(out_dir, exist_ok=True)
    with open(os.path.join(out_dir, "overlay.json"), "w") as f:
        json.dump({"regions": [], "edits": edits}, f, indent=1)
    print(f"{len(edits)} word edits -> {out_dir}/overlay.json")


if __name__ == "__main__":
    main()
