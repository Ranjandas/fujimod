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
- `sd_boot_combination: null`. The X-E1's SD-boot button hold is unknown.
  It is a boot-ROM GPIO check, so it cannot be read from the update. The
  green-LED card is the safe way to find it on the camera. Record it in
  `catalog/bodies/xe1/controls.json` under `boot.sd` once confirmed.

Neither card has run on an EXR Pro body yet.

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
