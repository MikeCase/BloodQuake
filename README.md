# BloodQuake

**Quake 1, rewritten in [Blood](https://github.com/anomalyco/blood).**

BloodQuake is a single-player Quake port: id Software's GPL WinQuake/GLQuake engine transliterated
into the Blood programming language, with a native SDL2 + OpenGL front end. It runs the real
retail game — your own `id1` data (`progs.dat`, BSP maps, MDLs, sprites, WADs, sounds, palette) —
through a real QuakeC VM, server physics, and a GLQuake-parity renderer. No Quake assets are
included or downloaded; you point it at a copy of the game you own.

![e1m1 gameplay](docs/screenshots/walk-jump-fire.jpg)

| | |
|---|---|
| ![HUD and pickups](docs/screenshots/hud.png) | ![Main menu](docs/screenshots/main-menu.png) |
| HUD, crosshair, shotgun viewmodel | Main menu, skill select, Options |
| ![Lighting parity](docs/screenshots/spawn-e1m1.jpg) | ![Sky](docs/screenshots/sky.jpg) |
| Per-pixel lightmaps, entity lighting, HUD | GLQuake two-layer scrolling sky |
| ![Dlights](docs/screenshots/dlight-muzzle.jpg) | ![Alias tint](docs/screenshots/dlight-alias.jpg) |
| Muzzle-flash dlight + flashblend halo | Coloured dlight tint on models |
| ![Particles](docs/screenshots/fx-particles.jpg) | ![Turbulent water](docs/screenshots/water-turb.jpg) |
| Temp-entity particles and lightning | Turbulent liquids |
| ![Biosuit tint](docs/screenshots/tint-biosuit.jpg) | ![Damage tint](docs/screenshots/tint-damage.jpg) |
| Biosuit tint + HUD status label | Damage screen shift |
| ![Messages](docs/screenshots/messages.jpg) | ![Options](docs/screenshots/options.png) |
| Centerprint / pickup text | Display mode, resolution, sensitivity |
| ![Debug overlay](docs/screenshots/debug-overlay.png) | ![Console](docs/screenshots/console.png) |
| F3 debug overlay | `~` console |

## What's here

| Package | Role |
|---|---|
| `q1fs/` (`q1fs`) | Data + geometry library: PAK/FS, BSP29 + hulls, WAD/MDL/SPR, palette, world/submodel batches, lightmaps + mips, sky/turb classification, `ModelStore` incl. standalone BSP pickup models, collision + player-move primitives, `R_LightPoint` sampling |
| `qc/` (`q1qc`) | QuakeC VM: `progs.dat` loader, all 66 opcodes, edict/global arenas, builtin table, `HostOps` trait host boundary (callbacks receive `mut Vm`, re-entrant `execute`) |
| `game/` (`bqgame`) | Server: entity spawn from BSP entities, `SV_ClientThink`/`SV_Physics`, touch/think/pusher/toss/step, entity AABB clipping + hitscan/damage, movers, save/load, changelevel parms, snapshot, console commands |
| `engine/` (`bqengine`) | SDL2 + OpenGL binary: input, world/brush/alias/sprite/viewmodel renderer, per-pixel lightmaps + 64 lightstyles, dlights + occlusion + flashblend, anisotropic filtering, sqrt-free fixed-function GL, HUD, messages, menus, console, debug overlay, F12 screenshots, audio mixer |

About 41k lines of Blood (including tests) across 231 tests; `blood check` and `blood lint` are clean.

## Build and run

Requirements: Linux x86-64-v3 (glibc), Clang 16+, the Blood compiler (`~/.blood/bin/blood`;
verified on 0.0.23 through 0.0.30),
SDL2 and OpenGL 1.3+ (Mesa or NVIDIA), and your own Quake data (Steam `Quake/id1`, GOG, or retail).

```bash
export PATH="$HOME/.blood/bin:$PATH"
cd engine
blood build
./bqengine /path/to/Quake/id1
```

It starts at the main menu → **New Game** → pick a skill → e1m1. `--fullscreen`, `--width`,
`--height`, `--window-mode windowed|borderless|exclusive`, and `--window-pos x,y` (pick a monitor)
are available; the display settings, sensitivity and invert live in `bloodquake.cfg`.

### Controls

| Input | Action |
|---|---|
| WASD / mouse | Move / look |
| Shift | Run |
| Space | Jump |
| LMB | Fire / use |
| 1–8 | Weapon impulse |
| F5 / F9 | Quicksave / quickload (`quicksave.bqs`) |
| F11 / Alt+Enter | Windowed ↔ borderless fullscreen |
| F12 / PrintScreen | Save `screenshots/bloodquake_<ms>.png` |
| F3 | Debug overlay: off → compact → full (FPS, frame-time split, position, counts, audio/FX, GL errors) |
| `~` | Console — `help`, `map <name>`, `restart`, `quit`, `resolution 1280x720`, `windowmode exclusive`, `god`, `notarget`, `noclip`, `kill`, `give <item> [n]`, `impulse <n>`, `sensitivity`, `invertmouse`, `save`, `load`, `screenshot` |
| Esc | Pause menu: Resume, Save Game, Load Game, Restart Map, Options, Fullscreen, Main Menu, Quit |

`--play-input "walk=N,jump=N,fire=N,strafe=N"`, `--console-cmd "..."`, `--screenshot-at N`,
`--fx-demo`, `--debug-dlight`, `--debug-flashes`, `--debug-powerups`, `--mute`, `--no-flashblend`,
`--freefly`, `--map e1mN` exist for automated checks and debugging (`--help` lists everything).
`--freefly` is the old noclip world viewer.

### Windows (experimental)

BloodQuake carries the config for Blood's experimental `windows-x64`
(`x86_64-pc-windows-msvc`) target; the Linux build is untouched. Only `engine/` is platform-specific:

- `engine/package.blood`: `windows: Link { libs: ["SDL2", "opengl32"], lib_dirs: ["vendor/lib"],
  c_sources: ["gl_loader_win.c"] }`.
- `engine/gl_loader_win.c`: a ~60-line shim for the three GL entry points Windows' `opengl32.dll`
  does not export — `glActiveTexture` / `glClientActiveTexture` (GL 1.3) and `glGenerateMipmap`
  (3.0) — each lazily resolved through `SDL_GL_GetProcAddress`. Everything else the engine calls
  is GL 1.1 and comes from `opengl32`. No SDL headers are needed in the shim.
- Drop SDL2's VC development files (`SDL2.lib`) in `engine/vendor/lib/` and `SDL2.dll` in
  `engine/vendor/bin/` (or beside `bqengine.exe`).

Build on Windows 10/11 x64 (Blood Windows toolchain, LLVM clang + `lld-link`, VS C++ Build Tools,
Windows SDK) — see Blood's `docs/windows-bootstrap.md`:

```powershell
cd engine
blood build
.\bqengine.exe C:\path\to\Quake\id1
```

Status: **built and running on Windows 10/11 x64** (Blood 0.0.23 Windows release, LLVM Clang 23,
VS 2022 Build Tools + Windows SDK 10.0.22621, GTX 1660 / GL 4.6): e1m1 plays with the full
renderer, audio opens and decodes, dlights/interpolation run, F12/`--screenshot-at` writes the PNG,
`glGetError` 0, ~177–182 fps at 1024×768, clean exit. Blood's Windows target itself remains
experimental in 0.x.

![BloodQuake on Windows](docs/screenshots/windows.jpg)

## Parity with WinQuake / GLQuake

The target is behavioural parity with id's GPL engine, not a reimagining.

**Working**
- PAK filesystem, BSP29 world + brush submodels + hulls, WAD/MDL/SPR/palette, CRC, hunk.
- QuakeC VM: retail `progs.dat` (20,940 statements, 2,091 functions, 65 builtins) runs unchanged.
- Server: entity spawn from BSP entities, skill filtering, player movement (`SV_ClientThink` +
  `SV_Physics`: friction, accelerate, air/water move, jump, waterjump), gravity, step/slide/fly
  moves, pusher movers (doors/platforms/buttons), toss/step/noclip/fly, triggers, touch/use/think/
  blocked/impact callbacks, monster step movement + chase + attack, entity AABB clipping so
  hitscan, melee and monster damage land, world+brush hull traces.
- Gameplay state: weapons/ammo/armor/items, pickups, powerup timers, `SetChangeParms` inventory
  carry across `changelevel` (e1m1→e1m2 verified with identical items/ammo/health/armor).
- Rendering: per-pixel lightmaps (4,563 faces on e1m1, RGB atlas, multitexture), 64 animated
  lightstyles (`R_AnimateLight`/`R_BuildLightMap`), mipmapped linearly-filtered textures with
  anisotropic filtering when the GL extension is present (up to 8×), GLQuake two-layer scrolling
  sky, turbulent liquids, entity + pickup lightmap sampling (`R_LightPoint` clamps; pickup boxes
  have their own lightmapped atlases), dynamic lights (muzzle flash, explosions,
  lava/teleport/lightning, `EF_BRIGHTLIGHT`/`EF_DIMLIGHT`, `gl_flashblend` halos) with ray-traced
  lightmap occlusion (world hull + brush entities, bilinear lattice masks cached per light) and
  entity-origin occlusion for alias tint, coloured dlight tint on alias models/viewmodel, view bob
  + roll + punch, powerup/damage/bonus/contents screen shifts (`V_CalcBlend`), 10 Hz
  animation-frame vertex blending, and 10 Hz entity origin + angle interpolation for alias, sprite,
  pickup and brush entities (keyed by edict id; snaps > 128 units / > 90°).
- Front end: HUD sbar (face, health, armor, ammo, red low-ammo/health), crosshair, centerprint and
  sprint/bprint text, temp-entity particles/beams, SDL audio mixer (spatial falloff/pan, 24 voices,
  ambient loops), pause/main/skill/options menus with keyboard + mouse, save/load, screenshots,
  debug overlay, resolution/window modes.
- Fixed along the way: `EF_MUZZLEFLASH` latch (WinQuake's `SV_CleanupEnts`), deferred `setmodel`
  vs `setsize` bounds, palette-index light bytes, missing entity clipping.

**Missing, and why**

| Gap | Why |
|---|---|
| Multiplayer / networking | Only a documented stub (`engine/net.blood`, `--listen`/`--connect`/`--net-status` print "single-player only"). The client/server protocol (SVC stream, deltas, prediction) is the largest remaining piece and is deferred until Blood is more stable. |
| Demo playback/recording | `.dem` files are recorded network message streams; without the SVC/net layer there is nothing to play them back through. |
| Music | Quake's soundtrack is CD audio, not in the `pak` files; there is no data to play. |
| Dlight shadows on models | World/brush/pickup lightmap texels are occluded by world-hull + brush traces, and alias/viewmodel dlight tints do a per-entity origin ray; BBOX monsters don't cast shadows, and lighting on alias models is per-vertex (fixed-function GL), not per-pixel. |
| Interpolation limits | Origins + angles are interpolated for alias, sprite, pickup and brush entities (snaps >128 units / >90°); brush doors trail their collision position by ~0.1 s while moving; the viewmodel follows the camera per frame. |
| Save format | `quicksave.bqs` is our own compact VM/server dump (not WinQuake `.sav` compatible); same-map only. |
| Console scripting | No `exec`/autoconfig/aliases; command set covers gameplay/debug needs only. |
| PNG size | Screenshots are uncompressed PNGs (2.3 MB at 1024×768). |
| Blood language caveats | Blood is 0.x pre-alpha (built and tested on 0.0.23 and 0.0.30): no `let mut`, shared file namespace, strict `needs`/`fails` ordering; several WinQuake quirks had to be preserved deliberately (sky/turb mapping, lightstyle math, `anorm_dots`, `SetChangeParms`, …). |

## Project docs

- [`PILOT-REPORT.md`](PILOT-REPORT.md) — the first transliteration pilot (qcommon/PAK/WAD) and throughput study.
- [`PLAN-R5.md`](PLAN-R5.md) — architecture of the playable game (VM/server/engine boundaries).
- `q1fs/AGENTS.md`, `qc/AGENTS.md`, `game/AGENTS.md`, `engine/AGENTS.md` — scars, conventions, formulas.

## License and legal

BloodQuake's source is licensed under the **GNU GPL v2 or later** (see [`LICENSE`](LICENSE)),
inherited from id Software's GPL WinQuake/GLQuake source releases.
Quake and id are trademarks of id Software / ZeniMax / Microsoft; this is an unofficial port, not
affiliated with or endorsed by them. **No Quake game data is included** — you must own a copy of
Quake (Steam, GOG, or retail) and point BloodQuake at its `id1` directory. Please don't redistribute
the game data. Screenshots in this README show the game running with the author's own data.

Thanks to id Software for releasing the Quake source, and to the Blood language team.
