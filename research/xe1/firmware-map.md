# X-E1 2.71 — firmware subsystem map

A first-pass index of the de-obfuscated image (load base `0x00FBFFA8`,
ARMv7-LE), to aim Ghidra on day one. Built from a function-prologue census
(6,350 `STMFD sp!,{…,lr}` entries) cross-referenced against string loads.

Confidence tags: **[xref]** a function provably loads that string via
`MOVW`/`MOVT`; **[near]** the string sits in a packed/compressed resource block
(debug log tables etc.), so the owning function is approximate.

## Film simulation
| Addr | Role | Conf |
|---|---|---|
| `0x01438FE4` | Debug settings-dump screen (draws `FILM SIM.`, `COLOR`, … as text; see sd-boot.md) | [xref] |
| `0x014394D4` | Film-sim value switch inside that screen | [xref] |
| settings `+0x768` | Active film-sim index, −1…7 (settings struct ptr at `0x012854E4`) | [xref] |
| settings `+0x748` | COLOR (saturation) setting | [xref] |

Name table: `0x0143D738`–`0x0143D7A8`. The per-simulation colour/tone tables
are **not yet located** — they live in the image pipeline keyed by the `+0x768`
index, and finding them is the main open Ghidra task.

## Diagnostics / service
| Addr | Role | Conf |
|---|---|---|
| `0x0144AFD4` | "OSD DEBUG MODE SCREEN SELECT" handler | [xref] |
| `0x01431078` | Version dump (`Software Version:`, `Script Version:`) | [xref] |
| `0x01431338` | RTOS task dump (`TASK_No: `) | [xref] |
| `0x01455DA4` | Text-draw helper `(row, col, str)` | [xref] |

## Imaging / files
| Addr | Role | Conf |
|---|---|---|
| `0x01513A48`, `0x01513CA0` | `.RAF` / `.RAW` handling | [xref] |
| `0x0151A518` | `CCD-RAW` path | [xref] |
| `0x0150AC7C` | MP4/QuickTime muxer (`moov` atom) | [xref] |
| `0x01515030` | H.264 / `AVC Coding` | [xref] |
| `~0x0150876C` | EXIF / RIFF / WAVE metadata | [near] |
| `0x015C0574` | DPOF print order | [xref] |
| `0x01667F8C` | SQLite (`SQLite format 3`) — on-camera DB | [xref] |

## USB / card / script
| Item | Where | Conf |
|---|---|---|
| On-card filename table | `~0x0128C800` (`A:\*.*`, `\FPUPDATE`, `AUTO_ACT.SCR`, `DISCVRY.DPS`) | packed table |
| USB state machine | `~0x01347600` (`USB_ERR : E_IDLE` etc., packed) | [near] |

**`AUTO_ACT.SCR` parser — status:** the filename lives in a length-prefixed,
tokenized directory-pattern table walked by the file enumerator, with **no
direct code xref**. Tracing from the enumerator match to the script-command
dispatch needs the decompiler; it is the top non-flashing-entry-point task for
the Ghidra pass.

## Method
`research/xe1/extract.py` produces the payload; the census/x-ref pass is a
prologue scan plus `MOVW`/`MOVT` address reconstruction (no external tools, so
reproducible anywhere). Treat [near] rows as leads, not facts.
