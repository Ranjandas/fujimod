# X-E1 2.71 — settings map (first pass)

From the debug settings-dump screen at `0x01438FE4`, which draws each
setting as `LABEL : VALUE` via the text helper `0x01455DA4(row, col, str)`
and reads it from the structure at `0x012854E4` (used directly, not
dereferenced). Offsets are into that structure. Value meanings are the
order of the labels the screen draws for each value; check them on the
camera before relying on them.

| Offset | Setting | Values drawn |
| --- | --- | --- |
| `+0x6E4`, `+0x3C8` (byte) | D-RANGE (100 / 200 / 400) | read before the label; to confirm |
| `+0x748` | COLOR | STD, HIGH, BIT HIGH, BIT LOW, LOW |
| `+0x784` | HIGHLIGHT TONE | HARD, MEDIUM HARD, STD, MEDIUM SOFT, SOFT |
| `+0x788` | SHADOW TONE | HARD, MEDIUM HARD, STD, MEDIUM SOFT, SOFT |
| `+0x764` | SHARPNESS | HARD, MEDIUM HARD, STD, MEDIUM SOFT, SOFT |
| `+0x768` | FILM SIM. | PROVIA, ASTIA, Velvia, PRO Neg. Std, PRO Neg. Hi, MONOCHROME(+R/+Ye/+G), SEPIA |
| `+0x760` | WHITE BALANCE | AUTO, CUSTOM, FINE, SHADE, FLUORESCENT-1/2/3, INCANDESCENT, UNDERWATER |
| `+0x78C` | COLOR SPACE | sRGB, AdobeRGB |
| `+0x790` | METERING | AVERAGE, SPOT, PATTERN |
| `+0x75E` (byte), `+0x7CC` | FLASH MODE | … |

Not on this screen: noise reduction, WB shift. Whether this structure is the
persisted menu state or a capture-time copy is not known yet; plain
immediate-offset stores to `+0x768` occur at 23 sites, most in an unrelated
object at `0x0092A700` (a table of handlers), so writers must be found
through the menu handlers, not by offset alone.

## Where the debug screen's values come from (2026-12-11)

The `0x012854E4` structure is a debug-menu copy, not the live settings.
Nothing in the firmware stores to its `+0x6E4..+0xAC0` fields directly:
`0x01425F00` copies them (`0x3DC` bytes) from a message slot
(`0x0129FD14 + n * 0x96C + 0x590`), and the message payload is built by
`0x00F76BAC`, which reads each field from the object whose address is in the
global `0x009D0244` (registered at startup by `0x0079FC24` from a table at
`0x00A7707C`, together with about 15 sibling objects such as `0x009D01D8`).
So the live object, called `SRC` here, holds:

| `SRC` offset | Debug offset | Setting |
| --- | --- | --- |
| `+0x004` | `+0x6E4` | D-RANGE? |
| `+0x0DC` (0x18 bytes copied) | `+0x768` | FILM SIM. |
| `+0x110` | `+0x764` | SHARPNESS |
| `+0x120` | `+0x760` | WHITE BALANCE |
| `+0x0C8` | `+0x784` | HIGHLIGHT TONE |
| `+0x194` | `+0x748` | COLOR |
| `+0x1A4` | `+0x788` | SHADOW TONE |
| `+0x214` | `+0x78C` | COLOR SPACE |
| `+0x218` | `+0x790` | METERING |

`SRC` looks like a table of 32-bit parameters (offset / 4 = parameter
number). WB shift, Kelvin and NR are not on the debug screen; the settings
probe (`research/xe1/probe/`) reports which words of `SRC` (`0x600` bytes)
and of `*0x009D01D8 + 0x3000..0x6000` change between photos, to find them on
the camera.

## Probe results (card 14, 2026-12-11)

Setting WB shift B from 0 to -2 (WB AUTO) changed `SRC+0xE8` and
`SRC+0xF0` from 0 to -2 (inside the 0x18-byte block at `+0xDC` that the
debug screen copies as "film sim"). Setting shift R +3 showed no change in
`SRC`. The only other `SRC` change was `+0x150` 0 → 0x118. Changing High
ISO NR (from -1) changed `*0x9D01D8 + 0x36C4` from 1 to 2. Switching WB to
Kelvin 6300K showed nothing in `SRC` (so `+0x120` may not be WB mode).
Card 15 (`build.py --watch`) reads these words directly per photo.

## Card 15 readout (2026-12-11), confirmed on the camera

| `SRC` (`*0x9D0244`) offset | Setting | Values seen |
| --- | --- | --- |
| `+0xDC`, `+0xE4`, `+0xEC` | WB shift R (three copies) | 0, 3 (signed) |
| `+0xE0`, `+0xE8`, `+0xF0` | WB shift B (three copies) | 0, -2 (signed) |
| `+0x128` | film simulation | 1 (PROVIA), 3 (Velvia) |

