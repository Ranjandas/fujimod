# X-E1 2.71 — firmware static analysis

Read-only static analysis of the official Fujifilm X-E1 firmware update
(`FWUP0001.DAT`, v2.71). No modified image was produced and nothing was run on
a camera. Reproduce with `extract.py` against a locally supplied update file.

| | |
|---|---|
| Body | `xe1` (X-Trans I, `exrpro` SoC) |
| Update | 38,274,220 bytes, SHA-256 `2cd3be7c…090a63` |
| Internal version | 3.63 (reported as 2.71) |
| CPU | ARMv7, little-endian |
| Load base | `0x00FBFFA8` |

## 1. Update container

```
0x000   u32     record/ID count (= 4)
0x004   0x200   table of 8-digit ASCII IDs, stored as ASCII-hex (model/region)
0x204   u32     payload format version   = 0x00000002
0x208   u32     field                    = 0x00000071
0x20C   u32     header value             = 0x9B6DDC66   (see §5)
0x210   u32     field                    = 0x00000001
0x214   ...     firmware body
```

**De-obfuscation.** The body is stored as a **bitwise NOT** of the real image,
beginning at `0x214`; the four header words at `0x204`–`0x213` are plaintext.
Inverting from `0x214` yields valid ARM code, readable strings, and the
expected `0x01234567 / 0x89ABCDEF` boundary markers.

## 2. Load base

Virtual address = payload offset + `0x00FBFFA8`, where the payload offset is the
byte position within `xe1_payload.bin` (equivalently `file_offset − 0x204`).
Derived by reconstructing ARMv7 `MOVW`/`MOVT` address-building pairs and voting
for the base that lands the most reconstructed pointers on string starts.
Confirmed because string references resolve to the exact code that uses them
(§3, §4). Ghidra import: `ARM:LE:32:v7`, image base `0x00FBFFA8`.

## 3. Film simulation menu

> **Correction:** this section's routine is a debug settings-dump screen and
> the film-sim index is at `settings + 0x768`; `+0x748` is COLOR. See
> [sd-boot.md](sd-boot.md).

Contiguous name table:

```
0x0143D738  PROVIA        0x0143D750  PRO Neg. Std
0x0143D740  ASTIA         0x0143D760  PRO Neg. Hi
0x0143D748  Velvia        0x0143D76C  MONOCHROME (+R/+Ye/+G follow)
                          0x0143D7A8  SEPIA
```

Menu-builder routine **`0x01439520`** draws these labels. It reads the active
simulation from the global settings structure (§6) and dispatches via a jump
table for the monochrome sub-variants.

## 4. Hidden debug / service screen

String `OSD DEBUG MODE SCREEN SELECT` at `0x0144C5B4`. Handler
**`0x0144AFD4`** renders the screen line-by-line through a text-draw helper
**`0x01455DA4`** `(row, col, string_ptr)` and toggles state via
**`0x01432510`**. Exposed fields include `Software Version:` (`0x01432100`) and
`Script Version:` (`0x01432130`). The input/state path that opens the screen is
not yet traced. A card-side script (`AUTO_ACT.SCR`, recognised in the on-card
filename table near file `0x2CC000`) is the most promising non-flashing entry
point.

## 5. Global settings structure

A pointer to the camera's main configuration structure lives at VA
**`0x012854E4`**; 844 sites across the image read through it. The **active film
simulation index is at `settings + 0x748`** — the key the colour pipeline is
indexed by. Three sites read it; all three are UI (the menu and the B&W
submenu). The pixel-pipeline consumer that *applies* the look is keyed by the
same value and is the next decompilation target.

## 6. Integrity value 0x9B6DDC66

Header word at file `0x20C`. Believed to be an integrity check verified
externally, because the constant appears **nowhere** in the 38 MB image (no
stored literal, no `MOVW`/`MOVT` pair), and it matches **no** standard or
common nonstandard CRC-32 (init/reflect/xor variants swept) and **no** additive
or XOR sum (8/16/32-bit) over any plausible range.

The verification therefore lives in the 16 KB boot ROM — which this project
records as **identical to the X-Pro1's** (`7dc7e332…31d7` at `0x80000000`). The
algorithm is recoverable from that boot ROM, not from the update file, so a
modified image cannot be validated until the boot ROM is analysed. Until then:
SD-side / RAM-side work only, never a reflash.

## 7. Reproduce

`python3 extract.py <FWUP0001.DAT> out/` verifies the SHA-256, writes
`out/xe1_payload.bin` (load at `0x00FBFFA8`), and emits `out/xe1_landmarks.json`
with the addresses above.
