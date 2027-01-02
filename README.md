# BloodQuake

**Quake 1, rewritten in [Blood](https://github.com/anomalyco/blood).**

This is a single-player Quake port. The engine is id Software's GPL WinQuake/GLQuake source,
transliterated into Blood and wrapped in a small SDL2 + OpenGL front end. It reads your own Quake
data (`id1`: `progs.dat`, BSP maps, MDLs, sprites, WADs, sounds, palette) and runs it through a
real QuakeC VM, server physics and a renderer that aims for GLQuake parity. No Quake assets are
included or downloaded. You need a copy of the game you already own.

![e1m1 gameplay](docs/screenshots/walk-jump-fire.jpg)

| | |
|---|---|
| ![HUD](docs/screenshots/hud.png) | ![Main menu](docs/screenshots/main-menu.png) |
| HUD (sbar face, ammo icon), crosshair, shotgun viewmodel | Main menu, skill select, Options |
| ![Lighting parity](docs/screenshots/spawn-e1m1.jpg) | ![Sky](docs/screenshots/sky.jpg) |
| Per-pixel lightmaps, baked AO, entity lighting, HUD | GLQuake two-layer scrolling sky |
| ![Dlights](docs/screenshots/dlight-muzzle.jpg) | ![Alias tint](docs/screenshots/dlight-alias.jpg) |
| Muzzle-flash dlight + flashblend halo | Coloured dlight on per-pixel lit models |
| ![Particles](docs/screenshots/fx-particles.jpg) | ![Translucent water](docs/screenshots/water-turb.jpg) |
| Temp-entity particles and lightning | Translucent shader liquid (water) |
| ![Biosuit tint](docs/screenshots/tint-biosuit.jpg) | ![Damage tint](docs/screenshots/tint-damage.jpg) |
| Biosuit tint + sbar powerup icon (no text label) | Damage screen shift + pain face |
| ![Messages](docs/screenshots/messages.jpg) | ![Options](docs/screenshots/options.png) |
| Centerprint / pickup text | Sensitivity, display mode, resolution, VSync, Enhanced, Controls |
| ![Enhanced page](docs/screenshots/enhanced.png) | ![Controls page](docs/screenshots/controls.png) |
| Enhanced: live beyond-parity render toggles | Controls: rebindable actions |
| ![Debug overlay](docs/screenshots/debug-overlay.png) | ![Console](docs/screenshots/console.png) |
| F3 debug overlay | `~` console |
| ![Automap](docs/screenshots/automap.png) | ![Automap zoom](docs/screenshots/automap-zoom.png) |
| Tab automap (e1m1) | Automap zoomed 3× on the player |

## What's in the repo

Four Blood packages. The split matters because the game logic doesn't know anything about OpenGL,
and the QuakeC VM doesn't know anything about Quake.

| Package | Role |
|---|---|
| `q1fs/` (`q1fs`) | Data and geometry: PAK/FS, BSP29 + hulls, WAD/MDL/SPR, palette, world/submodel batches, lightmaps + mips, sky/turb classification, `ModelStore` (including standalone BSP pickup models), collision and player-move primitives, `R_LightPoint` sampling |
| `qc/` (`q1qc`) | QuakeC VM: `progs.dat` loader, all 66 opcodes, edict/global arenas, builtin table, `HostOps` host trait (callbacks get `mut Vm`, `execute` is re-entrant) |
| `game/` (`bqgame`) | Server: entity spawn from BSP entities, `SV_ClientThink`/`SV_Physics`, touch/think/pusher/toss/step, entity AABB clipping + hitscan/damage, movers, save/load, changelevel parms, snapshot, console commands |
| `engine/` (`bqengine`) | SDL2 + OpenGL binary: input, world/brush/alias/sprite/viewmodel renderer, per-pixel lightmaps + 64 lightstyles, dlights + occlusion + flashblend + entity-cast dlight shadows, anisotropic filtering, fixed-function GL + GLSL 1.20 liquid and per-pixel alias-lighting shaders (both with fixed-function fallback), HUD, Tab automap overlay, messages, menus, console, debug overlay, F12 screenshots, audio mixer |

About 53k lines of Blood including tests, 278 tests, `blood check` and `blood lint` clean.

## Build and run

You need Linux x86-64-v3 (glibc), Clang 16+, the Blood compiler at `~/.blood/bin/blood` (built and
tested on 0.0.23 through 0.0.30), SDL2 and OpenGL 1.3+ / GLSL 1.20 (Mesa or NVIDIA), plus your own `id1` folder
from Steam, GOG or retail Quake.

```bash
export PATH="$HOME/.blood/bin:$PATH"
cd engine
blood build
./bqengine /path/to/Quake/id1
```

It drops you at the main menu. New Game, pick a skill, e1m1. Window size, mode, mouse sensitivity,
invert and VSync go in `bloodquake.cfg` or on the command line (`--fullscreen`, `--width`,
`--height`, `--window-mode windowed|borderless|exclusive`, `--window-pos x,y` to pick a monitor,
`--novsync` for one session). Options → Enhanced exposes every beyond-parity feature as a live,
persisted toggle (see [Options → Enhanced](#options--enhanced)). Options → Controls rebinds the 17
gameplay actions (see [Options → Controls](#options--controls)).

### Controls

Default bindings (every row except the fixed system keys is rebindable in Options → Controls):

| Input | Action |
|---|---|
| W A S D / mouse | Forward, Back, Move Left, Move Right / look |
| Shift | Run |
| Space | Jump |
| LMB | Fire / Use |
| Tab | Automap: top-down line map of the level, on by default (Enhanced → Automap). Wheel or `+`/`-` zoom (zoomed steps centre on the player); the game keeps running, keyboard movement works, mouse-look is ignored while it is open. Off: the Automap action does nothing and an open map closes |
| `~` (grave) | Console: `help`, `map <name>`, `restart`, `quit`, `resolution 1280x720`, `windowmode exclusive`, `god`, `notarget`, `noclip`, `kill`, `give <item> [n]`, `impulse <n>`, `sensitivity`, `invertmouse`, `save`, `load`, `screenshot`, the Enhanced toggles `shaderliquid`, `aliaslight`, `ao`, `dlightoccl`, `flashblend`, `aniso`, `smooth`, `crosshair`, `automap` (no argument toggles; `aniso <off|2|4|8>`), and the key commands below |
| 1–8 | Weapon 1..8 (impulse 1..8) |
| F5 / F9 | Quicksave / quickload (`quicksave.bqs`) — fixed |
| F11 / Alt+Enter | Windowed ↔ borderless fullscreen — fixed |
| F12 / PrintScreen | Save `screenshots/bloodquake_<ms>.png` — fixed |
| F3 | Debug overlay: off → compact → full (FPS, frame-time split, position, counts, audio/FX, GL errors) — fixed |
| Esc | Pause / resume / cancel capture / close console — fixed |

Key bindings (`Options → Controls`):

| Action | Default | Action | Default |
|---|---|---|---|
| Forward | W | Automap | Tab |
| Back | S | Console | grave (backtick) |
| Move Left | A | Weapon 1..8 | 1..8 |
| Move Right | D | Reset Defaults | restores the table |
| Run | Shift | Back | returns to Options |
| Jump | Space | | |
| Fire / Use | Mouse 1 (left) | | |

Actions are bound to SDL scancodes (layout-independent) or mouse buttons — Mouse 1 = left, Mouse 2 =
right, Mouse 3 = middle. Enter/click a row (or `bind <action> <key>` in the console) to rebind it:
the row shows `Press a key...` and the next key or mouse button becomes the binding; **Esc** cancels,
**Backspace/Delete** unbinds the action (`Unbound`, the key does nothing). Binding a key that another
action already owns **swaps** the two actions' bindings (logged), so duplicate bindings never exist.
A click that opens capture never binds itself. The menu shows every action live (e.g. `Forward: W`,
`Fire / Use: Mouse 1`, `Console: ` + grave/backtick, `Run: Unbound`); changes apply immediately and are written
to `bloodquake.cfg` at once. Fixed, non-rebindable system keys: Esc, F3, F5, F9, F11 / Alt+Enter,
F12 / PrintScreen, Backspace/Delete (capture controls); menu navigation (arrows, Enter, mouse clicks)
and console typing stay hardcoded too, so binding an arrow/Enter to a gameplay action only affects
gameplay. Free-fly (the world viewer) keeps its hardcoded keys and has no Controls page.

Console commands: `bind` / `bindlist` (list, 3 per line), `bind <action> <key>` (set; action names
like `forward`, `back`, `left`/`moveleft`, `right`, `run`, `jump`, `fire`/`use`/`fireuse`, `automap`,
`console`, `weapon1`..`weapon8`; key tokens by name or display label, e.g. `Up`, `Space`, `Shift`,
`Mouse 2`, `Grave` or the backtick itself, `F1`, `Key 300`; reserved system keys are rejected), `unbind <action>`,
`resetbinds`. Swaps happen in the console too. cfg keys: one `bind_<action>=<token>` line per action
(`bind_forward=W`, `bind_fire=Mouse2`, `bind_console=Grave`, `none` for unbound); missing, unknown or
garbage lines fall back to that action's default, duplicates resolve deterministically (lower action
keeps the key, the other gets its default or unbound), and old cfgs without bind lines get all
defaults. There are no CLI flags for bindings.

There are flags for scripted checks and debugging: `--play-input "walk=N,jump=N,fire=N,strafe=N"`,
`--console-cmd "..."`, `--screenshot-at N`, `--fx-demo`, `--debug-dlight`, `--debug-flashes`,
`--debug-powerups`, `--mute`, `--no-flashblend`, `--no-dlight-occl`, `--no-ao` / `--ao`, `--no-alias-shader` (legacy per-vertex alias lighting + pre-shadow occlusion, byte-identical to the old path), `--no-shader-liquid`, `--aniso off|2|4|8` / `--no-aniso`, `--no-smooth` (alias `--no-interp`), `--no-crosshair`, `--no-automap` / `--automap`, `--automap-at N` (debug: open it at frame N), `--freefly`, `--map e1mN`. The `--no-*` / `--aniso` flags override `bloodquake.cfg` for the session only and are never written back; `--help` lists the rest.
`--freefly` is the old noclip world viewer (no automap there — the map is a play-mode overlay).

### Windows (experimental)

Blood has an experimental `windows-x64` (`x86_64-pc-windows-msvc`) target, and the repo carries the
config for it. The Linux build doesn't change. Only `engine/` is platform-specific:

- `engine/package.blood` adds `windows: Link { libs: ["SDL2", "opengl32"], lib_dirs: ["vendor/lib"], c_sources: ["gl_loader_win.c"] }`.
- `engine/gl_loader_win.c` is a ~60-line shim for three GL entry points that Windows' `opengl32.dll`
  doesn't export: `glActiveTexture` and `glClientActiveTexture` (GL 1.3), plus `glGenerateMipmap`
  (3.0). Each gets resolved lazily through `SDL_GL_GetProcAddress`. Everything else the engine calls
  is GL 1.1 and comes straight from `opengl32`. The shim includes no headers, so you don't need SDL
  include dirs.
- Put SDL2's VC import library (`SDL2.lib`) in `engine/vendor/lib/` and `SDL2.dll` in
  `engine/vendor/bin/` (or next to `bqengine.exe`).

On Windows 10/11 x64 you need the Blood Windows toolchain, LLVM clang + `lld-link`, VS C++ Build
Tools and the Windows SDK. Blood's `docs/windows-bootstrap.md` covers that part.

```powershell
cd engine
blood build
.\bqengine.exe C:\path\to\Quake\id1
```

It builds and runs on Windows 10/11 x64. I tested it on Blood 0.0.30 with LLVM Clang 23, VS 2022
Build Tools, Windows SDK 10.0.22621 and a GTX 1660 (GL 4.6): e1m1 plays with the full renderer,
audio opens and decodes, dlights and interpolation work, F12 / `--screenshot-at` writes the PNG,
`glGetError` is 0, and it holds 180–210 fps at 1024×768. Blood's Windows target is still
experimental in 0.x.

![BloodQuake on Windows](docs/screenshots/windows.jpg)

## Parity with WinQuake / GLQuake

The goal is to behave like id's GPL engine, not to reinvent it.

**Working**

- PAK filesystem, BSP29 world + brush submodels + hulls, WAD/MDL/SPR/palette, CRC, hunk.
- QuakeC VM runs retail `progs.dat` unchanged (20,940 statements, 2,091 functions, 65 builtins).
- Server: entity spawn from BSP entities, skill filtering, player movement (`SV_ClientThink` +
  `SV_Physics`: friction, accelerate, air/water move, jump, waterjump), gravity, step/slide/fly
  moves, pusher movers (doors, platforms, buttons), toss/step/noclip/fly, triggers,
  touch/use/think/blocked/impact callbacks, monster step movement + chase + attack, entity AABB
  clipping so hitscan, melee and monster damage actually land, world+brush hull traces.
- Game state: weapons/ammo/armor/items, pickups, powerup timers, and `SetChangeParms` inventory
  carry across `changelevel` (e1m1→e1m2 checked with identical items/ammo/health/armor).
- Rendering: per-pixel lightmaps (5,149 faces on e1m1 — 4,563 with baked samples plus 586 faces
  that have no light data, which get a black texel grid exactly like GLQuake's `R_BuildLightMap`
  does for NULL samples — RGB atlas, multitexture), baked world
  ambient occlusion (hemisphere-traced per-luxel factor stored on each face, one hemisphere
  rotation per face + a 3x3 binomial low-pass so factors vary smoothly across 16-unit texels,
  multiplied into the base lightmap on every lightstyle rebuild, cached per map in
  `~/.cache/bloodquake/ao/`; on by default, `--no-ao` turns it off), 64 animated
  lightstyles (`R_AnimateLight`/`R_BuildLightMap`), mipmapped linearly filtered textures with
  anisotropic filtering where the GL extension exists (up to 8×), GLQuake's two-layer scrolling
  sky, shader turbulent liquids (GLSL 1.20 on the original un-subdivided turb triangles: per-pixel
  ripple warp, a light per-liquid tint, translucent water and teleport blended after entities, and a
  restrained crest glow for lava/teleport; falls back to the GLQuake vertex warp when GL 2.0 or the
  shader is unavailable, or with `--no-shader-liquid`), entity and pickup lightmap sampling
  (`R_LightPoint` clamps; pickup boxes
  get their own lightmapped atlases), dynamic lights (muzzle flash, explosions,
  lava/teleport/lightning, `EF_BRIGHTLIGHT`/`EF_DIMLIGHT`, `gl_flashblend` halos) with ray-traced
  lightmap occlusion (world hull + brush entities, bilinear lattice masks cached per light),
  monster/player AABB boxes casting dlight shadows on world/brush/pickup lightmaps and blocking
  dlights to other models, per-pixel GLSL 1.20 alias-model lighting (smooth interpolated normals,
  per-pixel dlight falloff on monsters/items/viewmodel; `--no-alias-shader` restores the legacy
  fixed-function per-vertex lighting), view
  bob + roll + punch, powerup/damage/bonus/contents screen shifts (`V_CalcBlend`), 10 Hz animation
  frame vertex blending, and 10 Hz entity origin + angle interpolation for alias, sprite, pickup and
  brush entities (keyed by edict id, snaps above 128 units or 90°).
- Front end: HUD sbar at WinQuake/GLQuake `sbar.c` parity — armor-class icon (`sb_armor1..3`
  from the `IT_ARMOR*` bits) + armor digits, health face (`face1..5` by health tier, `face_p1..5`
  while hurt, `face_quad` / `face_invis` / `face_invul1..2` blink / `face_inv2` for
  invis+invuln), health digits, ammo-type icon matching the equipped weapon
  (`sb_shells/nails/rocket/cells`, none for the axe), ammo digits, and the 16×16 slot at native
  x=208 for keys (`sb_key1` silver / `sb_key2` gold), powerup icons (`sb_invis/invuln/suit/quad`)
  and mission-pack sigils (powerups take the slot and cycle at 2 Hz when several, else gold key,
  else silver, else sigils); red low-ammo/health digits; the only status text label left above
  the bar is the engine's extra `GOD` cheat indicator (the old BIOSUIT/QUAD/INVULN/INVIS text
  labels were dropped — the sbar icons and faces replace them), crosshair, centerprint and
  sprint/bprint text, Tab automap overlay (Doom-style top-down floor plan built from the world BSP
  faces at map load: vertical walls that stand on a floor only — the air at each wall's base is
  probed downward for solid ground or a liquid surface, so ceiling beams/coffers, dome rims,
  hanging trims and other ceiling structures are left out; floors/ceilings and sky/sprite faces
  skipped, liquid-textured walls tinted, deduplicated segments, player arrow rotated by the view
  yaw, north compass, wheel / `+`/`-` zoom; live — the game keeps running underneath and
  mouse-look is ignored while it is open), temp-entity particles and beams, SDL audio mixer (spatial
  falloff/pan, 24 voices, ambient loops), pause/main/skill/options menus with keyboard + mouse,
  save/load, screenshots, debug overlay, resolution/window modes and a persisted VSync toggle.
- Options → Controls: 17-action key-binding page (Forward, Back, Move Left, Move Right, Run, Jump,
  Fire / Use, Automap, Console, Weapon 1..8 + Reset Defaults + Back) with a compact 19-row layout
  (2× glyphs, 24 px pitch, works at 1024×768 and 1920×1080), live keyboard/mouse capture with Esc
  cancel, Backspace/Delete unbind, conflict swapping, Reset Defaults, immediate `bloodquake.cfg`
  persistence (`bind_<action>=<token>`), console `bind`/`bindlist`/`unbind`/`resetbinds`, and a
  startup `binds:` log line. Defaults match the old hardcoded layout exactly.
- Options → Enhanced (every non-parity feature as a live, persisted toggle — applies immediately,
  no restart):
  - **Shader Liquids** — GLSL fragment-shader liquids vs the fixed-function vertex-warp path.
    Toggling re-inits/frees the shader program; if GLSL is unavailable the menu value reverts to
    Off honestly and the fixed path stays.
  - **Per-Pixel Models** — per-pixel alias lighting shader + entity box shadows vs legacy
    fixed-function per-vertex alias lighting and pre-R18 occlusion (same semantics as
    `--no-alias-shader`). Alias mesh caches are invalidated on switch (the shader mesh also
    carries a normal array).
  - **Ambient Occlusion** — baked world AO in lightmaps; off strips the AO multiply and refills +
    re-uploads the world atlases; on re-attaches the cached bake (~1 ms, computes + caches on a
    miss) — matches a `--no-ao` startup frame pixel for pixel.
  - **Dlight Shadows** — world/brush dlight occlusion + monster/entity box shadows. Off resets the
    occlusion caches (distance falloff only) and refills; on rebuilds the masks next frame.
    Alias and viewmodel dlight occlusion are bypassed while off.
  - **Dlight Halos** — additive halo quads and the inside-light screen blend (`gl_flashblend`
    equivalent); off leaves the capped lightmap dlight adds only.
  - **Anisotropic Filtering** — Off / 2× / 4× / 8× (default 8×, capped by the GL maximum, up to
    8×). Re-applies `GL_TEXTURE_MAX_ANISOTROPY_EXT` to the already-uploaded world textures, alias
    skins and pickup textures; new uploads use the new level. No-op when
    `GL_EXT_texture_filter_anisotropic` is missing.
  - **Smooth Animation** — 10 Hz alias frame blending + entity origin/angle interpolation + tick
    view interpolation; off is GLQuake-style 10 Hz stepping (current frame only, snapshot
    origins/angles, latest-tick view) and freezes the blend timers; the `anim:` / `entity interp:`
    summary counters read zero while off.
  - **Crosshair** — centre crosshair draw on/off (sbar/menus unaffected).
  - **Automap** — Tab overlay on/off; off closes any open map and ignores Tab / `--automap-at`,
    on builds the map lazily.
  Keyboard (Up/Down, Enter/Left/Right, Esc) and mouse (hover/click) both work; changes are saved
  to `bloodquake.cfg` immediately (`shaderliquid=`, `aliaslight=`, `ao=`, `dlightoccl=`,
  `flashblend=`, `aniso=`, `smooth=`, `crosshair=`, `automap=`), and CLI flags override the cfg
  for one session without ever being written back (per-key dirty tracking, like `--novsync`).
  Console equivalents: `shaderliquid`, `aliaslight`, `ao`, `dlightoccl`, `flashblend`,
  `aniso <off|2|4|8>`, `smooth`, `crosshair`, `automap` (no argument toggles; bad token prints a
  usage line). Free-fly (no menu/console) honours the cfg keys and the CLI flags.
- Console scripting: `;` multi-command lines, `//` comments, `exec <file>`, `autoexec.cfg` at
  startup, `alias`/`unalias` with `$1`..`$9`/`$*` arguments, `wait` (defers the rest of the line to
  the next frame), `echo`. Every console command works from scripts.
- Fixed along the way: the `EF_MUZZLEFLASH` latch (WinQuake's `SV_CleanupEnts`), deferred `setmodel`
  bounds stomping a later `setsize`, lightmap bytes treated as palette indices, missing
  entity clipping, and faces with no light data (`lightofs == -1` / `styles[0] == 255`) rendering
  fullbright instead of black — 586 such faces in e1m1 and 672 in e1m2 were glowing at texture
  brightness while every neighbour was dark (the "bright yellow step/arch side" report).

**Missing, and why**

| Gap | Why |
|---|---|
| Multiplayer / networking | Stub only (`engine/net.blood`; `--listen`/`--connect`/`--net-status` say single-player). The client/server protocol (SVC stream, deltas, prediction) is the biggest piece left and I'm waiting for Blood to settle before writing it. |
| Automap limits | World model only: brush-entity doors/platforms/buttons and pickup boxes are not drawn (their submodels are outside the world face range), all floor-standing walls show from the start (no fog of war, no secrets), and the map is a play-mode overlay — free-fly has none. It is a floor plan: faces that do not rise from a floor (ceiling beams/coffers, dome/octagon rims, hanging trims, upper walls over open space, lintels over doorways) are filtered out by a downward probe at the wall base, so raised balconies and second-storey walls that have open space beneath them are not drawn either. Zoom steps are discrete (1×, 1.5×, 2×, 3×, 4×, 6×, 8×) with no panning; zoomed steps follow the player. |
| Demo playback/recording | `.dem` files are recorded network message streams. Until the SVC/net layer exists there's nothing to play them through. |
| Music | Quake's soundtrack is CD audio. It isn't in the `pak` files, so there's nothing to play. |
| Model shadows | Dlight shadows are per-face lightmap masks driven by entity AABBs (a box-shaped shadow, 16-unit lightmap texels, 12% soft remnant) — no per-triangle silhouette shadows or shadow maps. Screen-space AO and post effects aren't implemented; ambient occlusion is baked into world lightmaps only (world hull occluders, not doors/brush entities). |
| Interpolation limits | Origins and angles interpolate for alias, sprite, pickup and brush entities (snaps above 128 units / 90°). Brush doors trail their collision position by about 0.1 s while moving. The viewmodel follows the camera every frame. |
| Enhanced toggle limits | Ambient Occlusion covers world lightmaps only (pickup BSP atlases get none); anisotropic filtering only touches mipmapped textures (world, alias skins, pickups), never HUD/menus/sky/lightmap atlases; toggling Shader Liquids or Per-Pixel Models on when GLSL is unavailable reverts the setting to Off instead of claiming On; free-fly has no menu/console so it takes the cfg values for the session. |
| Key-binding limits | System keys stay fixed (Esc, F3, F5, F9, F11 / Alt+Enter, F12 / PrintScreen) and are rejected by capture/`bind`; Backspace/Delete are capture controls and not bindable. Menu navigation (arrows, Enter, clicks) and console typing are not rebindable — binding arrows/Enter to a gameplay action only affects gameplay. Free-fly has no Controls page and keeps its hardcoded keys. The automap hint (`TAB close`) and the pause-menu hint line are static text and still name the default keys after a rebind. A Console key that is also a typing character (e.g. `M`) will also close the console when typed there. There are no CLI overrides for bindings. |
| Save format | `quicksave.bqs` is my own compact VM/server dump, not WinQuake `.sav`, and it's same-map only. |
| PNG size | Screenshots are uncompressed PNGs (2.3 MB at 1024×768). |
| Blood language caveats | Blood is 0.x pre-alpha (built and tested on 0.0.23 and 0.0.30): no `let mut`, one shared namespace per package, strict `needs`/`fails` ordering. Plenty of WinQuake quirks had to be kept on purpose: sky/turb mapping, lightstyle math, `anorm_dots`, `SetChangeParms`, and so on. |

## Project docs

- [`PILOT-REPORT.md`](PILOT-REPORT.md): the first transliteration pilot (qcommon/PAK/WAD) and a throughput study.
- [`PLAN-R5.md`](PLAN-R5.md): how the playable game is put together (VM/server/engine boundaries).
- `q1fs/AGENTS.md`, `qc/AGENTS.md`, `game/AGENTS.md`, `engine/AGENTS.md`: scars, conventions, formulas.

## License and legal

BloodQuake's source is under the **GNU GPL v2 or later** (see [`LICENSE`](LICENSE)), inherited from
id Software's GPL WinQuake/GLQuake releases. Quake and id are trademarks of id Software / ZeniMax /
Microsoft. This is an unofficial port, not affiliated with or endorsed by them. **No Quake game
data is included.** You need to own a copy of Quake (Steam, GOG or retail) and point BloodQuake at
its `id1` directory. Don't redistribute the game data. The screenshots here show the game running
with my own copy.

Thanks to id Software for releasing the Quake source, and to the Blood team.