Switching WB to Kelvin, or changing the Kelvin value or Fine, showed both
shifts at 0 (they appear to be the current WB mode's shift) and changed none of
`+0x120`, `+0x124`, `+0x150` or `*0x9D01D8+0x36C4`. So `+0x120` is not the WB
mode, and NR is not at `*0x9D01D8+0x36C4`. Card 16 (`build.py --wide`) diffs
14 sibling objects to find WB mode, Kelvin and NR.

## Card 16 wide probe (2026-12-11)

Object 1 (`*0x9D01D8`, `+0..0x400`) fills like a log and is noise. Single
changes that line up with the user's steps:

| Step | Word | Change |
| --- | --- | --- |
| WB AUTO → Kelvin 10000K | `*0x9D01E0 + 0x3AC` | 0 → 0x000A0000 |
| WB AUTO → Kelvin 10000K | `*0x9D01E8 + 0x18C` | 0x04042109 → 0x04842109 |
| High ISO NR -1 → 0 | `*0x9D01E8 + 0x154` | 0x29090909 → 0x49090909 |
| Kelvin 10000K → 6300K | `*0x9D01E8 + 0x15C` | 0x09298900 → 0x09298906 (6300 is 7th from 10000 in the K list) |
| WB Kelvin → Fine | `*0x9D01E0 + 0x3B0` | 0x001E0000 → 0x00180000 |

Card 17 (`--watch`) reads these per photo across a matrix of NR, WB and K.

## Card 17 readout: decoded (2026-12-11)

| Setting | Word | Encoding |
| --- | --- | --- |
| High ISO NR | `*0x9D01E8 + 0x154`, bits 29..31 | NR + 2 (-2 → 0x09090909, -1 → 0x29…, 0 → 0x49…, +1 → 0x69…, +2 → 0x89…) |
| WB mode | `*0x9D01E0 + 0x3AC`, bits 16..23 | AUTO 0, Fine 1, Shade 2, Fluorescent-1 3, Incandescent 6, Custom 8, Kelvin 0xA (FL2/FL3 likely 4/5) |
| Kelvin | `*0x9D01E8 + 0x15C`, bits 0..7 | index from 10000K: 10000 → 0, 6300 → 6, 2500 → 0x1E |
| Kelvin (mirror) | `*0x9D01E0 + 0x3B0`, bits 16..23 | 0x1E minus the index above |

The Kelvin list has 31 steps from 10000K to 2500K; the exact values per
index are still to be listed. Card 18 (`--watch --apply`) writes Velvia,
WB shift R +3 / B -2 and NR +2 on the first photo to see whether the camera
uses values written to these objects.

## Card 18: writing the copies does nothing (2026-12-11)

Writing Velvia, WB shift and NR into `SRC` and `*0x9D01E8` on the first
photo left them there (EXIF Software read them back) but the photos kept the
real settings (MakerNote FilmMode Provia, WB fine tune 0/0, NR -2), and
opening the Q menu rewrote the objects. These objects are published copies.

## The settings database

- `0x9D01E8` → `0x9C5764`, an array of `0x12A`-byte bit-packed records;
  `0x9D01E0` → `0x9C587E` (= `+0x11A`).
- Getter `0x78F824(id 1..0x1F7, record, custom_flag, slot)`; setter
  `0x7934E8(id, value, custom_flag, slot)`, both a jump table on `id`.
  With `custom_flag` = 1 they use the factory-default C1–C7 table at
  `0x861318` (7 slots × 7 packed bytes, `00 0F 40 00 A9 51 00`; card 19
  confirmed it never changes). With `custom_flag` = 0 they use the live slots
  at `0x9C5764 + record * 0x12A + 0xE8 + slot * 7` (record 1: C1 =
  `0x9C5976`), read by card 20.
- `0x79A630` resets C1–C7 with ids 0x103 0xF8 0xFC 0xFE 0x100 0x43 0x3D
  0x130 0x131 0x48 0x49 0x4A 0x4B 0x39. Their byte/bit positions:

| id | byte | bits | default |
| --- | --- | --- | --- |
| 0x131 | 0 | 0..4 | 0 |
| 0x48 | 0 | 5..7 | 0 |
| 0xFC | 1 | 0..4 | 15 |
| 0x49 | 1 | 5..7 | 0 |
| 0x103 | 2 | 0..4 | 0 |
| 0x4B | 2 | 5..7 | 2 |
| 0x130 | 3 | 0..3 | 0 |
| 0x3D | 3 | 4..7 | 0 |
| 0x100 | 4 | 0..3 | 9 |
| 0x39 | 4 | 4..6 | 2 |
| 0xF8 | 4 | 7 | 1 |
| 0xFE | 5 | low bits | 1 |
| 0x4A | 5 | 3..5 | 2 |
| 0x43 | 5 | 6..7 | 1 |

- Records 1 and 4 hold the bytes seen on the camera: High ISO NR is bits
  5..7 of record 1 `+0x2D`; the Kelvin index is record 1 `+0x32`; the WB mode
  is record 4 `+0x20` (getter id 0x5E). Card 19 reads C1/C2 while the owner
  edits C1, to name each id.
