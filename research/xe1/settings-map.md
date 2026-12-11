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
