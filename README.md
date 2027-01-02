# BloodQuake

**Quake 1, rewritten in [Blood](https://github.com/anomalyco/blood).**

A single-player Quake port: id Software's GPL WinQuake/GLQuake engine transliterated into Blood
and wrapped in a small SDL2 + OpenGL front end. It runs your own Quake data (`id1`: `progs.dat`,
BSP maps, MDLs, sprites, WADs, sounds, palette) through a real QuakeC VM, server physics and a
renderer that aims for GLQuake parity. No Quake assets are included or downloaded — you need a
copy of the game you already own.

![e1m1 gameplay](docs/screenshots/walk-jump-fire.jpg)

| | |
|---|---|
| ![HUD](docs/screenshots/hud.png) | ![Main menu](docs/screenshots/main-menu.png) |
| HUD (sbar face, ammo icon), crosshair, shotgun | Main menu |
| ![e1m1](docs/screenshots/spawn-e1m1.jpg) | ![Sky](docs/screenshots/sky.jpg) |
| Per-pixel lightmaps, baked AO, HUD | Two-layer scrolling sky |
| ![Dlight](docs/screenshots/dlight-muzzle.jpg) | ![Models](docs/screenshots/dlight-alias.jpg) |
| Muzzle-flash dlight + halo | Per-pixel lit models under a dlight |
| ![Particles](docs/screenshots/fx-particles.jpg) | ![Water](docs/screenshots/water-turb.jpg) |
| Particles and lightning | Shader water |
| ![Biosuit](docs/screenshots/tint-biosuit.jpg) | ![Damage](docs/screenshots/tint-damage.jpg) |
| Biosuit tint + sbar powerup icon | Damage tint + pain face |
| ![Messages](docs/screenshots/messages.jpg) | ![Options](docs/screenshots/options.png) |
| Centerprint text | Options |
| ![Enhanced](docs/screenshots/enhanced.png) | ![Controls](docs/screenshots/controls.png) |
| Enhanced: beyond-parity toggles | Controls: rebindable actions |
| ![Debug overlay](docs/screenshots/debug-overlay.png) | ![Console](docs/screenshots/console.png) |
| F3 debug overlay | `~` console |
| ![Automap](docs/screenshots/automap.png) | ![Automap zoom](docs/screenshots/automap-zoom.png) |
| Tab automap | Automap zoomed in on the player |

## What's in the repo

Four Blood packages — game logic knows nothing about OpenGL, and the QuakeC VM knows nothing
about Quake.

| Package | Role |
|---|---|
| `q1fs/` (`q1fs`) | Data and geometry: PAK/FS, BSP29 + hulls, WAD/MDL/SPR, palette, world/submodel batches, lightmaps + mips, sky/turb classification, `ModelStore`, collision and player-move primitives, `R_LightPoint` sampling |
| `qc/` (`q1qc`) | QuakeC VM: `progs.dat` loader, all 66 opcodes, edict/global arenas, builtin table, `HostOps` host trait |
| `game/` (`bqgame`) | Server: entity spawn, `SV_ClientThink`/`SV_Physics`, movers, triggers, entity AABB clipping + hitscan/damage, save/load, changelevel parms, snapshot, console commands |
| `engine/` (`bqengine`) | SDL2 + OpenGL binary: world/brush/alias/sprite/viewmodel renderer, lightmaps, dlights, GLSL liquid and alias shaders, HUD, automap, menus, console, debug overlay, audio mixer |

About 53k lines of Blood including tests, 278 tests, `blood check` and `blood lint` clean.

## Build and run

You need Linux x86-64-v3 (glibc), Clang 16+, the Blood compiler at `~/.blood/bin/blood` (tested
on 0.0.23 through 0.0.30), SDL2 and OpenGL 1.3+ / GLSL 1.20 (Mesa or NVIDIA), plus your own
`id1` folder from Steam, GOG or retail Quake.

```bash
export PATH="$HOME/.blood/bin:$PATH"
cd engine
blood build
./bqengine /path/to/Quake/id1
```

It drops you at the main menu. New Game, pick a skill, e1m1. Settings live in `bloodquake.cfg`
in the working directory; CLI flags override them for one session
(`--fullscreen`, `--width`, `--height`, `--window-mode windowed|borderless|exclusive`,
`--window-pos x,y`, `--novsync`).

## Controls

| Input | Action |
|---|---|
| W A S D / mouse | Move / look |
| Shift, Space | Run, jump |
| LMB | Fire / Use |
| 1–8 | Weapon 1..8 |
| Tab | Automap — top-down floor plan; wheel or `+`/`-` zoom. The game keeps running; mouse-look is ignored while it is open |
| `` ` `` | Console (`help`, `map`, `give`, `god`, `noclip`, `save`/`load`, `resolution`, `windowmode`, Enhanced toggles, `bind`, config commands) |
| F3 | Debug overlay (compact → full → off) |
| F5 / F9 | Quicksave / quickload |
| F11 / Alt+Enter | Windowed ↔ borderless fullscreen |
| F12 / PrintScreen | Save `screenshots/bloodquake_<ms>.png` |
| Esc | Pause / resume / cancel / close |

**Options → Controls** rebinds Forward, Back, Move Left/Right, Run, Jump, Fire/Use, Automap,
Console and Weapons 1–8 (scancodes, layout-independent; mouse 1–3 = left/right/middle). Enter or
click a row, then press a key: Esc cancels, Backspace/Delete unbinds (`Unbound`), and a key that
already belongs to another action swaps the two bindings. Changes apply live and save to
`bloodquake.cfg` (`bind_<action>=<token>`); console equivalents are `bind`, `bindlist`,
`bind <action> <key>`, `unbind`, `resetbinds`. Fixed, non-rebindable keys: Esc, F3, F5, F9,
F11/Alt+Enter, F12/PrintScreen and Backspace/Delete; menu navigation, console typing and the
free-fly viewer keep their own hardcoded keys.

**Options → Enhanced** holds every feature beyond 1:1 GLQuake parity as a live, persisted
toggle (also console commands of the same names; CLI `--no-*` flags override for one session
without touching the cfg):

| Toggle | Off means |
|---|---|
| Shader Liquids | GLQuake fixed-function vertex-warp liquids |
| Per-Pixel Models | Fixed-function per-vertex alias lighting, no entity box shadows |
| Ambient Occlusion | Raw lightmaps without the baked AO multiply |
| Dlight Shadows | Distance-only dlights, no occlusion masks |
| Dlight Halos | No flashblend halos / inside-light screen blend |
| Anisotropic Filtering | Off / 2× / 4× / 8× (default 8×, capped by the GL limit) |
| Smooth Animation | GLQuake 10 Hz stepping — no frame blending, interpolation or view blending |
| Crosshair | No centre crosshair |
| Automap | No Tab map (an open map closes) |

Everything else in Options is the usual: mouse sensitivity, invert Y, display mode, resolution
and VSync.

## Scripting and debug flags

The console runs scripts: `;` separates commands, `//` comments, `exec <file>` runs a file,
`autoexec.cfg` runs at startup, `alias`/`unalias` support `$1`..`$9`/`$*`, `wait` defers the rest
of the line to the next frame, `echo` prints. Every console command works from scripts.

For scripted checks and poking at the renderer: `--play-input "walk=N,jump=N,fire=N,strafe=N"`,
`--console-cmd "..."`, `--screenshot-at N`, `--fixed-dt MS`, `--fx-demo`, `--debug-dlight`,
`--debug-flashes`, `--debug-powerups`, `--freefly --spawn x,y,z,yaw[,pitch]`, `--map`,
`--mute`, `--automap-at N`, `--main-menu`. `--help` lists the rest.

## Windows (experimental)

The repo carries an experimental `windows-x64` (`x86_64-pc-windows-msvc`) build config; the Linux
build is untouched. `engine/package.blood` adds the Windows link config and
`engine/gl_loader_win.c`, a header-free shim that lazily resolves through
`SDL_GL_GetProcAddress` the GL entry points `opengl32.dll` doesn't export (multitexture, VBOs,
GLSL shader/uniform calls, `glGenerateMipmap`). Drop SDL2's `SDL2.lib` in `engine/vendor/lib/`
and `SDL2.dll` in `engine/vendor/bin/` (or next to the exe). You need Blood's Windows toolchain
(LLVM clang + `lld-link`, VS C++ Build Tools, Windows SDK — see Blood's `docs/windows-bootstrap.md`).

```powershell
cd engine
blood build
.\bqengine.exe C:\path\to\Quake\id1
```

Built and played on Windows 10/11 x64 (Blood 0.0.30, LLVM Clang 23, VS 2022 Build Tools, Windows
SDK 10.0.22621, GTX 1660): full renderer, audio, dlights, screenshots, `glGetError 0`. Blood's
Windows target is still experimental in 0.x.

![BloodQuake on Windows](docs/screenshots/windows.jpg)

## Parity with WinQuake / GLQuake

The goal is to behave like id's GPL engine, not to reinvent it.

**Working**

- PAK filesystem, BSP29 world + brush submodels + hulls, WAD/MDL/SPR/palette, CRC, hunk.
- QuakeC VM runs retail `progs.dat` unchanged (20,940 statements, 2,091 functions, 65 builtins).
- Server: entity spawn + skill filtering, `SV_ClientThink`/`SV_Physics` movement (friction,
  accelerate, air/water, jump, waterjump), gravity, step/slide/fly/toss/pusher movers,
  triggers, touch/use/think/blocked/impact callbacks, monster step movement + chase + attack,
  entity AABB clipping and hitscan, world/brush hull traces, `SetChangeParms` inventory carry
  across `changelevel`.
- Game state: weapons, ammo, armor, items, keys, pickups, powerups and timers.
- Renderer: per-pixel lightmaps + 64 animated lightstyles, mipmapped/anisotropic textures,
  two-layer scrolling sky, turbulent liquids, `R_LightPoint` entity lighting, dynamic lights
  (muzzle flash, explosions, lava/teleport/lightning, `EF_BRIGHTLIGHT`/`EF_DIMLIGHT`,
  `gl_flashblend` halos), view bob/roll/punch, powerup/damage/bonus/contents screen shifts
  (`V_CalcBlend`), 10 Hz alias frame blending and entity origin/angle interpolation.
- HUD and front end: sbar at `sbar.c` parity — armor-class icon, health face (health tiers,
  pain faces, powerup faces, invuln blink), health/armor/ammo digits with red low warnings,
  ammo-type icon, and the 16×16 slot for keys / powerup icons / mission-pack sigils; only the
  engine's extra `GOD` cheat indicator is text. Centerprint/sprint/bprint messages, particles
  and beams, SDL audio mixer (24 voices, spatial falloff/pan, ambient loops), pause/main/skill
  menus, console, save/load, F12 screenshots, debug overlay.
- Beyond GLQuake parity, all in Options → Enhanced or Controls: baked world ambient occlusion,
  shader liquids (per-liquid tint, translucency, glow), per-pixel alias lighting, entity AABB
  dlight shadows, dlight occlusion, anisotropic filtering, smooth animation, crosshair, Tab
  automap, rebindable keys, console scripting and the Windows build.
- Fixed along the way: the `EF_MUZZLEFLASH` latch, deferred `setmodel` bounds, lightmap bytes
  treated as palette indices, missing entity clipping, and faces with no light data rendering
  fullbright instead of black.

**Missing, and why**

| Gap | Why |
|---|---|
| Multiplayer / networking | Stub only (`engine/net.blood`; `--listen`/`--connect`/`--net-status`). The SVC stream, entity deltas and prediction are the big piece left, and I'm waiting for Blood to settle before writing it. |
| Demo playback/recording | `.dem` files are recorded network message streams; there's nothing to play them through until the net layer exists. |
| Music | Quake's soundtrack is CD audio and isn't in the `pak` files. |
| Model shadows and AO | Dlight shadows are per-face lightmap masks driven by entity AABBs (box-shaped, 16-unit texels, 12% soft remnant), not per-triangle silhouette shadows or shadow maps. AO is baked into world lightmaps only (world hull occluders, no doors/brush entities, pickup atlases excluded). No screen-space AO or post effects. |
| Automap | Play-mode overlay of the world model only: no brush doors/lifts/pickups, all floor-standing walls visible from the start (no fog of war), no panning. Faces that don't rise from a floor (ceiling beams, coffers, dome rims, upper walls over open air) are filtered out, so raised balconies over open space aren't drawn. Discrete zoom steps; free-fly has no automap. |
| Enhanced toggle limits | Anisotropic filtering only touches mipmapped textures (world, alias skins, pickups). Toggling Shader Liquids or Per-Pixel Models on when GLSL is unavailable reverts the setting to Off. Free-fly has no menu/console, so it takes the cfg values for the session. |
| Key-binding limits | System keys stay fixed (Esc, F3, F5, F9, F11/Alt+Enter, F12/PrintScreen, Backspace/Delete). Menu navigation and console typing aren't rebindable. Free-fly keeps hardcoded keys. The automap/pause hint lines still show the default key names after a rebind, and a Console key that is also a printable character (e.g. `M`) closes the console when typed in it. No CLI flags for bindings. |
| Save format | `quicksave.bqs` is my own compact VM/server dump, not WinQuake `.sav`, and it's same-map only. |
| PNG size | Screenshots are uncompressed PNGs (~6 MB at 1920×1080). |
| Blood language caveats | Blood is 0.x pre-alpha (built and tested on 0.0.23 and 0.0.30): no `let mut`, one shared namespace per package, strict `needs`/`fails` ordering. Plenty of WinQuake quirks were kept on purpose: sky/turb mapping, lightstyle math, `anorm_dots`, `SetChangeParms` and so on. |

## Project docs

- [`PILOT-REPORT.md`](PILOT-REPORT.md): the first transliteration pilot and a throughput study.
- [`PLAN-R5.md`](PLAN-R5.md): how the playable game is put together (VM/server/engine boundaries).
- `q1fs/AGENTS.md`, `qc/AGENTS.md`, `game/AGENTS.md`, `engine/AGENTS.md`: scars, conventions, formulas.

## License and legal

BloodQuake's source is under the **GNU GPL v2 or later** (see [`LICENSE`](LICENSE)), inherited
from id Software's GPL WinQuake/GLQuake releases. Quake and id are trademarks of id Software /
ZeniMax / Microsoft. This is an unofficial port, not affiliated with or endorsed by them.
**No Quake game data is included.** You need to own a copy of Quake (Steam, GOG or retail) and
point BloodQuake at its `id1` directory. Don't redistribute the game data. The screenshots show
the game running with my own copy.

Thanks to id Software for releasing the Quake source, and to the Blood team.
