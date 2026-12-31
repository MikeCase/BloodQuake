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
| R7 polish | done — HUD, sound, fx, save/load, console, options, debug overlay, skill/main menu, map change + inventory carry, per-pixel lightmaps/lightstyles, dlights, mip/linear filtering, sky/turb, view roll, mouse menus, screen messages, powerup/damage/bonus/contents tints, entity/pickup lighting, animation + origin interpolation, resolution/window modes. Left: music (CD tracks), demos, multiplayer (stub) |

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

Default with a target is the playable game — it starts at the main menu (New Game → skill):

```bash
./bqengine "$HOME/nvme1/SteamLibrary/steamapps/common/Quake/id1"
```

WASD, mouse look, Shift run, Space jump, LMB fire, 1–8 weapon impulse, F11/Alt+Enter borderless
toggle, Esc pause menu (Resume / Save Game / Load Game / Restart Map / Options / Fullscreen /
Main Menu / Quit), F5 quicksave / F9 quickload (`quicksave.bqs`), `~` console, F3 debug overlay
(compact → full).

Display: Options → Display Mode (Windowed / Borderless / Exclusive fullscreen) and Resolution
(presets 640×480 … 1920×1080); CLI `--width W --height H --window-mode windowed|borderless|exclusive`
(plus `--fullscreen` = borderless, `--window-pos x,y` to pick a monitor); console `resolution 1280x720`,
`windowmode exclusive`. Saved in `bloodquake.cfg`. Borderless runs at the monitor's native resolution;
exclusive snaps to the closest display mode and falls back to borderless if unavailable.
HUD with sbar face, health, armor, ammo and crosshair; SDL audio mixer for sounds and ambient loops;
temp-entity particles/beams; on-screen centerprint/sprint text (pickups, level text); powerup tints
and HUD labels (BIOSUIT/QUAD/INVULN/INVIS/GOD); view roll; mouse-driven menus; main menu + skill +
Options (mouse sensitivity, invert, fullscreen) persisted to `bloodquake.cfg`; map change on exits
carries weapons/ammo/armor/health across levels (SetChangeParms/DecodeLevelParms).

Renderer: per-pixel animated lightmaps (multitexture atlas + 64 lightstyles), dynamic lights
(muzzle flash, explosions, lava/teleport/lightning, EF_BRIGHTLIGHT/DIMLIGHT entities) with
per-vertex coloured tint on alias models/viewmodel plus flashblend halo sprites (`--no-flashblend`
to disable), mipmapped linearly filtered textures, GLQuake sky layers and turbulent liquids; entity
+ pickup lighting from the lightmap at each origin; 10 Hz monster/weapon animation frames
vertex-blended, and 10 Hz entity origins interpolated between snapshots (keyed by edict id, snap >
128 units).

F12 (or PrintScreen, console `screenshot`, `--screenshot-at N`) saves the framebuffer incl. HUD and
menus to `screenshots/bloodquake_<ms>.png` in the engine dir and prints the path.

Console commands: `map <name>`, `restart`, `quit`/`exit`, `fullscreen`, `save`, `load`,
`sensitivity <v>`, `invertmouse`, `clear`, `help`, plus Quake's `god`, `notarget`, `noclip`,
`kill`, `give <item> [n]`, `impulse <n>`.

`--play-input "walk=120,jump=8,fire=20"` / `--frames N` / `--console-cmd "..."` /
`--debug-overlay` / `--fx-demo` / `--window-pos x,y` skip the menu for automated checks.

Networking is a deliberate stub for now: `--listen [port]`, `--connect host[:port]`,
`--net-status` report single-player-only and exit; `engine/net.blood` documents the future
protocol seam. Quake protocol multiplayer comes after Blood stabilizes.

Noclip world viewer (no weapons, no game logic): `bqengine <id1-dir|pak> --freefly [--map e1m1] [--spawn x,y,z,yaw_deg]`.

Known gaps: dlight colour on alias models is a scalar (no per-vertex tint), no `gl_flashblend`
halo sprites for dlights; brush entity/angle/viewmodel positions not interpolated (only alias,
sprite and pickup origins); no music (Quake's soundtrack is CD tracks, not in the pak); no demo
playback; single-player only (networking stub).

## License

GPLv2-or-later. See `LICENSE`. Quake is a trademark of id Software / ZeniMax; this is an
unofficial port.
