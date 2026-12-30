This is a Blood package (`package.blood` + `.blood` files).
Run `blood guide` for syntax/laws, `blood guide std` for typed stdlib signatures, and `blood guide list` for all topics.
Run `blood check` and `blood test` after edits (both auto-sync disk).

## Scars (blood 0.0.23, from R0 SDL2+GL FFI)

- `extern service` declarations are wired with `provide { Sdl, Gl } { run()? }` in `main`; helpers use
  `needs { Sdl, Gl }`. `service_wiring` rejects listing extern services in a program entry's `needs`.
- Symbol renaming is `fn blood_name(...) = "C_name"`, NOT `@c_symbol` (that is for CFn/Ptr globals).
- Opaque C handles: `@repr(transparent) @derive(Copy) struct SdlWindow { priv raw: u64 }`;
  nullable C returns use `Option<SdlWindow>` / `Option<std.ffi.CStr>` (a NULL CStr traps otherwise).
  C string literals: `c"BloodQuake R0"`.
- `SDL_GL_DeleteContext` takes only the context, not the window — passing both gives
  `X Error ... GLXBadContext` at teardown, not an SDL error code.
- `@repr(C)` event structs need `@align(8)` and `@derive(Copy)`; pass them as `mut event` to get `SdlEvent *`.
- `test "name"` shares the namespace with functions — don't name a test after an existing fn.
- libGL exports GL 1.x compat entry points directly (`glBegin`, `glTexImage2D`, ...). GL 1.5+ entry
  points (VBO/VAO) need `glXGetProcAddress` or a loader.
- Linux link is just `Ffi { symbols: ["SDL_*", "gl*"], linux: Link { libs: ["SDL2", "GL"] } }`; no C shim,
  no `SDL_main`.
- Build/run: `blood build` → `./bqengine --frames N` (needs a display: `DISPLAY=:0`).

## Scars (blood 0.0.23, from R3 renderer groundwork)

- Files: `window.blood` (Sdl service, events, free-fly input, main, modes), `render.blood` (`Gl` service,
  camera/matrices, texture upload, mesh draw). `Gl` lives in `render.blood`; `window.blood` uses it.
- FFI pointers: `@ptr x: [T]` / `@ptr mut x: [T]` cross as flat `T *` (no length). Client arrays:
  `Gl.vertex_pointer(3, GL_FLOAT, 32, data)`, `Gl.tex_coord_pointer(..., data[3..])`,
  `Gl.color_pointer(..., data[5..])` on one interleaved `Vec<f32>` (8 floats/vertex). Out params:
  `let ids: [u32; 1] = [0]; Gl.gen_textures(1, mut ids)`.
- `GL_VERTEX_ARRAY` is `0x8074` (not `0x8071` = GL_TEXTURE_DEPTH) — a wrong enum gives `glGetError`
  1280 (GL_INVALID_ENUM), sticky until read. Probe `Gl.get_error()` between stages if 1280 appears.
- SDL_Event byte offsets (little-endian u32): keyboard scancode 16, keysym sym 20; mouse xrel 28,
  yrel 32; use scancodes for WASD/Space/Ctrl/Shift (layout-independent), 41 = Escape.
- `SDL_SetRelativeMouseMode` returns 0 on success (not 1). `SDL_GetTicks64()` for ms dt.
- `begin_frame_3d` sets viewport/depth/matrices; caller clears (`Gl.clear`) after it, then
  `draw_textured_mesh(tex, mesh)` per batch. Freestanding GL 1.1 entry points all resolve via `-lGL`.
- Options: `--frames N`, `--demo-3d` (default), `--demo-triangle`, `--novsync`, `--demo-grid N`
  (floor tiles per side; 64 ≈ 24.6k verts, good for timing). `--novsync` gives uncapped fps.
- Texture upload: RGB8 rows are `3*w` bytes — `glPixelStorei(GL_UNPACK_ALIGNMENT, 1)` is set before
  `glTexImage2D`; nearest filter + repeat wrap, no mipmaps. Pass `rgb.view_of()` from `Vec<u8>`.

## Scars (blood 0.0.23, from R3b world wiring)

