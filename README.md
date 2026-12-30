# BloodQuake

Quake 1 engine transliterated to [Blood](https://github.com/anomalyco/blood) from id Software's
GPL WinQuake source. Engine code only. No game data is shipped or downloaded — point it at your
own Quake install (e.g. `$HOME/nvme1/SteamLibrary/steamapps/common/Quake`).

## Layout

| Path | What |
|---|---|
| `pilot/` | `q1fs` lib: PAK/FS, BSP + hulls, WAD/MDL/SPR, palette, world/submodel batches, ModelStore, collision + player move primitives |
| `qc/` | `q1qc` lib: QuakeC VM (`progs.dat` loader, interpreter, builtins, `HostOps` host boundary) |
| `game/` | `bqgame` lib: server (spawn, entities, physics, touch/think, `Game.step`, snapshot) |
| `engine/` | `bqengine` binary: SDL2 + OpenGL window, input, world/entity/viewmodel renderer, `--play` loop |

## Running-port plan (native SDL2 + OpenGL)

First light = a native Blood window showing a textured, lightmapped Quake world, flew through
with WASD + mouse from `e1m1.bsp` in the user's PAK0.

| Milestone | What |
|---|---|
| R0 smoke | done — `bqengine` opens SDL2+GL 4.6 window, presents frames |
| R1 BSP loader | done — `bsp.blood`: BSP29 + miptex + palette (`e1m1`: 5516 faces, 81 textures) |
| R2 world geometry | done — `world.blood`: e1m1 → 81 textures, 68 batches, 15,670 tris, per-vertex lightmap colour |
| R3 renderer + camera | done — `bqengine <id1-dir>` renders e1m1, free-fly camera (WASD, mouse, Space/Ctrl, Shift, Esc) |
| R4 models | done — MDL/sprite/submodel rendering via ModelStore + snapshot |
| R5 game | done — QuakeC VM, spawn, entity physics, touch/think, movers, monsters step |
| R6 player | done — input, movement, jump, weapons fire, triggers/doors; `--play` |
| R7 polish | todo — HUD, sound, entity-vs-entity hit/aim, pickup boxes, map change, interpolation |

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

Free-fly world viewer: `bqengine <id1-dir|pak> [--map e1m1] [--spawn x,y,z,yaw_deg] [--frames N] [--novsync]`
— WASD, mouse look, Space/Ctrl up/down, Shift fast, Esc quits.

Playable: `bqengine <id1-dir|pak> --play [--map e1m1] [--play-input "walk=120,jump=8,fire=20"]`
— WASD, mouse look, Shift run, Space jump, LMB fire, 1–8 weapon impulse, Esc quits. Scripted
`--play-input` phases are for automated checks.

Known gaps in play mode: no HUD/crosshair/sound; entities don't hit entities (hitscan and monster
damage need bbox clipping), so monsters walk around but can't hurt you and you can't hurt them;
`maps/b_*.bsp` pickup boxes are placeholders (invisible); no map change, save/load, weapon bob/idle
or entity interpolation; triggers are invisible (modelindex 0) as in Quake.

## License

GPLv2-or-later. See `LICENSE`. Quake is a trademark of id Software / ZeniMax; this is an
unofficial port.
