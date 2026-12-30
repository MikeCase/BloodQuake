# BloodQuake

Quake 1 engine transliterated to [Blood](https://github.com/anomalyco/blood) from id Software's
GPL WinQuake source. Engine code only. No game data is shipped or downloaded — point it at your
own Quake install (e.g. `$HOME/nvme1/SteamLibrary/steamapps/common/Quake`).

## Layout

| Path | What |
|---|---|
| `pilot/` | M0–M4 pilot: CRC, WAD2 loader, PAK filesystem, hunk arena, shims; `q1fs` lib + CLI demo |
| `engine/` | Native SDL2 + OpenGL binary (`bqengine`) — the running port |

## Running-port plan (native SDL2 + OpenGL)

First light = a native Blood window showing a textured, lightmapped Quake world, flew through
with WASD + mouse from `e1m1.bsp` in the user's PAK0.

| Milestone | What |
|---|---|
| R0 smoke | done — `bqengine` opens SDL2+GL 4.6 window, presents frames |
| R1 BSP loader | done — `bsp.blood`: BSP29 + miptex + palette (`e1m1`: 5516 faces, 81 textures) |
| R2 world geometry | done — `world.blood`: e1m1 → 81 textures, 68 batches, 15,670 tris, per-vertex lightmap colour |
| R3 renderer + camera | done — `bqengine <id1-dir>` renders e1m1, free-fly camera (WASD, mouse, Space/Ctrl, Shift, Esc) |
| R4 models | MDL alias/sprite loader + renderer |
| R5 game | QuakeC VM (`progs.dat`), server physics/edicts |
| R6 player | input, movement, collision, weapons, triggers |
| R7 polish | sound, console/menus, save/load |

## Pilot scope

Source slice from `id-Software/Quake` (WinQuake): `crc.c` (80), `wad.c` (158), FS/PAK subset of
`common.c` (~750–870), hunk-only subset of `zone.c` (~250), plus ~100–150 Blood shims.

| Milestone | Status |
|---|---|
| M0 scaffold | done |
| M1 crc | done |
| M2 wad in memory | done |
| M3 fs + pak | done |
| M4 wire + report | done |

Findings and metrics: `PILOT-REPORT.md`. Playable-game architecture: `PLAN-R5.md`.

## Run it

```bash
export PATH="$HOME/.blood/bin:$PATH"
cd engine
blood build
./bqengine "$HOME/nvme1/SteamLibrary/steamapps/common/Quake/id1"
```

`bqengine <id1-dir|pak> [--map e1m1] [--spawn x,y,z,yaw_deg] [--frames N] [--novsync]`
— free-fly camera: WASD, mouse look, Space/Ctrl up/down, Shift fast, Esc quits. Only the BSP
world is drawn (no entities, models, collision, sound, or game logic yet).

## License

GPLv2-or-later. See `LICENSE`. Quake is a trademark of id Software / ZeniMax; this is an
unofficial port.