- Dependency wiring: root `workspace.blood` (`Workspace { members: ["pilot", "engine"] }`) +
  `engine/package.blood` `deps: [Dep { name: "q1fs", source: .Path { path: "../pilot" } }]`. With a
  workspace, commands cover every member (engine `blood test` also runs q1fs tests), and lint config is
  read from the workspace root: root `blood-lint.json` `{"allow": ["unwired_export"]}` is required or
  q1fs's public-but-not-production-called helpers warn again even though `pilot/blood-lint.json` has it.
  `blood run -- ...` from `engine/` still starts `bqengine.main`; `blood run q1fs.main -- ...` in
  `pilot/` still runs the pilot demo.
- World load (`world_scene.blood`): `q1fs.Fs.new(4*1024*1024)`, then for an id1 dir
  `fs.add_game_dir(target)` (adds the dir search path + lowercase paks only) and if `num_packs() == 0`
  probe `pakN.pak`/`PAKN.PAK` with `q1fs.com_load_pack_file` + `fs.add_pack`; a `.pak` target loads that
  one pak. `load_bsp_file(mut fs, "maps/e1m1.bsp")`, `load_palette(mut fs, "gfx/palette.lmp")`,
  `build_world(bsp, palette)` borrows bsp. Returns `(Scene, WorldStats)`; Scene = batches (GL texture id +
  interleaved f32 mesh), texture_ids to delete, spawn.
- Vertex conversion: `WorldVertex.r/g/b` are u8 → divide by 255 to f32; GL_MODULATE multiplies texture by
  light colour. e1m1: 81 textures, 68 batches, 47,010 verts, 15,670 tris; ~1 ms/frame uncapped
  (~1000 fps), vsync ~114 fps.
- Spawn: `Bsp.entities` split on `{`; per block split on `"` gives key/value at toks[k]/toks[k+2]
  (step 4, not 2 — the spacer between quotes is its own token). origin z + 22 eye height; `angle` is
  yaw degrees (0 = +X, CCW), same convention as `Camera.yaw`; missing/negative angle → 0.
- `std.num.parse_f64` fails `std.Malformed`; in a non-fails helper write
  `match try { std.num.parse_f64(p)? } { .Ok(v) => .., .Err(_) => .. }` or `?? default`.
- Lint traps: an error enum needs `@derive(Copy, Show)` (unmarked_copy) or to be affine; a `@derive(Copy)`
  struct over 64 bytes is flagged (`WorldStats` → drop Copy); `"literal".clone()` is `needless_clone`
  (write `let s = "maps/"` then push). `Options` holds `str` fields so it is affine (no Copy); params
  borrow, so `opts: Options` passes fine. Struct field reassignment (`opts.target = ..`,
  `scene.spawn = ov`) works on locals.
- CLI: `./bqengine <id1-dir|pak> [--map e1m1|maps/e1m1.bsp] [--frames N] [--novsync]
  [--spawn x,y,z,yaw_deg]`; no path → demo modes (`--demo-3d` default, `--demo-triangle`); `--help`
  prints usage. `--spawn` overrides the camera position directly (no eye-height add) for debug shots.
- Screenshots: `import -window root /tmp/opencode/bq_r3b.png` ~1.4 s into a 400-frame run.

## Scars (R3b UX: interactive default, 1024x768)

- Default is interactive: `frames = 0` (no limit) runs until Esc / window close. Only explicit
  `--frames N` with N > 0 auto-quits (`frame_done(presented, limit)`: `limit > 0 && presented >= limit`).
  Summary prints `frames presented: N (interactive, no frame limit: …)` when limit is 0.
- Window is 1024x768 by default (`WIDTH`/`HEIGHT` in window.blood); viewport and projection aspect are
  derived from those args in `begin_frame_3d`, so changing the constants is enough.
- Summary output is written once at loop exit (buffered), so an interactive run prints nothing while
  running. SDL_Init installs SIGINT/SIGTERM handlers that post `SDL_QUIT`, so `kill <pid>` ends the loop
  cleanly: defers run, textures free, summary + `glGetError` print, exit 0.

## Scars (blood 0.0.23, from R4b static entities: MDL + SPR)

