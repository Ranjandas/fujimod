# X-E1 2.71 — SD boot with the existing recovery tooling

The repository already supports the X-E1 more than the first handover knew.
`fujimod-recovery` carries a generated recipe for `xe1-271` (generation
`exrpro`) in `catalog/recovery/recipes.generated.json`, and a green-LED
binding in `catalog/recovery/green-led.generated.json`. Both were generated
upstream; their generator is not in this repository.

## What builds today

```sh
cargo +nightly-2026-10-10 build --locked -p fujimod-recovery --bin fujimod-sd-card
target/debug/fujimod-sd-card list                     # xe1-271: can_build false (recovery only)
target/debug/fujimod-sd-card green-led          xe1-271 FWUP0001.DAT OUT/
target/debug/fujimod-sd-card sd-boot-v1-startup xe1-271 FWUP0001.DAT OUT/
```

The workspace needs the pinned nightly from `mise.toml`; stable 1.97 fails
to borrow-check `fujimod-emulator-exr2-serial`.

| Card | Files | sha256 from the 2.71 update |
| --- | --- | --- |
| Green LED | `ffsys.bin` (512 B), `ffboot.bin` (372 B) | `7661dada…9c88`, `bec0c226…0b96` |
| SD startup | `ffsys.bin`, `ffboot.bin` (860 B), `ffuser.bin` (23,724,032 B) | `7661dada…9c88`, `84950f11…a8ef`, `089e574c…aca7` |

The startup builder also copies `FWUP0001.DAT` to the card. The recovery
README says startup never reads it, so the hardware test leaves it off; the
camera then has no update to start.

`list` reports two gaps for `xe1-271` (the X-Pro1 3.82 has the same two):

- `version-independent stock updater acceptance`. This only blocks the
  *recovery* card, which reflashes the camera through the stock updater. It
  does not affect the green-LED or startup cards, and this port never
  flashes.
- `sd_boot_combination: null` in the generated recipe. The combination is
  now confirmed on the owner's X-E1 (2026-12-11): **hold the command dial's
  centre press + Fn while switching on**, no USB. It is recorded in
  `catalog/bodies/xe1/controls.json` under `boot.sd`. The recipe is generated
  upstream from that file and was not regenerated here.

## Hardware results (owner's X-E1, 2026-12-11)

- The card must be **FAT32**. The camera formats 64 GB SDXC cards as exFAT,
  which the ROM ignores. Reformat with `diskutil eraseDisk FAT32 NAME
  MBRFormat /dev/diskN`, and copy with `COPYFILE_DISABLE=1` so macOS adds no
  `._` sidecar files.
- These holds did **not** start from the card: shutter + Fn (the X-S1's),
  shutter + UP (the X-Pro1 service manual's BOOT mode, without USB), and a
  dozen Fn / AE-L pairs.
- Command dial press + Fn with the green-LED card: steady green lamp. The SD
  boot works.
- Command dial press + Fn with the three-file startup card: green lamp, dark
  screen. Lamp-signal diagnostic cards (lamp: GPIO `0xFFF893C0`, `0x50001`
  green, `0x50004` red) showed the stage loader faulted on its first push:
  its stack top `0xFFF01FF8` is past the 4 KiB system SRAM at `0xFFF00000`.
- With the stack top at `0xFFF00FF8` the stock 2.71 firmware **starts from the
  card**: screen on after about 65 s, photos and playback work. The builder
  now relocates the stack (`crates/recovery/src/exr.rs`).
- The early CPU runs a two-instruction delay loop at about 8 million passes a
  second. The loader's bitwise CRC over 23.7 MB took about 50 of the 65 s
  (no check: about 15 s). The builder now uses a word checksum: **15–17 s**
  to the screen. Build the card with
  `fujimod-sd-card sd-boot-v1-startup xe1-271 FWUP0001.DAT OUT/` and copy
  only `ffsys.bin`, `ffboot.bin`, `ffuser.bin`.

## Use `ffuser.bin` for static analysis

`ffuser.bin` is the stock RAM image laid out from address 0, assembled from
the recipe's checked plan: loader at 0, a section table at `0x770000`, and
sections at their load addresses, including the `method4`-compressed ones
decoded. Load it in Ghidra as raw ARMv7-LE at base `0`.

`extract.py`'s payload (the whole DAT body NOTed, at `0x00FBFFA8`) agrees
with it only on the main program section (662 of 1,760 4 KiB pages). Addresses
found there still hold, but compressed sections and data are wrong in it.
For example `AUTO_ACT` is at `0xF4C379` in the RAM image, not `0x128C874`.

## Corrections to the first pass

The routine at `0x01438FE4` is a debug **settings dump** screen, not the
film-simulation menu. It draws each setting as `LABEL : VALUE` text through
the text helper `0x01455DA4`, with the settings struct at `*0x012854E4`:

| Offset | Setting | Values drawn |
| --- | --- | --- |
| `+0x748` | COLOR | STD, HIGH, BIT HIGH, BIT LOW, LOW |
| `+0x768` | FILM SIM. | index −1…7 → PROVIA, ASTIA, Velvia, PRO Neg. Std/Hi, MONOCHROME(+R/+Ye/+G), SEPIA |
| `+0x784` | HIGHLIGHT TONE | … |

So the active film simulation is at `settings + 0x768`, and `+0x748` is the
colour (saturation) setting. The ASCII names at `0x0143D738` are debug-screen
text; the user menu draws from the font and message banks. Renaming them
would not change the menu.

## RAM modifications

`sd-boot-v1-startup --ram-overlay FILE` works for EXR Pro: it adds regions in
zero gaps of the RAM plan and makes checked word edits before the loader's
length and CRC are computed. That is the route to RAM-only mods (film looks
etc.) once the startup card is proven on the camera.

## First RAM modification (2026-12-11)

`overlays/software-tag.json` makes four checked word edits: the two
`"Digital Camera "` strings at `0x0151AAB4` (copied by `0x0151A9E4`, 15
bytes) and `0x01611A08` become `"FujiMod Camera "`.

```sh
fujimod-sd-card sd-boot-v1-startup xe1-271 FWUP0001.DAT OUT/ \
  --ram-overlay research/xe1/overlays/software-tag.json
```

On the owner's X-E1, a JPEG taken after booting that card read
`[IFD0] Software: FujiMod Camera X-E1 Ver2.71` (`exiftool -a -G1`), and EXIF
FileSource still read `Digital Camera`. A modified RAM image runs on the
camera.
