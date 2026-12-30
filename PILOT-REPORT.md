# Pilot report — Quake 1 qcommon + PAK/WAD in Blood

M0–M4 are done: the in-memory CRC, WAD2 loader, PAK filesystem, hunk arena, sys shims, and the
`w_load_wad_file` wire-up are transliterated from id's GPL WinQuake source (blood 0.0.23).

## What works

- 51 tests, all green; `blood check` and `blood lint` clean.
- Real data, end-to-end: `id1/PAK0.PAK` → 339 files, dir CRC 32981 (`PAK0_CRC`) → `gfx.wad`
  (112,828 bytes) → `Wad.parse` → 163 lumps, `sbar` 320×24, `backtile` 64×64, `num_0` 24×24.
- `w_load_wad_file(mut fs, filename)` = `Fs.load_hunk_file` → `Wad.parse`, with the C `Sys_Error`
  cases surfaced as `WadError`/`FsError`/`HunkError`/`IoError` in one `fails` row.

## LOC

| Milestone | Raw C slice | Blood impl |
|---|---:|---:|
| M1 crc (`crc.c` + `.h`) | 104 | 85 |
| M2 wad (`wad.c` + `.h`) | 233 | 268 |
| M3 fs + hunk + sys | ~950 | 980 (`fs` 663, `hunk` 212, `sys` 105) |
| **Total** | **~1,287** | **1,333** (+6 scaffold) |

Tests add 1,278 lines (roughly 1:1 with implementation). Overall implementation ratio ~1.04×.

## Iterations

M0: 1 round, clean. M1: 2. M2: 3. M3: 5–6. M4: 2. The hardest milestone was the FS slice — almost
all the friction was language rules, not the algorithm.

## Friction, grouped

- **Shared namespace across test files.** All `.blood` files, tests included, share `q1fs`. A
  `priv fn crc_bytes` in `crc_tests.blood` silently satisfied a broken call in `fs.blood` during
  `blood check`/`blood test`; only `blood run` (which excludes tests) caught it as `unbound_name`.
- **Effects and errors.** `needs` must come before `fails` and propagates through every helper.
  `?` on an `Option`-returning fallible call leaves `Option<T>`; you match it. C's `Sys_Error` / NULL
  become `fails` rows, enums and `Option`.
- **Ownership.** No `let mut`; free functions need `mut` params for hunk mutation (dot receivers are
  automatic); non-Copy enums in `Vec` are handled via index-based path entries; `str` slices already
  return `str`.
- **Byte model.** No raw pointers / `char*`: explicit LE helpers on `[u8]`, `std.bytes.Bytes` for
  builders, `str` cannot hold binary. `type` is a keyword → `lump_type`.
- **Tooling.** `@budget` only on private wrappers, not `test`. MemFs needs `make_dir_all`. Repo
  state lives in `~/.cache/blood`, not a `.blood/` store in the tree.
- **Real-world data quirk.** Steam's Linux Quake ships uppercase `id1/PAK0.PAK`; the C code probes
  lowercase `pak%i.pak`, so `add_game_dir` loads 0 packs on a case-sensitive FS. Explicit pack
  loading works.

## Deviations from faithful transliteration

- Pointers/globals → owned structs (`Fs`, `Pack`, `Wad`), offset arena for the hunk, whole-file
  `SysFile` with in-memory seek (no OS fd or streaming).
- Added bounds checks and error types for every C `Sys_Error` path; fixed `W_GetLumpNum`'s
  off-by-one; pak entry names clamped at 56 bytes.
- Skipped: `MSG_*`/`SZ_*`, `COM_Parse`, write/copy/cachedir, `COM_CheckRegistered`, zone allocator
  and cache LRU, `-safe`/`-rogue`/`-hipnotic`, full `COM_InitFilesystem`.

## Throughput estimate for the rest of WinQuake (~98k C lines)

Pilot is ~1.3% of the engine and picked the most mechanical slice. Rough split:

- **Mechanical transliteration, ~40–45%:** model/BSP/sprite parsers, cvar/cmd tables, COM_Parse,
  MSG/SZ encoders, QuakeC opcode tables, math helpers — ~1.0–1.3× Blood LOC.
- **Mechanical intent, redesign required, ~30–35%:** server/world physics, client movement/prediction,
  QuakeC VM memory/strings, networking, console/menu — ~1.3–2.0× LOC and most of the integration
  debugging.
- **Rewrite or drop, ~20–25%:** software renderer asm/span internals, GL/GLX/windowing/input, audio/CD
  backends, DOS/Windows/3dfx code, OS shims — needs Blood-native backends, not transliteration.

Expected total ~120k–160k Blood lines. Cost centers, descending: renderer + GL/platform video;
client/server gameplay + world physics; QuakeC VM; model/BSP/miptex loaders; platform/audio/net
services; glue. Roughly **100–150× the pilot's effort** for a complete engine, with the renderer and
gameplay integration gates dominating — not the file-format parsers.