- Files: `entities.blood` (`parse_entities`, `Entity`, `parse_f32s`, `classname_model`), `entity_models.blood`
  (`ANORMS` 162 normals, `rotation_apply`, `alias_shade`, `expand_rgb`/`expand_rgba`, `mdl_mesh`),
  `world_scene.blood` (+`SpriteBillboard`, `Scene.sprites`, `draw_sprites`, MDL/SPR caches and
  `append_entities`), `render.blood` (+`upload_texture_rgba`, `begin/end_alpha_test`, `glAlphaFunc`).
  `window.blood` draws `draw_sprites(camera, scene.sprites.view_of())` after the batch loop.
- Quake 1 BSP entities carry NO `.mdl`/`.spr` `model` key for items/monsters/lights — only `*N` brush
  submodels. Models come from QuakeC by classname (verified against progs.dat strings), so
  `classname_model` maps classname -> (asset, skin): monsters, weapons (g_*.mdl), items (armor.mdl
  skin 0/1/2), keys, artifacts, light_fluoro/fluorospark/globe -> `progs/s_light.spr`, flames -> flame*.mdl.
  Health/ammo pickups are brush boxes (`maps/b_*.bsp`) -> counted as skipped nomodel. Explicit
  `"model" "progs/x.mdl|.spr"` still works when a map/mod provides it; `*N` -> skipped brush.
- MDL UVs (gl_mesh.c BuildTris): `s = st.s; if tri.facesfront == 0 && st.onseam != 0 { s += skinwidth/2 }`;
  `u=(s+0.5)/skinwidth`, `v=(t+0.5)/skinheight`; no v-flip. Positions: `vertex_position(frame, 0, vi)`
  already includes scale + scale_origin, then rotate + translate by entity origin.
- Entity rotation (gl_rmain.c R_RotateForEntity): `Rz(yaw) * Ry(-pitch) * Rx(roll)` with angles in
  degrees (pitch, yaw, roll); `"angle"` is yaw only (pr_edict.c anglehack), `"angles"` is "p y r".
  Quake yaw 0 faces +X, +90 faces +Y — same convention as `Camera.yaw`.
- Alias shade: GLQuake `shadevector = normalize(cos(-yaw), sin(-yaw), 1)` dotted with the
  `lightnormalindex` normal from anorms.h; here mapped to grey `clamp(0.45 + 0.75*max(dot,0), 0, 1)`.
  Table indices: 5=+Z, 84=-Z, 52=+X, 143=-X. No lightmap sampling at entity origin (lighting is
  position-independent; noted as a gap).
- Sprites (gl_model.c + gl_rmain.c): rect `up=origin[1]`, `down=origin[1]-height`, `left=origin[0]`,
  `right=width+origin[0]`; QUADS vertex/UV order (left,down) uv(0,1), (left,up) uv(0,0), (right,up)
  uv(1,0), (right,down) uv(1,1); palette index 255 -> alpha 0, RGBA upload + GL_ALPHA_TEST
  (`glAlphaFunc(GL_GREATER, 0.5)`); camera `right`/`up` basis for parallel billboards; drawn after
  batches; entity `"scale"` multiplies rect offsets. Oriented sprites / group animation not handled.
  The sprite currently shows (light_fluoro) is visible as the orange lamp glow in e1m1.
- Lint traps: enum error catch arms must name variants (`q1fs.FsError { .. }` is refused); a catch-all
  `_ => .None` that only bumps a counter still trips `silent_catch` — report via
  `std.sys.Stdio.eprintln(msg)` in the arm and add `std.sys.Stdio` to the helper's `needs` (propagates up).
  `SpriteBillboard` needed `@derive(Copy)`. On `str` it is `key.push(x)`, not `push_str`; use
  `std.text.show(u64)` for u64 -> str keys.
- Bounds/robustness: `mdl_mesh` clamps bad vertindex to 0; out-of-range entity skin falls back to skin 0;
  unreadable MDL/SPR are caught, warned on stderr and counted (`warnings`), never abort the map load.
