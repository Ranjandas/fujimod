# X-E1 → FujiMod — handover for Claude Code

You are continuing an effort to add **Fujifilm X-E1** support to FujiMod
(`justjake/fujimod`). This note is self-contained; read it, then `research/xe1/`.

## Goal & hard rules
- Add the X-E1 (X-Trans I, `exrpro` SoC) to FujiMod, working up to SD-card /
  RAM-side mods (film effects etc.). **Never flash modified firmware** — there is
  no recovery for a bricked X-E1 and the update checksum can't be forged yet
  (see below). SD-boot / RAM only.
- **Do not open a PR upstream until the work is validated on the owner's real
  X-E1.** All work stays on the fork branch until then.
- Owner: GitHub `Ranjandas`. Fork: `Ranjandas/fujimod`. Branch:
  `xe1-static-analysis` (2 commits, pushed). Upstream: `justjake/fujimod`, base `main`.

## What's already done (on the branch)
- `catalog/bodies/xe1/body.json` — body def (`exrpro`, 256 MB DRAM mirrored from
  X-Pro1 — **confirm independently**, SD slot). `controls.json` pre-existed.
- `catalog/firmware/xe1/2.71/firmware.json` — update + boot-ROM hashes, matching
  the generated firmware-versions index.
- `research/xe1/` — `README.md`, `static-analysis.md`, `firmware-map.md`,
  `extract.py`.

## Key firmware facts (verified, read-only)
- Update: `FWUP0001.DAT`, **38,274,220 bytes**, sha256
  `2cd3be7c65a3c269a1be230180d6da9634c37755389963705c35ae1081090a63`
  (== project's recorded `xe1-271` hash). Internal version 3.63.
- CPU ARMv7-LE. **Body is a bitwise NOT of the real image, from file `0x214`**
  (four header words at `0x204`–`0x213` are plaintext).
- **Load base `0x00FBFFA8`** (Ghidra: `ARM:LE:32:v7`). Verified.
- Anchors: film-sim menu `0x01438FE4` / label builder `0x01439520`; global
  settings-struct pointer `0x012854E4` with **active film sim at `+0x748`**;
  debug/service screen `0x0144AFD4`; text-draw helper `0x01455DA4`; version dump
  `0x01431078`; RTOS task dump `0x01431338`. Full list in `firmware-map.md`.
- Header `0x9B6DDC66` (file `0x20C`) is an integrity check **absent from the
  image** (no literal, no MOVW/MOVT, not any CRC-32 or sum tried). It is verified
  in the **16 KB boot ROM**, which the project records as **byte-identical to the
  X-Pro1's** (`7dc7e332…31d7` @ `0x80000000`). → Recover the algorithm from the
  boot ROM (X-Pro1 work may already have it), not from the DAT.

## Reproduce the payload (no repo bytes — owner supplies the DAT)
```sh
python3 research/xe1/extract.py /path/to/FWUP0001.DAT out/
# verifies sha256, writes out/xe1_payload.bin (load at 0x00FBFFA8) + landmarks
```
The DAT / payload / ROM are **never committed** (repo house rule — reader supplies
locally, hash-checked).

## Environment status (owner's Mac: ~/workspace/github/fujimod)
- Dev env **builds and runs**: `mise` toolchain, `pnpm install --frozen-lockfile`,
  `pnpm --filter fujimod run setup:tooling` (downloads matching wasm-bindgen),
  **`git lfs pull`** (scenes/profiles are LFS — required), then from `apps/web`:
  `pnpm run dev` → Vite on `127.0.0.1:5173`.
- The **browser** emulator ("Launch Fujimod") 404s — it needs prebuilt emulator
  **runtime artifacts** not served by a plain `dev`. Don't chase this.
- Use the **native `fujimod-emulator`** CLI instead (scriptable; README §emulator).
  Start with `--no-default-features` (Unicorn backend, lighter). The native JIT
  needs recursive git submodules + CMake/Ninja/Boost.

## Next tasks (priority order)
1. Build `fujimod-emulator`; **boot X-Pro1 stock firmware** to prove the engine
   runs on `exrpro`; then point it at the X-E1 image. This is the real milestone.
2. Ghidra on `xe1_payload.bin`: chase the **per-film colour tables** from
   `0x01438FE4` / the `+0x748` index (not yet located), and the **`AUTO_ACT.SCR`
   parser** (reachable only via the tokenized on-card filename table ~`0x0128C800`).
3. Confirm `dram_bytes`, wire X-E1 into the emulator config, regenerate the
   `*.generated.json` catalog indexes with the repo's generators (`mise`).
4. Only after validation **on the real camera** → open the upstream PR.

## Repo conventions (AGENTS.md)
- Topic branch, PR to `main`; never commit to `main`. Commit via
  `mise run commit -- -m "…" PATHS`; push after each commit.
- No JS source files; TypeScript only. No binary >128 B in JSON (reference a file).
- `*.generated.*` files are generated — never hand-edit; change inputs + regenerate.
- LFS: `*.glb`, `*.raf.zst`, `crates/emulator/profiles/*.tar.zst`.
- Use the commit/PR attribution trailer your own session is told to use.
