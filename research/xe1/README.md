# X-E1 2.71 research handoff

This directory starts the Fujifilm X-E1 (X-Trans I, EXR Processor Pro) by
documenting a reproducible **static analysis** of the official 2.71 firmware
update. It is a research contribution, not an installable camera modification
and not a completed port. No camera has been modified.

The X-E1 shares the `exrpro` SoC with the X-Pro1, and the project's own data
records the **same 16 KB boot ROM** for both bodies
(`7dc7e332…31d7` at `0x80000000`). Work already further along on the X-Pro1
should therefore transfer closely.

## What is included

- `extract.py` — de-obfuscates a reader-supplied update file into a payload
  image for Ghidra. It verifies the input by SHA-256 first.
- `static-analysis.md` — the container format, the de-obfuscation scheme, the
  verified load base, and located routines/structures.

No DAT, ROM, payload image, memory snapshot or extracted module is included.
The reader supplies the official X-E1 2.71 update locally; `extract.py` checks
it by hash (`2cd3be7c…090a63`, matching `catalog/firmware/xe1/2.71`).

## Findings at a glance

| Item | Result |
| --- | --- |
| CPU / endianness | ARMv7, little-endian |
| Load base | `0x00FBFFA8` (verified: strings resolve to the code using them) |
| Body obfuscation | bitwise NOT of the real image, from file `0x214` |
| Debug settings-dump screen | `0x01438FE4` (not the user menu) |
| Debug/service screen | handler `0x0144AFD4`, renders "OSD DEBUG MODE SCREEN SELECT" |
| Global settings struct | pointer at `0x012854E4`; active film sim at `+0x768` (`+0x748` is COLOR) |
| Header value `0x9B6DDC66` | integrity check, not present in the image → verified in boot ROM |

## Read next

- [sd-boot.md](sd-boot.md) — SD-boot cards the repo already builds for the
  X-E1, the better RAM image for analysis, and corrections to this first pass.

- [static-analysis.md](static-analysis.md) — full notes and reproduction.
- `catalog/bodies/xe1/` and `catalog/firmware/xe1/2.71/` — the body and
  firmware definitions this analysis backs.

## Not yet done

- Locate the per-simulation colour/tone tables (keyed by `settings + 0x768`).
- Decode the `AUTO_ACT.SCR` card-script command set (non-flashing entry point).
- Confirm `dram_bytes` independently (mirrored from the X-Pro1 for now).
- Emulator bring-up (stock-firmware SD boot) and boot-ROM analysis shared with
  the X-Pro1.