- e1m1 counts: 369 entities; 54 MDL entities from 11 unique models (16,486 entity tris), 8 sprite
  entities (1 unique: s_light.spr); skipped brush=57, nomodel=250, unknown=0, warnings=0. Totals:
  122 batches, 96,468 verts, 32,156 tris. Perf: ~1.07 ms/frame uncapped (~934 fps), vsync ~114-117 fps
  at 1024x768. Debug views: `--spawn 220,1520,-160,180` (soldier + dog), `--spawn 480,260,80,90`
  (trigger room + lamp sprite). Clean shot: `import -window <id from xwininfo -root -tree>`.
- Other lanes editing `pilot/phys.blood` / `pilot/bsp.blood` or `qc/` can transiently break the
  workspace load (`unbound_name`, `old_syntax`); scoped `blood check <files...>` still works, and a
  mirrored temp workspace (copied pilot+engine, no qc) builds/runs when the real one is mid-flight.

## Scars (blood 0.0.23, from R4d: q1fs ModelStore + brush submodels)

- Files: `world_scene.blood` now builds a `q1fs.ModelStore`: `store.load_brush_world(bsp)` registers
  `*0..*N`; each entity resolves its name through `store.load_named(fs, name)` (explicit `model`, `*N`,
  or `classname_model`) and switches on `store.handle(id)`: `.Brush { submodel }` -> `BrushInstance`,
  `.Alias` -> `store.alias(id)` view Mdl -> `mdl_mesh`, `.Sprite` -> `store.sprite(id)` view Spr ->
  billboard, `.None` -> placeholder (load_named never fails; logs via Stdio itself). Engine-side MDL/SPR
  caches (`load_mdl_cached`/`load_spr_cached`, `mdls`/`sprs` vecs) are gone; only GL texture ids are
  cached (key `"a<id>#<skin>"` / `"s<id>"`). `store.alias()/sprite()` views pass straight into
  `q1fs.Mdl.*`/`q1fs.Spr.*` accessors and `mdl_mesh`.
- World faces vs brushes: `World.batches` covers ALL faces (world + submodel face ranges), so the
  engine draws the static world from `world.submodels[0].batches` (faces 0..5059 in e1m1) and each
  `*N` entity from `world.submodels[N].batches` via its BrushInstance — every face drawn once, and
  e1m1 renders pixel-identical to the R4b all-faces path. Fallback to `world.batches` if submodel 0 is
  empty. `Scene` gained `brush_meshes: Vec<Vec<DrawBatch>>` (index = submodel; slot 0 empty) and
  `brush_instances: Vec<BrushInstance { submodel, origin, angles }>`; `window.blood` calls
  `draw_brushes(instances, meshes)` after the world/alias batches and before sprites.
