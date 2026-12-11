# X-E1 settings probe

A RAM-only overlay for the 2.71 SD startup card that writes, into each
photo's EXIF **Software** field, which 32-bit words of chosen firmware objects
changed since the previous photo. It finds settings that the debug screen
does not show (WB shift, Kelvin, NR) from the real camera.

```
python3 research/xe1/probe/build.py STOCK_FFUSER_BIN OUT_DIR
fujimod-sd-card sd-boot-v1-startup xe1-271 FWUP0001.DAT CARD --ram-overlay OUT_DIR/overlay.json
```

`STOCK_FFUSER_BIN` is the `ffuser.bin` of an unmodified 2.71 startup card;
it supplies the stock word each edit checks. The overlay is generated, not
committed. Needs clang, ld.lld and llvm-objcopy.

## What it changes

- `0x1438FE4..0x143D600`, the debug settings screen, which only the factory
  debug menu tables reference, holds the probe code (`probe.c`), its
  configuration right after the code (regions to watch, words to read or
  write), its bitmaps at `0x1439C00` and `0x1439DB0`, its snapshot at
  `0x1439F60` (`0x3400` bytes) and its queue at `0x143D360`.
- In the metadata setup `0x151A9E4` (it builds Make, Model and Software into
  `0x1202C38`, which IFD0 reads), the run-once branch at `0x151AA00` becomes a
  no-op, and `0x151AA30` calls the probe with the Software buffer
  (44 bytes) instead of copying "Digital Camera ".

## Reading the output

`<call>/<caller> <entries> [+n][!]`, where an entry is
`<region><offset>:<old>><new>` in hex (`-` for small negative values), the
offset counts from the watched object, `+n` counts queued changes for later
photos and `!` means the 64-entry queue overflowed. `R<r>@<addr>` gives a
region's object address when first seen. A word that changes twice is noise
and is never reported, so change each setting once per start.

The setup runs about 8 times per photo (card 13 showed calls 5, 13, 21, …
on consecutive photos: 4 calls at startup, then 8 per photo, and the photo
keeps the first). So the probe compares only on calls from the caller of call
`gate_call` (5), and the other calls copy the last report.