- Brush transform (gl_rsurf.c R_DrawBrushModel 1143-1146 + gl_rmain.c R_RotateForEntity 122-129):
  `glPushMatrix; glTranslatef(origin); glRotatef(yaw,0,0,1); glRotatef(-pitch,0,1,0);
  glRotatef(roll,1,0,0)` — but R_DrawBrushModel negates `e->angles[0]` before the call ("stupid quake
  bug"), so net rotation is `Rz(yaw) * Ry(+pitch) * Rx(roll)` (opposite pitch sign from aliases).
  Implemented with GL matrix stack (`Gl.push_matrix/pop_matrix/translatef/rotatef` added) around the
  shared map-space submodel batches; dynamic entities only update `BrushInstance.origin/angles`.
  Pure-math mirror: `brush_vertex(angles, x, y, z)` in `entity_models.blood` (test `brush_rotation`).
- Brush vertices are in MAP coordinates (e1m1 submodel 1 bbox x[208,256] y[512,616] z[0,128]), entity
  origin is (0,0,0) for all 57 `*N` entities in e1m1. The map `angle` key on func_door/func_plat/
  func_button/triggers is a movement direction: QuakeC `SetMovedir` ends with `self.angles = '0 0 0'`
  before rendering, so `brush_angles_consumed(classname)` zeroes angles for those classnames at static
  load (raw-angle rotation would swing map-space geometry around the map origin; all 57 e1m1 brush
  entities render at identity). Non-Quake brush classnames keep raw angles. Triggers are drawn too
  (26 of the 57; real Quake server never sets their modelindex so they are invisible in-game) —
  filter `trigger_*` if that matters later.
- e1m1 counts: 369 entities, brush_drawn 57 (all 57 *N, brush_submodels 58 incl. world), alias_drawn 54,
  sprites_placed 8, models_loaded 12 (11 MDL + 1 SPR), store_count 70 / store_version 70 (58 submodels
  + 12), entity_triangles 16486, skipped brush0=0 nomodel=250 unknown=0 warnings=0. World (submodel 0):
  60 batches / 44256 verts / 14752 tris; totals 114 batches / 93714 verts / 31238 tris. ~1.0 ms/frame
  uncapped (~996 fps), vsync 117 fps at 1024x768.
- Mouse-look determinism: `SDL_SetRelativeMouseMode(1)` warps the pointer, queueing a synthetic
  SDL_MOUSEMOTION whose xrel/yrel depends on pointer/window position; the live physical mouse also
  drifts the camera during a capture. `run_3d_loop` now drains pending events right after enabling
  relative mode and ignores `SDL_MOUSEMOTION` on the first frame, so `--spawn` starts exactly at the
  pose. For pixel-exact A/B screenshots use a virtual display (`Xvfb :99 -screen 0 1280x1024x24
  +extension GLX`, engine runs on llvmpipe, capture with `DISPLAY=:99 import -window <id>`): two runs
  and R4b-baseline-vs-R4d compared 0 differing pixels. On DISPLAY=:0 capture quickly (~0.9 s) unless
  the desktop mouse is idle.
- Other lanes adding `game/` (`bqgame`) / `qc/` files mid-edit can break workspace-wide `blood check`
  and `blood build`/`test` (unhandled_failure / old_syntax in their files); `blood check <engine
  files>`, `blood lint <engine files>`, `blood test bqengine.<names>` and `blood build` (when engine's
  own build succeeds) still pin the problem to them.

## Scars (blood 0.0.23, from R5 play mode: `--play`)

- `engine/package.blood` deps: `q1fs` (../pilot), `bqgame` (../game), `q1qc` (../qc). `game/snapshot.blood`
  has NO `namespace bqgame` line, so from engine its types are referenced UNQUALIFIED (`Cmd`, `Snapshot`,
  `RenderEntity`, `ViewState`) — `bqgame.Cmd` is `unbound_name`; functions from namespaced game files are
  `bqgame.load_game`, `bqgame.level_name_for`, `bqgame.map_file_for`. Snapshot `RenderEntity.model: u32`
  converts to `q1fs.ModelId` via `let id: q1fs.ModelId = re.model`.
- Files: `play.blood` (`PlayScript`/`parse_play_input`, `build_play_cmd`, `PlayRender` tex cache,
  `alias_tex`/`sprite_tex`, `snapshot_counts`, `draw_snapshot_entities`, `draw_viewmodel`, `run_play`);
  `world_scene.blood` split into `load_map_geometry(target, map_file, with_entities)` with
  `load_world_scene` (static entities, free-fly) and `load_play_geometry` (world submodel 0 + brush
  meshes + palette, no static BSP entities); `render.blood` `Gl.depth_range` (`glDepthRange`);
  `window.blood` `DemoMode.Play`, `Options.play`/`play_input`, `--play` / `--play-input` flags, SDL
  `SDL_MOUSEBUTTONDOWN/UP` (0x401/0x402).
- Play flow (`run_play`): `level = bqgame.level_name_for(opts.map)`, `map_file = bqgame.map_file_for(level)`;
  `load_play_geometry(target, map_file)` for GL map geometry; `let game = bqgame.load_game(target, level)?`;
  `let snap = Snapshot.empty(); game.fill_snapshot(mut snap)`; per frame: build Cmd ->
  `game.step(dt, cmd)` -> `game.fill_snapshot(mut snap)` -> camera from `snap.view` -> draw world
  (scene.batches) + snapshot entities + viewmodel -> swap. `dt = clamp((now-last)/1000, 0.001, 0.1)`
  (ms ticks). Exit frees scene.texture_ids + PlayRender.texture_ids.
- Input mapping: W/S/A/D -> forwardmove ±200, sidemove ±350 (±A/D), Shift x2; Space -> buttons bit1
  (jump); LMB (SDL button 1, event bytes[16]) -> bit0 (attack); digits 1..8 (SDL scancodes 30..37) ->
  impulse 1..8 on press edge; mouse motion (xrel byte 28, yrel byte 32) -> view_angles: pitch += dy *
  0.15 deg (clamp ±89, mouse up -> pitch decreases = look up), yaw -= dx * 0.15; roll 0. Same
  mouse-warp drain + first-frame ignore as free-fly. `--play-input "walk=N,jump=N,fire=N"` adds fixed
  phases from frame 0: N walk frames (forwardmove 200), then N jump-button frames, then N fire frames.
  Boot `v_angle` is 0, so the engine seeds `view_angles[1]` from `scene.spawn.yaw` (map
  info_player_start) and the game's step copies Cmd.view_angles into v_angle from the first frame.
- Camera conversion from snapshot: `Camera.at(view.origin, yaw_rad = angles[1]*DEG_TO_RAD,
  pitch_rad = -angles[0]*DEG_TO_RAD)` — Quake pitch positive looks down, Camera.pitch positive looks up.
- Snapshot entities by `game.srv.models.handle(id)`: Brush{submodel} -> shared `scene.brush_meshes`
  with GL matrix transform (translate origin; Rz(yaw), Ry(+pitch), Rx(roll); submodel 0 / missing =
  placeholder skip); Alias -> `mdl_mesh(mdl, re.frame, re.origin, re.angles)` + palette RGB skin
  (cache "a<id>#<skin>"); Sprite -> billboard quad at origin with frame-0 rect + RGBA (cache "s<id>");
  None (kind-0 placeholders, e.g. `maps/b_*.bsp` health/ammo pickups) -> counted, skipped. Alias meshes
  are rebuilt per entity per frame (29 alias entities e1m1, fine); textures cached.
- Viewmodel: GLQuake viewent origin = eye (`ent->origin + viewheight`, view.c:927-928), angles =
  cl.viewangles (view.c:923); drawn with the normal alias transform at `snap.view.origin/angles`
  (`mdl_mesh(mdl, vm.frame, snap.view.origin, snap.view.angles)`), with the R_DrawViewModel depth-range
  hack (`glDepthRange(0.0, 0.3)` around it, then `(0.0, 1.0)`) so the gun never pokes through walls.
  No bob/idle offsets. Snapshot viewmodel RenderEntity origin/angles are [0,0,0]; use snap.view.
- e1m1 play boot: 78 snapshot entities = 29 brush (doors/platforms/buttons/walls), 29 alias (monsters/
  items), 0 sprites, 20 kind-0 placeholders (maps/b_*.bsp pickups; game ModelStore logs "unknown model
  type" to stderr during load_game — expected); viewmodel progs/v_shot.mdl; game model store count 100
  version 100; log "player" / " entered the game"; health 100 ammo 25 weapon 1; faulted=false.
- Real `Game.step` (game lane) lands in `game/` later; until then a MIRROR-ONLY
  `game/stub_step.blood` (`pub fn Game.step(mut g: Game, dt: f32, cmd: Cmd) {}`) lets static snapshot
  rendering compile/run in `/tmp/opencode/bqws-play` — never put the stub in the real repo. With the
  stub the view stays at the boot snapshot (v_angle 0 -> looking +X) and the viewmodel still renders.

## Scars (R5 play verification, real Game.step from game/frame.blood)

- `--play --frames 3` e1m1: `play view start: x=480.0 y=-352.0 z=111.0 angles=(0.0, 90.0, 0.0)`
  (yaw seeded from info_player_start; the game's first step copies Cmd.view_angles into v_angle, so
  snapshot view angles become (0,90,0)); after 3 frames z=110.6584, time 1.024; log lines "player",
  " entered the game" (+ game physics "walkmonster in wall at" warnings); faulted=false; glGetError 0.
- `--play --frames 400 --play-input "walk=120,jump=8,fire=20"` (DISPLAY=:0, 1.6 s screenshot):
  view end x=480.0 y=27.296627 z=46.000614 angles=(0,90,0) — walked ~379 units + dropped to the floor
  (spawn eye 111 -> standing 46); ammo 25 -> 24 (attack fired); health 100; time 4.372; snapshot
  78 -> 72 entities (brush 29, alias 27, placeholder 16); faulted=false; 400/400 frames, 3395 ms,
  8487 us/frame, 117 fps, glGetError 0. `--play-input "walk=180"` alone: view end (480, -4.68, 47.2).
  Screenshots: `/tmp/opencode/bq_play.png` (after walk+jump+fire), `/tmp/opencode/bq_play_spawn.png`
  (static spawn), `/tmp/opencode/bq_play_walk.png` (after walk=180): first-person e1m1 corridor view with
  the v_shot shotgun viewmodel bottom-center, world textures and doorway brush geometry, no HUD.
- Workspace state at handoff: `blood check` ok; `blood lint` has 2 findings in game/ files (other
  lane's `manual_for_else` in entity.blood, `unused_local` in phys.blood); workspace `blood test`
  137/138 with 1 failing game test (`bqgame.bq phys brush trace and drop`, game/phys_tests.blood);
  engine's 14 tests all pass; engine scoped check/lint clean. The mirror stub in
  `/tmp/opencode/bqws-play` was dropped once real `Game.step` landed.

## Scars (blood 0.0.23, R5 UX: resizable/fullscreen window + pause menu)

- New `Sdl` funcs (window.blood): `set_window_fullscreen` (SDL_SetWindowFullscreen; 0 = windowed,
  `SDL_WINDOW_FULLSCREEN_DESKTOP` = 0x1001), `get_window_flags` (SDL_GetWindowFlags;
  `SDL_WINDOW_FULLSCREEN` = 0x1 -> is-fullscreen), `gl_get_drawable_size` / `get_window_size`
  (SDL_GL_GetDrawableSize / SDL_GetWindowSize; out params as two one-element `[i32; 1]` arrays with
  `@ptr mut w, @ptr mut h`), `set_window_size`. Window created with `SDL_WINDOW_RESIZABLE` (0x20) |
  OPENGL | SHOWN; `--fullscreen` calls `set_window_fullscreen` right after `gl_create_context`.
- Dynamic size: `window_drawable_size(window) -> (i32, i32)`, `window_size`, `window_is_fullscreen`,
  `toggle_fullscreen(window) -> bool` in window.blood. Every loop queries the drawable size per frame
  and passes it to `begin_frame_3d(camera, dw, dh)` (play + free-fly) or `draw_triangle(dw, dh)`
  (glViewport), so resize/fullscreen adapt viewport and projection aspect automatically; no
  SDL_WINDOWEVENT parsing needed (event type 0x200, event id byte 12, data1/data2 i32 at 16/20 if ever
  needed). Verified live: Xlib resize 1024x768 -> 800x600 (engine end drawable=800x600); `--fullscreen`
  -> 1920x1080 (one monitor of the 5760x1080 desktop); `--toggle-fullscreen-after 60` ->
  `before=1024x768 after=1920x1080 fullscreen=true` (report delayed 12 frames; X11 resize is async).
- Fullscreen keys: F11 (scancode 68) or Alt+Enter (RETURN 40 / KP_ENTER 88 + `keysym.mod` u16 at event
  byte 24, KMOD_LALT 0x100 | KMOD_RALT 0x200 = 0x300) toggle in play, free-fly and triangle loops
  (`event_is_fullscreen_toggle` / `event_alt`). Alt+Enter checks the modifier on the Enter keydown
  event itself; no separate Alt key state needed.
- Pause menu (`menu.blood` + `run_play`): `load_conchars(fs, palette)` reads gfx.wad `conchars`
  (`fs.open_file("gfx.wad")` -> `Wad.parse` -> `get_lump_name("conchars")`, raw 128x128 bytes, no qpic
  header) into an RGBA texture (palette index 0 -> alpha 0); glyph cell for byte c is
  `(c & 15, c >> 4)` at 8x8 texels in the 128x128 atlas ('A' col 1 row 4: u=8/128, v=32/128; lowercase
  cells look like small caps in Quake's font). `append_text_2d(mesh, text, x, y, scale, sw, sh)`
  appends clip-space quads (NDC x = px/sw*2-1, y = 1 - px/sh*2, v from top); `draw_pause_menu` =
  `begin_2d_overlay()` -> dim quad (black 0.55, blended) -> selection bar -> `draw_textured_2d`
  (alpha test) -> `end_2d_overlay()`. render.blood added `Gl.color4f`, `Gl.blend_func`,
  `begin_2d_overlay` (identity proj/modelview, depth off, blend src-alpha, texturing off),
  `draw_solid_quad`, `draw_textured_2d`, `end_2d_overlay` (restores texture/blend/depth).
- States: `menu_open` bool in `run_play`. Playing: Esc opens the menu (no quit), relative mouse off,
  keys cleared, `game.step`/`fill_snapshot` skipped, mouse deltas ignored. Menu: Esc or Enter on
  Resume closes it (`grab_mouse()` = relative on + drain warp + first_frame=true); Up/Down (scancodes
  82/81, auto-repeat filtered via event byte 13) move selection (`menu_move` wraps); Enter (40/88)
  runs: 0 Resume, 1 Restart Map (`game = bqgame.load_game(opts.target, level)?`, fresh Snapshot,
  `view_angles` reset to spawn yaw, `log_seen = 0`, prints `play: map restarted`), 2 Fullscreen
  (toggle, menu stays open), 3 Quit (loop exits 0 with summary). Actions go through a deferred
  `pending: u8` resolved after the event loop so `?` and `game` reassignment stay in the main body.
  F11/Alt+Enter toggles in the menu too. Free-fly/demo keep Esc = quit.
- Debug hooks for scripted checks: `--menu-at N` opens the pause menu at frame N (stays open; pair
  with `--frames` for screenshots), `--toggle-fullscreen-after N` toggles once at frame N and prints
  `fullscreen toggle: before=WxH after=WxH fullscreen=bool` 12 frames later. Startup/end lines:
  `window: size=WxH drawable=WxH fullscreen=bool`, `font: conchars=ok|missing`,
  `play window end: drawable=.. fullscreen=.. menu=open|closed`.
- Verified with real X key events (no xdotool installed; python3-Xlib + `Xlib.ext.xtest.fake_input`,
  focus via `set_input_focus` on the xwininfo window id): Esc menu -> Esc resume -> F11 1024x768 ->
  1920x1080 -> back -> menu Fullscreen (Down, Down, Return) to 1920x1080 -> F11 back -> menu Restart
  Map (Down, Return; `play: map restarted (e1m1)` + respawn log) -> menu Quit (Down x3, Return) ->
  exit 0, 115 fps, glGetError 0. Screenshots: `/tmp/opencode/bq_menu.png` (--menu-at 30),
  `/tmp/opencode/bq_menu_live.png` (live Esc), `/tmp/opencode/bq_resumed.png`, `/tmp/opencode/bq_fs.png`
  (1920x1080 fullscreen play), `/tmp/opencode/bq_play.png`. Scripted play still works:
  `--frames 300 --play-input "walk=60,jump=8"` moves the player, no menu, glGetError 0.
- `pilot/models.blood` gained `ModelHandle.BspModel { index }` + `ModelStore.bsp_model(id) ->
  Option<view BspModelData { batches: Vec<WorldBatch>, textures: Vec<WorldTexture> }>` for standalone
  `maps/b_*.bsp` models (needs `ModelStore.set_palette(palette)` before load_named; without it
  load_named prints "no palette set for BSP model" and returns a placeholder). Engine matches updated:
  `snapshot_counts` now returns `(brush, bsp, alias, sprite, placeholder)`; `draw_snapshot_entities`
  renders `.BspModel` via `bsp_model_batches` (cached per model id in `pr.bsp_ids`/`pr.bsp_batches`:
  upload its own textures into `pr.texture_ids`, convert batches to DrawBatches, draw with the brush
  transform: push/translate(origin)/Rz(yaw)/Ry(+pitch)/Rx(roll)/pop); `append_entities` in
  world_scene.blood counts `.BspModel` as skipped_unknown (engine's free-fly store sets no palette).
  In a mirror with game calling `set_palette`, e1m1 snapshot = brush 29 / bsp 20 / alias 29 /
  placeholder 0 and all 20 draw (warnings 0, glGetError 0); real repo game has not wired set_palette
  yet, so they stay placeholders until the game lane adds it.
