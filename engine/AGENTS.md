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
  `engine/package.blood` `deps: [Dep { name: "q1fs", source: .Path { path: "../q1fs" } }]`. With a
  workspace, commands cover every member (engine `blood test` also runs q1fs tests), and lint config is
  read from the workspace root: root `blood-lint.json` `{"allow": ["unwired_export"]}` is required or
  q1fs's public-but-not-production-called helpers warn again even though `q1fs/blood-lint.json` has it.
  `blood run -- ...` from `engine/` still starts `bqengine.main`; `blood run q1fs.main -- ...` in
  `q1fs/` still runs the pilot demo.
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
- Other lanes editing `q1fs/phys.blood` / `q1fs/bsp.blood` or `qc/` can transiently break the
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

- `engine/package.blood` deps: `q1fs` (../q1fs), `bqgame` (../game), `q1qc` (../qc). `game/snapshot.blood`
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
- `q1fs/models.blood` gained `ModelHandle.BspModel { index }` + `ModelStore.bsp_model(id) ->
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

## Scars (blood 0.0.23, R5 fix: viewmodel rigidly attached to camera)

- Bug: `draw_viewmodel` passed raw `snap.view.angles` (Quake pitch q, positive = looking down) to
  `mdl_mesh(mdl, frame, view.origin, view.angles)`. `mdl_mesh` -> `rotation_apply(A)` computes
  `Rz(yaw) * Ry(-pitch) * Rx(roll)` (entity_models.blood:199), so the viewmodel got `Rz(y) * Ry(-q)`.
  The camera uses `Camera.pitch = -q` (positive up) and `look_at_matrix` rows `r, u, -f` with
  `f = (cos c cos y, cos c sin y, sin c)` (render.blood:131-191); the world rotation that keeps the
  model fixed in camera space is `Rz(y) * Ry(-camera_pitch) = Rz(y) * Ry(q)` — the opposite pitch sign
  from what was passed. Quake does this via `CalcGunAngle`: `viewent.angles[PITCH] =
  -(viewangles[PITCH] + pitch)` (view.c:750-751) before `R_RotateForEntity` does
  `glRotatef(-angles[0], 0, 1, 0)` (gl_rmain.c:126-128); the viewent pitch negation is exactly what
  makes the gun rigid. Net effect was the weapon pitching the wrong way relative to the camera
  ("pivots around the gun vertically").
- Fix: `pub fn viewmodel_angles(view: ViewState) -> [f32; 3]` = `[-view.angles[0], view.angles[1], 0.0]`
  in play.blood; `draw_viewmodel` calls `mdl_mesh(mdl, vm.frame, view.origin, viewmodel_angles(view))`.
  Roll is zeroed because the engine camera ignores roll (snapshot roll is not applied to the camera).
  Depth-range 0..0.3 hack unchanged. Model +X maps to camera forward, +Z to camera up, +Y to -right,
  so `view_matrix * R_viewmodel` is constant for every look direction.
- Test `bqengine.viewmodel_attach` checks that identity for (pitch, yaw) cases (0/90, -55/90, 55/90,
  -80/200, 30/-40) via `camera_forward/right/up` vs `rotation_apply(viewmodel_angles(v), basis)`, plus
  that the old raw-angles pitch gives the negated forward z. `bqengine.play_look_parse` covers the new
  flag parser.
- Debug flag `--play-look "pitch,yaw"` (Quake degrees, pitch negative = up; e.g. `"-55,90"`): seeds
  `start_view` (also used by menu Restart Map), prints `play-look: pitch=.. yaw=.. (Quake degrees)`.
  Malformed value prints a warning and keeps spawn facing. `print_play_look` uses `try { parse_f64()? }
  catch { std.Malformed { .. } => .None }`.
- Verified on Xvfb :99 (deterministic; e1m1, 1024x768): `/tmp/opencode/bq_vm_up.png` (pitch -55, ceiling),
  `/tmp/opencode/bq_vm_flat.png` (0, corridor), `/tmp/opencode/bq_vm_down.png` (pitch +55, floor): the
  world tilts (559k-597k of 786k px differ) while the gun silhouette (barrel tip at y~608 down to the
  bottom) is exact-pixel-identical across all three (15,490 identical px in the gun box; pitch shots
  match exactly because `alias_shade` depends only on yaw). Yaw 90 vs 180: gun box luminance correlation
  0.947 at shift (0,0) vs 0.145 for unrelated content (residual is by-design yaw-dependent shading, not
  motion). `--frames 60 --play-input "walk=20"` on DISPLAY=:0 still plays (view moved, glGetError 0).

## Scars (blood 0.0.23, R5 engine lane: sound, HUD, main menu/skill, changelevel)

- Files: `sound.blood` (SDL queued audio + software mixer, WAV decode, spatial gain/pan, tests),
  `hud.blood` (gfx.wad QPIC/conchars loading, crosshair + sbar drawing, tests), `menu.blood` rewritten
  as generic `draw_menu(font_tex, kind, selected, sw, sh, mesh)` with `MENU_PAUSE=0/MENU_MAIN=1/
  MENU_SKILL=2`, `menu_count/menu_label/menu_subtitle/menu_move`, `SKILL_COUNT=4`; `play.blood` screen
  state machine + audio feed + HUD + changelevel + sprite frames; `window.blood` audio FFI + options.
- Audio FFI lives in the `Sdl` service in `window.blood`: `SdlAudioSpec` `@repr(C)` (`freq i32, format
  u16, channels u8, silence u8, samples u16, padding u16, size u32, callback u64, userdata u64` — 32
  bytes; format is `AUDIO_S16SYS = 0x8010`, obtained `format=32784`), `AudioDevice { device u32, freq,
  channels, format, samples i32 }`; externs `open_audio_device(device Option<Ptr<()>>, iscapture,
  desired, mut obtained, allowed) -> u32`, `pause_audio_device(dev, pause_on)`,
  `close_audio_device(dev)`, `queue_audio(dev, @ptr data [i16], num_bytes)`, `get_queued_audio_size`,
  `clear_queued_audio`, `init_subsystem(flags)`, const `SDL_INIT_AUDIO=0x10`.
  **`SDL_Init` in window.blood only inits VIDEO (0x20)** — `audio_open()` must call
  `Sdl.init_subsystem(SDL_INIT_AUDIO)` first or `SDL_OpenAudioDevice` fails with "Audio subsystem is
  not initialized" (device 0 -> `audio: unavailable (...)` and queueing stays off). Open with NULL
  callback (`callback: 0`) for SDL_QueueAudio mode, desired 44100/S16SYS/stereo/1024 samples, allowed
  changes 0; `SDL_PauseAudioDevice(dev, 0)` unpauses; `audio_ready()` requires format == 0x8010 and
  channels == 2 (else prints `audio: opened but unsupported format ...; queueing disabled` and mixes
  for nothing). `--mute` skips `SDL_OpenAudioDevice`, skips event processing and prints
  `audio: muted (--mute)`. Summary line:
  `sound: events=N started=N voices_active=N decoded=N failed=N decoded_bytes=N mixed_frames=N
  queued_bytes=N audio=on|muted|unavailable|format-mismatch`.
- Mixer (`SoundMixer`): 24 voices (`SOUND_MAX_VOICES`), decoded clip cache parallel to
  `game.srv.sound_data` (reset when length mismatches / on restart/new game/changelevel; entries 0
  undecoded, 1 ok, 2 failed), lazy decode on first event; one-shot voices replaced when same
  nonzero `ent`+`channel`; ambient events (`ev.ambient`) become looping voices keyed by sound index
  (duplicates ignored, not panned, gain = volume); round-robin voice steal. Mix 1 frame = dt * device
  freq (`mix_frac` accumulator, clamp `SOUND_MAX_FRAMES_PER_TICK=4096`), only when
  `SDL_GetQueuedAudioSize <= freq*4*150/1000` (~150 ms), queue via `SDL_QueueAudio`; silence is mixed
  when nothing is active so the device keeps cadence. Spatial math: range = attenuation * 1000,
  `falloff = clamp(1 - dist/range, 0, 1)`, `gain = volume * falloff^2`; attenuation <= 0 => volume
  both channels; pan = dot(dir, listener_right) with right = (sin yaw, -cos yaw, 0) from snapshot
  view yaw (Quake degrees); equal-power split. Tests: `wav_decode` (8-bit mono 22050 -> stereo S16 at
  44100 resample, 16-bit stereo passthrough, malformed, 24-bit reject), `sound_gains_pan_falloff`,
  `mixer_voices` (counters, one-shot ends after clip, ambient loops + dedupe, bad sound index).
- WAV decode (`decode_wav(bytes, out_freq)`): RIFF/WAVE check, iterate chunks from offset 12
  (word-aligned step = size + size&1), finds `fmt ` (tag 1 PCM only, channels, rate, bits 8/16) and
  first `data`; linear interpolation resample `out_frames = round(src * out_freq / rate)`; 8-bit
  `(b - 128) * 256`; mono duplicated; anything malformed -> `SoundClip { frames: 0, data: [] }`
  (never traps). Real e1m1 sounds decode: 7 clips, 844,176 bytes, 0 failures on the scripted run.
- gfx.wad QPIC layout: `u32 width @0, u32 height @4`, then `w*h` palette indices (no size field, no
  padding); transparency = index 255 (num_*/anum_* 24x24 have 307 transparent px each; sbar 320x24,
  face1..5 24x24 have none); `conchars` is raw 128x128 with index 0 transparent (8813 px). `hud_lump`
  scans `wad.lumps()` with `q1fs.cleanup_name(name)` (lump names are uppercase; do NOT rely on
  `get_lump_name` error arms). `load_hud(fs, palette)` returns `Hud { font_tex, sbar_tex,
  num_tex [u32;10], anum_tex [u32;10], face_tex [u32;5], loaded }`; missing gfx.wad -> `loaded=false`
  and all texture 0 (HUD draws nothing, fine). `hud_texture_ids` lists them for cleanup at loop exit.
- HUD draw (`draw_hud(hud, health, armor, ammo, sw, sh)`): own `begin_2d_overlay`/`end_2d_overlay`;
  crosshair = 4 white alpha-0.7 solid quads around the centre (gap `0.7*th`, arm `max(0.009*sh, 4px)`,
  thickness `max(0.0026*sh, 1.5px)`); sbar scaled by `scale = sw / 320` pinned to screen bottom
  (`bar_y = sh - 24*scale`); face at native x=112 chosen by `hud_face_tier(health)` (>80:0, >60:1,
  >40:2, >20:3 else 4 -> face1..5); digits are 24x24 sprites right-aligned in 3-digit fields:
  health x=136 (anum red when <=25), armor x=24 (drawn only when armor > 0), ammo x=248 (anum red
  when <=10), no leading zeros, clamp 0..999. Quake sbar.c reference. Test `hud_math` covers tiers.
- Fixed-size arrays have NO `.view_of()`: helpers taking `[u32; 10]`/`[u32; 5]` take the fixed array
  type directly (`count_nonzero10/5` in play.blood). `.len()` on `Vec`/`str` already returns u64 (don't
  `.to_u64()` it). `let x = ...` locals mutate without `let mut`; `for v in mut m.voices { v.field = }`
  iterates elements directly (indexed `m.voices[i].f =` trips `indexed_for_mut` advice).
- Menus: `menu_count/menu_label`: PAUSE 5 (Resume, Restart Map, Main Menu, Fullscreen, Quit), MAIN 3
  (New Game, Fullscreen, Quit), SKILL 4 (Easy, Medium, Hard, Nightmare -> skill 0..3). Screen ids
  reuse the menu kind (`MENU_PAUSE=0, MENU_MAIN=1, MENU_SKILL=2`) plus `SCREEN_GAME=4`; `menu_open_text`
  prints `menu=closed|pause|main|skill`. Deferred actions in `run_play` after the SDL loop:
  `ACT_RESUME/RESTART/FULLSCREEN/QUIT/MAIN_MENU/BACK_MAIN/NEW_GAME/START_SKILL`; `menu_enter(kind,
  sel)` maps Enter; Up/Down wrap via `menu_move`; Esc: pause->resume, skill->main, main->no-op.
  Interactive default (`frames==0 && play_input=="" && menu_at==0`) or `--main-menu` starts in
  MENU_MAIN (prints `menu: starting at main menu (...)`), relative mouse off; New Game -> skill
  submenu (selection preselects Medium=1) -> `bqgame.load_game_skill(target, level, skill)`;
  prints `play: new game skill=<n> (<level>)`. Scripted runs (`--play-input`, `--frames`,
  `--menu-at`) still start in-game with no menu. New flags: `--main-menu`, `--mute`,
  `--changelevel-to MAP --changelevel-after N` (debug). Screenshots: `/tmp/opencode/bq_mainmenu.png`
  (`--frames 400 --main-menu`), `/tmp/opencode/bq_skill.png` (Return from main menu),
  `/tmp/opencode/bq_pause.png`, `/tmp/opencode/bq_hud.png` (scripted 400 frames).
- Changelevel: after `game.step`, `game.srv.take_pending_changelevel() -> Option<str>` (game's
  `HostOps.changelevel` stores the chosen map; `qc` `changelevel` builtin calls it) or the debug hook
  when `presented >= changelevel_after`; engine then frees play+scene GL textures
  (`clear_play_textures(mut pr)` + scene.texture_ids), `load_play_geometry(target, map_file_for(
  level_name_for(next)))`, `bqgame.load_game_skill(target, next_level, cur_skill)` (same skill),
  fresh `Snapshot`, `mixer.reset(sound_data.len())`, `log_seen = 0`, `view_angles = start_view` (new
  map spawn / `--play-look`), prints `play: changelevel -> <next_level>`. Verified with
  `--frames 200 --changelevel-to e1m2 --changelevel-after 90`: e1m2 loads (snapshot 101 = brush 34 /
  bsp 38 / alias 29), player log repeats, ambient loop voice active, glGetError 0.
- Sprite frames: `sprite_frame_index(spr, re.frame) = re.frame % q1fs.Spr.frame_count(spr)` (single
  frame indexing, image 0 of the frame; group entries not flattened). `sprite_tex` cache key is now
  `"s<id>#<fi>"`; billboard rect/origin use the same frame index.
- Verification (real repo, game lane's contract landed: `SoundEvent`, `srv.sounds`/`sound_data`,
  `load_game_skill`, `take_pending_changelevel`, Snapshot armor/items/weaponframe, BspModel pickups
  wired -> snapshot brush 29 / bsp 20 / alias 29 / placeholder 0): `--frames 400 --play-input
  "walk=120,jump=8,fire=20"` -> `audio: opened freq=44100 channels=2 format=32784 samples=1024`,
  `sound: events=8 started=7 voices_active=0 decoded=7 failed=0 decoded_bytes=844176
  mixed_frames=147338 queued_bytes=589352 audio=on`, ammo 25->24, glGetError 0, 118 fps.
  `--menu-at 30 --toggle-fullscreen-after 60` -> pause menu + 1024x768->1920x1080 still work; `--mute`
  -> events 0, audio=muted; `--freefly`/`--demo-triangle` unchanged. Workspace: check ok, lint 0,
  tests 166/166. Menu navigation driven with `python3-Xlib` XTest (`/tmp/opencode/bqkey.py`:
  set_input_focus on the xwininfo window then fake_input KeyPress/KeyRelease; keys "Return", "Down",
  "Escape"): default interactive run -> main menu -> Return -> skill -> Return -> `play: new game
  skill=1` -> Esc -> pause -> Down Down Return -> main menu -> Down Down -> Quit, exit 0.

## Scars (blood 0.0.23, R7: temp effects/particles, bob/kick, save/load, test monitor)

- Files: `fx.blood` (new: `FxState`/`FxParticle`/`FxBeam`, r_part.c spawners + movement,
  `draw_fx`, `calc_bob`/`view_bob`/`viewmodel_bob_origin`, tests); `play.blood` (fx consume/advance
  per frame, debug `--fx-demo`, quicksave/quickload `do_save`/`do_load`, F5/F9, 7-item pause menu,
  bob on camera + viewmodel, summary lines `fx:` and `play feel:`); `menu.blood` (pause 7 items);
  `window.blood` (`--window-pos x,y`, `Sdl.set_window_position`, `--fx-demo`, `--save-at`,
  `--load-at`); game contract used unqualified: `TempEffect`/`TempEnt`/`Particle`, `Server.tempents`/
  `particles`, `Snapshot.speed`/`onground`, `bqgame.Game.save_bytes`, `bqgame.load_game_saved`.
- Event intake: `Game.step` clears `tempents`/`particles` at the START of the step; engine consumes
  once right after boot (worldspawn events) and once after every step, then `fx.advance(dt)`.
  (A mirror whose `Game.step` lacks those clears re-consumes the same events every frame: fx-demo
  showed `tempents=1680` on a 300-frame run until the mirror stub cleared them — with real
  clearing: `tempents=6 particle_events=1 spawned=3024 beams=1`.)
- `TempEffect` -> cl_tent.c effect (C constants mirrored exactly, rand via xorshift64 `FxState.rng`):
  Explosion = R_ParticleExplosion (1024; half pt_explode ramp1 `6f 6d 6b 69 67 65 63 61` / half
  pt_explode2 ramp2 `6f 6e 6d 6c 6b 6a 68 66`, ramp=rand&3, org ±16, vel ±256, die +5, killed by
  ramp >= 8 with ramp += dt*10 / dt*15); Tarexplosion = R_BlobExplosion (1024; blob 66..71 /
  blob2 150..155, die 1+(rand&8)*0.05); LavaSplash = 32x32 ring (colour 224..231, die 2+(rand&31)*.02,
  dir (j*8, i*8, 256)+jitter normalised, vel 50+rand&63); Teleport = i,j -16..16 step 4, k -24..32
  step 4 = 896 (colour 7..14, die 0.2+(rand&7)*.02; zero-length dir guarded); WizSpike
  R_RunParticleEffect(20, 30), KnightSpike (226, 20), Spike (0, 10), SuperSpike (0, 20), Gunshot
  (0, 20): pt_slowgrav, colour `(c & ~7) + rand&7`, die 0.1*(rand%5), org ±8, vel dir*15;
  Lightning = beam origin..origin2 alive `FX_BEAM_LIFE = 0.2` s (CL_ParseBeam endtime), drawn as two
  camera-facing ribbons (3.0 half-width halo alpha .35, 1.0 core alpha .95, additive);
  Blood = two blob bursts 512 each: origin pt_blob 66..71 + origin2 pt_blob2 150..155 (origin if
  origin2 == origin). Host `Particle` = R_ParseParticleEffect: count 255 -> 1024 explosion else
  `count` pt_slowgrav via dir*15. `TempEnt.count`/`frame` ignored (id1 progs writes 0; game comment:
  count = TE_GUNSHOT/TE_BLOOD byte, frame = 2nd byte of two-byte variants); no tempent sprites in
  WinQuake cl_tent (lightning is `progs/bolt*.mdl` there -> our quad ribbon instead).
- Particle sim mirrors R_DrawParticles: org += vel*dt first; grav = dt*800*0.05; dvel = 4*dt;
  explode vel *= 1+dvel, explode2 vel *= 1-dt, blob vel *= 1+dvel, blob2 xy vel *= 1-dvel, all
  `vel.z -= grav`; slowgrav only grav. Cap `FX_MAX_PARTICLES = 4096` (dropped counter); dead
  (`die < time`) pruned by in-place compaction (`fx.particles[w] = p; len shrink via pop() ?? dummy`).
  Rendering: `draw_fx(fx, pr.palette, camera)` runs after entities and before the viewmodel: immediate
  mode `Gl.begin(GL_TRIANGLES)` + `Gl.disable(GL_TEXTURE_2D)` + blend SRC_ALPHA/ONE under LEQUAL depth;
  particles are camera-facing squares centred at org, half-size `max(0.08, dist*0.0035)` (≈3.5 px
  at any depth), palette colour alpha 0.85. Beams: side = normalize(cross(seg, a->camera)).
- Bob (view.c V_CalcBob): `BOB_SPEED=0.02`, `BOB_CYCLE=0.6` (WinQuake view.c default — the task text
  said 0.8, source says 0.6), `BOB_UP=0.5`; cycle = t - trunc(t/0.6)*0.6, phase warped at bobup,
  `bob = speed*0.02`, `bob*0.3 + bob*0.7*sin(phase)`, clamp -7..4. `view_bob(t, speed, onground)` is
  0 unless onground && speed > 0 (snapshot.speed = horizontal speed; snapshot.onground = FL_ONGROUND).
  `bob_time` advances only in SCREEN_GAME (frozen in menus), reset on new game/restart/load/
  changelevel. Camera z += bob; viewmodel origin = eye + forward*bob*0.4, z += bob
  (`viewmodel_bob_origin`, V_CalcRefdef); drawn with `viewmodel_angles` as before. Roll (V_CalcRoll)
  skipped: snapshot has no lateral velocity; glow/idle sway (v_idlescale) skipped. Entity
  interpolation: none (vanilla WinQuake has none). Dlights: none. Gun-angle lag (CalcGunAngle) not
  implemented (WinQuake's own formula collapses to 0). Weapon kick = server punchangle already in
  `snap.view.angles`: `play feel: bob_max=.. pitch_min=.. pitch_max=..` shows pitch dipping to -2
  on fire.
- Save/load: `SAVE_PATH = "quicksave.bqs"` relative to the engine's working directory
  (`std.sys.Fs.write/read/exists`). `do_save` = `bqgame.Game.save_bytes(game)` + write (failure
  prints `save: failed ...`, no abort); `do_load` = exists/read + `bqgame.load_game_saved(target,
  level, cur_skill, data.view_of())` inside `try { .. } catch { _ => eprintln + .None }` (catches
  game `SaveError` and every load error: prints `load: failed (quicksave.bqs unreadable or
  corrupt, N bytes)`, never traps). Prints `save: wrote quicksave.bqs (N bytes)`, `save: at frame F
  view ...`, `load: restored quicksave.bqs (N bytes)`, `load: view x.. y.. z.. health.. ammo.. time..`.
  After a successful load: `clear_play_textures`, replace `game`, fresh Snapshot, `mixer.reset`,
  `fx.reset` + consume boot events, `log_seen = 0` + drain, `view_angles = [snap.view.angles[0],
  snap.view.angles[1], 0]` (saved v_angle; NOT start_view), keys/impulse cleared, `bob_time = 0`,
  screen = SCREEN_GAME + `grab_mouse()`. Loaded game keeps its saved velocity, so the player slides
  to a stop after load (we saw −130 → −101 while falling). Hotkeys F5 (SDL scancode 62) save, F9
  (66) load in play; pause menu 7 items: 0 Resume, 1 Save Game, 2 Load Game, 3 Restart Map,
  4 Fullscreen, 5 Main Menu, 6 Quit (ACT_SAVE=9, ACT_LOAD=10; Save stays in the menu, Load resumes
  play on success, stays in menu on failure). `menu_enter` is now `pub` (testable). Debug hooks:
  `--save-at N` / `--load-at N` set pending ACT_SAVE/ACT_LOAD in the event phase (same code path
  as the keys).
- `--fx-demo` (play): at `presented >= 20` pushes into `game.srv.tempents`/`particles` (so it uses
  the real consume path): Explosion, LavaSplash, Teleport, Gunshot, WizSpike, Lightning + one host
  Particle(30) 70-230 units ahead => 3024 particles + 1 beam (under the 4096 cap). Screenshot
  `/tmp/opencode/bq_fx.png` (beam + white teleport ring + orange explosion sparks + HUD);
  `/tmp/opencode/bq_pause7.png` (7-item pause menu); `/tmp/opencode/bq_hud.png` / `bq_mainmenu.png`
  still from R5.
- Verification (real repo, game contract landed: game/save.blood etc.): workspace `blood check` ok,
  tests 169/169, engine tests 24/24, `blood lint` clean for engine (one game/save.blood
  `unsafe_text_push_byte` warning from the game lane), `blood build` ok. Scripted
  `--frames 400 --play-input "walk=120,jump=8,fire=20"` (Xvfb :99): view end (480, 31.16, 46.02),
  ammo 24, `fx: tempents=6 particle_events=0 spawned=120 dropped=0 max_alive=120 beams=0`,
  `play feel: bob_max=3.9998 pitch_min=-2.0 pitch_max=0.0 bob_time=3.813`, sound events 8/7,
  glGetError 0. Save/load hooks `--play-input "walk=150,jump=8,fire=20" --save-at 120 --load-at 180`:
  save 609,791 bytes at view (480, 32.445, 46.031, ammo 25) and `load: view` identical after load
  (ammo back to 25, time 2.988), then slides 38 units on saved momentum; glGetError 0.
  XTest on the Omen monitor (`/tmp/opencode/bqkey2.py`, keys F5/F9/Esc/Down/Return, window at
  x=3844,y=36): F5 save → hold W → F9 load returns to exact saved view; pause Save Game/Load Game
  items work; Esc → 5×Down → Main Menu → Quit exits 0 (menu=main, glGetError 0).

## Test monitor rule (R7 amendment): use DP-3 (+3840+0), never disturb DP-5

- The user's game runs on the PRIMARY monitor **DP-5 at +0+0** (1920x1080). Three monitors on
  `DISPLAY=:0`: DP-5 +0+0, HDMI-0 +1920+0, **DP-3 +3840+0** (HP Omen, 1920x1080) — `xrandr
  --listmonitors`. NEVER open windows, fullscreen, screenshots or clicks on DP-5/HDMI-0.
- `--window-pos x,y` (e.g. `--window-pos 3840,0`) parses `x,y` and calls
  `Sdl.set_window_position` (`SDL_SetWindowPosition`) right after `SDL_CreateWindow`; prints
  `window pos: x=3840 y=0 (rc=0)`. SDL desktop fullscreen then lands on that monitor: verified
  `xwininfo -id $WID`: windowed client `Absolute upper-left X: 3844 Y: 36` (WM frame at 3840,0,
  1024x768); `--fullscreen` → `X: 3840 Y: 0 1920x1080` (not 0..1919). `parse_window_pos` test in
  `options_args`. Only use `--window-pos` for tests; the default position is unchanged for users.
- Geometry race: the window can exist for a moment at its default position before
  SetWindowPosition/WM reparent takes effect — poll `xwininfo -id $WID` until `Absolute upper-left
  X >= 3840` before capturing or judging; don't trust a single early read.
- Screenshots on `DISPLAY=:0` are UNRELIABLE: `import -window <id>` (XGetImage) on an NVIDIA
  direct-rendered GL window sometimes returns another window's pixels (we captured the user's 3D
  game at 3844,36 once) or truncated/garbage PNGs. Do visual screenshots on **Xvfb :99** (llvmpipe,
  deterministic, touches no physical monitor: `Xvfb :99 -screen 0 1280x1024x24 +extension GLX`,
  `DISPLAY=:99`), and use `:0` + `--window-pos 3840,0` for geometry/fullscreen/key/log checks only.
- Capture loops: wrap every `import` in `timeout 2` — if the window id changes (run ended), a bare
  `import -window <id>` waits for an interactive click while holding the X server grab and blocks
  every other X client on that display (including later engine runs); check `ps` and kill stuck
  `import` processes if a run seems hung. Capture timing on Xvfb: ~55-65 fps, `--fx-demo` at frame
  20 -> grab shots back-to-back (~0.1 s apart) right after the window appears; the 0.2 s lightning
  beam needs an early shot.
- XTest driving: `/tmp/opencode/bqkey2.py` (extends bqkey.py with `--match-x 3840` geometry filter,
  `tap NAME`, `hold NAME SECS`, `sleep S`, `geom`): `set_input_focus` on the geometry-verified
  window, `Xlib.ext.xtest.fake_input` key press/release; works for F5/F9/Esc/Down/Return etc.

## Scars (blood 0.0.23, R7b: console, Options/settings, net stub, debug overlay)

- Files: `console.blood` (new: `Console` state, TEXTINPUT editing, history, scrollback cap 64, `split_command`, `draw_console`); `settings.blood` (new: `Settings`, `bloodquake.cfg` load/save, `fmt_sens`, `clamp_sens`, `look_delta`, tests); `net.blood` (new: networking STUB — `NetMode`, `NetConfig`, `parse_host_port`, `net_config`, `net_mode_text`, `net_init/net_shutdown/net_send_usercmd/net_poll/net_available`, `net_stub_line`, `net_status_line`, module doc describing the intended seam); `debug.blood` (new: F3 overlay — `overlay_cycle`, `PerfStats`, `DebugInfo`, `overlay_lines`, `draw_debug_overlay`, `fmt0/1/2`, tests); `menu.blood` (`MENU_OPTIONS=3`, pause 8 / main 4 / options 4 items, `options_value`/`menu_row_label`, `append_text_2d_rgb`); `window.blood` (`Sdl.start_text_input/stop_text_input`, `SDL_TEXTINPUT=0x303`, `--console-cmd`, `--debug-overlay`, `--listen [port]`, `--connect host[:port]`, `--net-status`); `play.blood` (console state/keys/exec, options actions, look_delta, perf timers + overlay draw, settings persistence, summary lines).
- Console input: SDL2 `SDL_TextInputEvent` is `{u32 type; u32 timestamp; u32 windowID; char text[32];}` -> text bytes at event byte **12**..44 (the task's "byte 8" was wrong: windowID sits at 8). `SDL_TEXTINPUT = 0x303`. Add Sdl bindings `start_text_input/stop_text_input`; START on open, STOP on close. Character keys still emit SDL_KEYDOWN too — in the console only handle control scancodes (GRAVE 53 close, ESCAPE 41 close, BACKSPACE 42, RETURN 40 / KP_ENTER 88 run, UP 82 / DOWN 81 history), characters come from TEXTINPUT only (printable ASCII 32..126). Gotchas found by XTest: (1) SDL also emits a TEXTINPUT for the grave/tilde key that opens the console — set `console_swallow_text` on open and swallow the first TEXTINPUT if it is exactly "`" or "~"; (2) the TEXTINPUT of the closing grave arrives BEFORE its KEYDOWN (while the console is still open) and lands in `input` — clear `console.input` on BOTH open and close (otherwise the next open starts with "`"); (3) keep key sequences shorter than the `--frames N` budget on Xvfb (1500 frames ~ 25 s at ~60 fps; a 30-key XTest script is ~10 s) or the run ends mid-typing.
- Console is its own state `console.open` (not a `screen` value): open only from SCREEN_GAME via grave (` down !repeat: open, clear input, swallow flag, StartTextInput, keys cleared, relative mouse off, prints `console: [open]`; first open prints the banner "BloodQuake console - type 'help' for commands" — ASCII only, the conchars font has no em dash, a UTF-8 em dash draws 3 atlas glyphs). Event routing order in run_play: fullscreen toggle -> F3 overlay -> console keys -> gameplay keys -> menu keys; LMB and mouse motion are ignored while the console is open; the playing block is `screen == SCREEN_GAME && !console.open` (game paused, bob 0, fx frozen). Close via grave/Esc, or a map/restart command (sets `console_want_close`): close block stops text input, clears input, `grab_mouse()`, `first_frame = true`, prints `console: [close]`. Drawing: `draw_console` = bottom-half black alpha 0.72 + lighter input bar, last 8 scrollback lines, `] ` prompt + input + solid cursor block, conchars scale 2.0 (16 px/char -> max ~63 chars at 1024 wide; keep lines short — help is 3 lines).
- Console commands (engine dispatcher in play.blood, head lowercased by `split_command`): `map <name>` and `restart` set `game.srv.pending_changelevel = .Some(...)` (pub field; the normal post-step changelevel block reloads geometry+game and prints `play: changelevel -> <map>`; console closes so the playing branch runs that frame) — `restart` therefore prints `play: changelevel -> <current>` after `console: restarting <level>`; `quit`/`exit` -> pending ACT_QUIT; `fullscreen` -> ACT_FULLSCREEN; `save`/`load` -> pending ACT_SAVE/ACT_LOAD (load closes the console on success); `sensitivity <v>`/`m_sensitivity <v>` -> `clamp_sens`, saves cfg, prints `sensitivity = 1.20`; `invertmouse`/`invert` -> toggle + save; `clear`; `help`/`cmdlist`; everything else -> `game.console_command(line)` (method call on the mutable local `game`; `""` = handled silently, logged as `console: <no output>`). Console execution block runs AFTER the debug hooks and BEFORE pending resolution, from a `console_exec: str` set either by the interactive Enter or by the `--console-cmd "cmd1,cmd2"` queue (one command per frame from frame 2, only while `screen == SCREEN_GAME && !console.open`; interactive default menu start is skipped when `--console-cmd` is set). Scrollback mirrors to the run log as `console: ...` lines (`console: > <line>` echoed before running, `console: [open]/[close]`); the summary appends `console: commands=N history=N lines=N open=bool`. Real game results seen: `god` -> `godmode ON`, `give health` -> health 125, `kill` -> log `player suicides`, `noclip` -> `noclip ON`, `foo` -> `unknown command: foo`. Game quirk: `give shells` adds `ammo_shells` but the HUD `currentammo` only refreshes when the QC weapon code runs (original Quake behaviour); `give health` shows at once.
- Settings (`settings.blood`): `bloodquake.cfg` in the engine's working directory, text `sensitivity=1.00\ninvertmouse=0|1\n` (parses `sensitivity`/`m_sensitivity`, `invertmouse`/`invert` with 1/0/true/false/on/off; `#` comments; bad/missing file -> defaults silently). `load_settings() -> Settings` (needs std.sys.Fs); `save_settings(s) -> bool` (write_text needs `?` inside the try so IoError is caught). `std.f32` has no floor/sin: `fmt_sens`/`fmt1`/`fmt2` round via `(v*100 + 0.5).to_i64()`; `fmt_fixed` prints `n/100`, `.`, zero-padded `n%100`. `LOOK_DEG_PER_PX=0.15` moved from play.blood to settings.blood; `look_delta(settings, dx, dy) -> (d_pitch, d_yaw)` = `(dy*k*sign, -dx*k)` with `k = 0.15*sens`, sign -1 when invert. Sens range 0.05..2.0 step 0.05 (clamped + rounded to hundredths). Log lines: `settings: sensitivity=1.00 invertmouse=false (defaults|bloodquake.cfg)` at startup, `settings: ... (saved=true|false)` on every change (saved immediately), `settings end: ...` at exit.
- Menus: `MENU_OPTIONS = 3` (screen id == menu kind). Pause 8: 0 Resume, 1 Save Game, 2 Load Game, 3 Restart Map, 4 Options, 5 Fullscreen, 6 Main Menu, 7 Quit. Main 4: 0 New Game, 1 Options, 2 Fullscreen, 3 Quit. Options 4: 0 Mouse Sensitivity, 1 Invert Mouse Y, 2 Fullscreen, 3 Back — `menu_row_label` appends `: <value>` via `options_value` ("1.00", "On"/"Off"); Left (scancode 80) = ACT_OPT_DEC, Right (79) = ACT_OPT_INC (sens -/+ 0.05 on row 0, toggle invert on row 1), Enter on row 0 = ACT_NONE, row 1 = ACT_OPT_INVERT, row 2 = ACT_FULLSCREEN, row 3 = ACT_OPT_BACK; Esc in options = ACT_OPT_BACK. `ACT_OPEN_OPTIONS` remembers `options_back` (pause or main). `draw_menu(font_tex, kind, selected, sw, sh, sens, invert, mesh)`.
- Net stub: `--net-status` prints `networking: stub (single-player only)` and exits 0; `--listen [PORT]` / `--connect HOST[:PORT]` print `networking: STUB — Quake protocol netplay is not implemented yet in this Blood build; single-player only` plus `networking: requested listen *:26000 — ignored, single-player only` (or `connect addr:port`) and exit 1 — handled in `run()` right after `--help`, before SDL_Init. `--listen` only consumes the next arg as a port when it parses as 1..65535 (so `--listen id1` keeps `id1` as target). Port default 26000; `net_config(listen, listen_port, connect)` treats 0 as default and falls back to `address=connect` with default port when `parse_host_port` rejects it.
- Debug overlay (F3, scancode 60; `--debug-overlay` starts on compact): page state lives in run_play (`overlay_page`: OFF 0 -> COMPACT 1 -> FULL 2 -> OFF via `overlay_cycle`), toggled in the event loop right after the fullscreen check so it works in every screen and never reaches gameplay/console input. `std.perf.now_ns()` timers per frame: `game.step`, `fill_snapshot`+`drain_logs`, draw (`begin_frame_3d` .. overlay/console), `gl_swap_window`; `PerfStats.sample` EMA k=0.08 + instant fps. `overlay_lines(page, DebugInfo)` = 13 compact lines (header, fps, us/frame, drawable/fullscreen/screen/console, pos/ang/spd/gnd, hp/armor/ammo/weapon/wframe/vmframe, map/skill/time/faulted/qc_errors, snapshot counts + edicts (`game.vm.num_edicts`), drawn + models/version, fx alive/max/spawned/dropped, fx tempents/particles/beams, audio state/voices/events/started/decoded/queued, sens/invert); FULL adds 3 (GL version|renderer, world textures/batches/verts/tris/tex ids, stats frames/calls/thinks/touches/impacts). Nonzero glGetError inserts a red `!! GL ERROR <n>` line (header stays line 0; red = `overlay_line_is_error` lines starting "!!" drawn via `append_text_2d_rgb`). `draw_debug_overlay`: per-line black quad alpha 0.55 then one conchars mesh at scale 2.0, top-left (8,8). DebugInfo holds non-Copy `str` fields (`map`, `gl_version`, `gl_renderer`, `audio_state`) — `.clone()` them in the literal or they get moved out of the loop locals. glGetError is polled only while the overlay is visible and latched (`gl_err_latched`, first nonzero) so the end-of-run `glGetError:` summary still reports it (`max(end_check, latched)`). Always-on summary line: `perf: fps=.. frame_ms=.. game_us=.. snap_us=.. draw_us=.. swap_us=.. other_us=..`.
- Verified (real repo, `game/console.blood` landed): workspace `blood check` ok, lint 0, tests 184/184, engine 30/30, build ok. Xvfb :99 perf (`--frames 300 --play-input "walk=120,jump=8,fire=20"`): overlay off 106.5/108.2 fps (frame 9.4/9.3 ms; draw 6.57-6.72 ms, game 0.10 ms, snap 0.013 ms, swap 2.56 ms); compact 95.5/109.0 fps (frame 10.5/9.2 ms, draw 6.48-7.15 ms) -> no meaningful drop beyond Xvfb noise. Overlay sample (compact, mid-run): `FPS 99.8 (NOW 98.9) FRAME 10.07 MS VSYNC=TRUE / US/FRAME GAME 88 SNAP 11 DRAW 6964 SWAP 2986 OTHER 23 / DRAWABLE 1024X768 FULLSCREEN=FALSE SCREEN=CLOSED CONSOLE=FALSE / POS 480.0 -75.9 108.3 ANG 0.0 90.0 SPD 194.2 GND=FALSE / HP 100 ARMOR 0 AMMO 24 WEAPON 1 WFRAME 4 VMFRAME 4 / MAP E1M1 SKILL 1 TIME 2.47 FAULTED=FALSE QC_ERRORS 0 / SNAPSHOT 78 B29 BSP20 AL29 SP0 PH0 EDICTS 165 / DRAWN 29/20/29/0 PH0 MODELS 100 V100 / FX ALIVE 22 MAX 120 SPAWNED 120 DROPPED 0 / FX TEMPENTS 6 PARTICLES 0 BEAMS 0 / AUDIO ON VOICES 2/24 EV 7 START 6 DEC 6 Q 7864B / SENS 1.00 INVERT=FALSE`. Full page adds `GL 4.6 (Compatibility Profile) Mesa 26.1.6-... llvmpipe ...`, `WORLD TEX 81 BAT 60 VERTS 44256 TRIS 14752 IDS 81`, `STATS FRAMES 181 CALLS 1004 THINKS 383 TOUCHES 77 IMPACTS 201`. F3 cycle confirmed by screenshot sizes (compact 404479 B, full 402738 B, off = 393813 B base), pause menu shows 8 items, `--fx-demo --debug-overlay` works (`fx: ... spawned=3024 beams=1`, glGetError 0). Screenshots: `/tmp/opencode/bq_debug.png` (compact), `/tmp/opencode/bq_debug_full.png` (full), `/tmp/opencode/bq_console.png`, `/tmp/opencode/bq_options.png`, `/tmp/opencode/bq_pause8.png`.
- Test monitor rule (update): **Xvfb :99 is the preferred place for ALL interactive/screenshot tests** (`Xvfb :99 -screen 0 1280x1024x24 +extension GLX`, `DISPLAY=:99`); it is deterministic, reliable for `import -window <id>` and touches no physical monitor. On `DISPLAY=:0` NEVER open windows or `import` on DP-5 (+0+0, user's game); only if a real-GL check is truly needed use `--window-pos 3840,0` (Omen DP-3 +3840+0), never `import` on :0 (XGetImage on :0 GL windows returned foreign pixels). XTest driver `/tmp/opencode/bqkey2.py` now has `type TEXT` (taps each character, space/./-//= mapped) besides `tap NAME`, `hold NAME SECS`, `sleep S`, `geom`, `--match-x MIN`; keysyms used: `grave`, `Return`, `Down`, `Up`, `Left`/`Right` (arrows sent via XTest work as scancodes in SDL), `F3`, `F5`, `F9`, `Escape`. Keep scripted key sequences shorter than the `--frames` budget, and run config/save tests in a scratch cwd (e.g. `/tmp/opencode/r7b-run`) so `bloodquake.cfg`/`quicksave.bqs` don't land in `engine/`.

## Scars (blood 0.0.23, R7c: lightmaps/mips/sky/turb, roll, mouse menus, messages, parms, tints)

- Files: `lightmap.blood` (new: `LightStyles`/`animate`, `LmFace`/`LightAtlas`/`LightmapSet`, `lm_build_set`, `fill`, `upload`, `update`, `face_uv`, `atlas_tex`, `lm_texel_at`, tests); `messages.blood` (new: `MessageState`, `split_message_lines`, `wrap_line`, `wrap_message_lines`, `consume`/`expire`, `draw_messages`, tests); `tint.blood` (new: `PowerupFlags`, `powerup_tint`/`powerup_tint_pulsed`, `draw_tint`, `status_label_names`, `status_label_rgb`, `draw_status_labels`, tests); `render.blood` (Gl + `glActiveTexture`/`glClientActiveTexture`/`glTexEnvi`/`glGenerateMipmap`, `Camera.roll` + `with_roll`, rolled `camera_right`/`camera_up`, `upload_texture_mips`/`upload_texture_linear_mips`/`upload_texture_rgba_linear`/`upload_texture_rgba_repeat`, `WVERTEX_FLOATS=10`/`push_wvertex`/`draw_lit_mesh`); `world_scene.blood` (`LitBatch`/`SkyBatch`/`TurbBatch`, `Scene` fields, `convert_world_batches`, `build_sky_textures`, `draw_sky`, `draw_turb`, `draw_world_scene`, `turb_sin_idx`, `sky_speedscale`, `sky_centroid`/`sky_bounds`/`turb_centroid`); `play.blood` (world draw via `draw_world_scene`, lightmap update, roll, mouse hover/click, messages, changelevel parms, `strafe=N` script phase, `--say-test`, tint/labels); `window.blood` (`--debug-powerups`, `--say-test`, demo scene as LitBatch, free-fly `draw_world_scene`); `menu.blood` (`MENU_ITEM_SCALE/STEP/ITEMS_Y0F`, `menu_items_y0`, `menu_item_hit`, `menu_hit_item`, `menu_click_left`, `draw_cursor`); `fx.blood` (`calc_view_roll`, `ROLL_ANGLE/ROLL_SPEED`); `debug.blood` (`DebugInfo.roll`/`lm_rebuilds`, pos line `roll`, map line `lm`).
- Multitexture: `libGL.so` exports `glActiveTexture`, `glClientActiveTexture`, `glMultiTexCoord2f`, `glGenerateMipmap` directly (nm -D); declared `fn active_texture(texture: u32) = "glActiveTexture"` etc. `draw_lit_mesh(tex0, tex1, mesh)` = 2-unit draw: unit0 base texture GL_MODULATE, unit1 lightmap atlas GL_MODULATE (chained), client arrays at stride 40 bytes: pos 0, uv0 at data[3..], uv1 at data[5..], colour at data[8..]; `Gl.client_active_texture(GL_TEXTURE1)` + `tex_coord_pointer` for the second unit; leaves unit0 active, unit1 disabled, all client arrays off so aliases/sprites/brush/overlay passes are unaffected. `tex1 == 0` skips unit1 (synthetic demo scene, no lightmap). One batch per (texture, lightmap atlas): faces spanning several atlases split at conversion (`face_uv` returns (atlas_slot, u, v)); vertices with `lm == 0xFFFFFFFF` point at the reserved white texel.
- Lightstyles (`R_AnimateLight`, r_light.c:35-53): `i = (int)(time*10)`; 64 values; empty string -> 256; else `k = i % len; value = (map[k]-'a')*22` ('m' = 264 = normal, 'z' = 550). `LightStyles.new()` starts at 264 (R_NewMap, gl_rmisc.c:384). `update(strings, time)`: `animate` returns true if any of the 64 changed -> `fill()` all face blocks + `lm_upload_pixels` each atlas (glTexImage2D 1024x1024 GL_LUMINANCE, ~1 MB per atlas; e1m1 4563 faces = 1 atlas, 138k texels, rebuilds ~5-10 Hz as style 1 flickers). e1m1 boot: style0 "m"=264, style1 flickers 264/308/... (observed rebuilds=15 in a 120-frame run). Texel formula (`R_BuildLightMap` store, gl_rsurf.c:161-223): `sum_j raw_j * value[style_j]`, `t = sum >> 7` clamp 0..255 — we store the DIRECT intensity t (GLQuake stores 255-t because it blends GL_ZERO/ONE_MINUS_SRC_COLOR; we MODULATE instead). Lightmap atlas: 1024x1024, shelf packer, 1-texel replicated gutter around every block, usable (size-2)^2, white texel at (size-1,size-1) = 255; GL_LINEAR, GL_CLAMP_TO_EDGE; multiple atlases when full (`lm_multi_atlas` test: 60x60 blocks -> 256/atlas). Atlas texture ids are appended to `Scene.texture_ids` (deleted on changelevel/free).
- Textures: world textures upload from `WorldTexture.mips` via `upload_texture_mips` (tex_image_2d per level, MIN_FILTER LINEAR_MIPMAP_LINEAR, MAG LINEAR, REPEAT) — **must set `GL_TEXTURE_MAX_LEVEL = mips.len()-1`** (0x813D): Quake miptex chains stop at 8x8, and without it GL treats the texture as mipmap-incomplete and samples WHITE (first render came out white walls with lightmap only!). Alias skins: `upload_texture_linear_mips` (level 0 + `glGenerateMipmap`, LINEAR_MIPMAP_LINEAR, REPEAT); sprites: `upload_texture_rgba_linear` (LINEAR, CLAMP_TO_EDGE, alpha test unchanged); sky layers: `upload_texture_rgba_repeat` (LINEAR, REPEAT); HUD/menu QPIC/conchars keep nearest `upload_texture_rgba`. `build_sky_textures` needs the raw `WorldTexture.rgb` **before** palette index 0 info is gone: the left half's transparent pixels are the ones expanded to RGB (0,0,0) (palette index 0 is black) -> alpha 0 with the layer's average colour.
- Sky (`R_InitSky` gl_warp.c:1034-1095, `EmitSkyPolys` gl_warp.c:231-262, R_DrawSequentialPoly sky branch gl_rsurf.c:510-525): sky texture is the texture of the first kind-1 batch (e1m1: sky4 256x128); RIGHT half (cols 128..255) = solid layer, LEFT half = cloud/alpha layer (palette 0 -> transparent) -> two 128x128 RGBA textures. Batch positions stored in `SkyBatch.pos`; per frame UV: `dir = v - camera; dir.z *= 3; len = |dir|; k = 378/len; s = (speedscale + dir.x*k)/128; t = (speedscale + dir.y*k)/128`; solid `speedscale = (realtime*8) mod 128`, alpha layer `realtime*16`, alpha drawn after solid with SRC_ALPHA/ONE_MINUS_SRC_ALPHA. `realtime` = `snap.time` in play, elapsed seconds in free-fly. In-map sky visible in e1m1 from the start courtyard at `--freefly --spawn 150,1000,40,120` looking up (bbox x -464..720, y 496..2976, z 144..240; printed as `sky centroid/bbox`).
- Turb (`SubdividePolygon`/`GL_SubdivideSurface` gl_warp.c:64-183, `EmitWaterPolys` gl_warp.c:194-223): kind-2 batches converted to `TurbBatch.verts` (x,y,z, os,ot texel uv = u*tex_w, v*tex_h) with 4-way midpoint subdivision until max edge <= 64 units or depth 4; per frame `is = (int)((ot*0.125 + realtime) * 40.743665)`, `s = (os + 8*sin(2π*(is & 255)/256)) / 64`, `t` likewise swapping os/ot (`turb_sin_idx`); drawn with base texture (LINEAR/mips via upload_texture_mips) after sky. e1m1 turb batches 3, centroid (1002,1960,-420) = slime pit; free-fly `--spawn 1002,1960,-380,90` look slightly down shows it (warp animates: 237k px differ over 1.3 s).
- View roll (`V_CalcRoll` view.c:81-103, `V_CalcViewRoll` view.c): `side = dot(velocity, right(yaw))` with right = (sin yaw, -cos yaw, 0); `roll_deg = sign(side)*min(|side|,200)*2/200` (clamp ±2). `calc_view_roll(snap.velocity, snap.view.angles[1])` in play only (0 in menus/console); `Camera.roll = roll_deg * DEG_TO_RAD`; camera basis rolls per Quake AngleVectors: `right' = cr*right - sr*up`, `up' = cr*up + sr*right`, forward unchanged (`camera_right`/`camera_up` in render.blood; billboards/particles roll with it). Scripted proof: `--play-input "strafe=60"` (new `strafe=N` phase after `fire`: sidemove +350) -> `play feel: ... roll_max=2.0`; `roll_max` in the `play feel:` line. Strafe direction yaw 90 right = +X: view end moved x 480 -> 536.
- Mouse menus: SDL_MouseMotionEvent absolute x/y at bytes 20/24 (xrel/yrel at 28/32); SDL_MouseButtonEvent button byte 16, state byte 17 (1 = pressed), x/y at 20/24. Window->drawable scaling via window vs drawable size. Hover (MOTION in menu screens): `menu_hit_item(screen, sw, sh, mx, my)` -> `menu_sel`; LMB down in a menu screen: selects the hit row and runs `menu_enter(screen, item)`, except Options row 0 (left half -> ACT_OPT_DEC, right half -> ACT_OPT_INC, split at sw/2) and row 1 (ACT_OPT_INVERT toggle). Hit rects share the draw layout: rows at `sh*0.38 + i*42` (slot top-8..+34), band `cx ± max(0.30*sw, 220)`. Cursor (`draw_cursor`): white arrow + dark offset outline from 2 immediate-mode triangles, drawn last when `screen != SCREEN_GAME || console.open` and the pointer position is known (hidden in play, where the mouse is relative); `mouse_wx/wy` recorded from motion/click events. XTest proof: `/tmp/opencode/bq_menumouse.png` (hover highlight on OPTIONS + pointer), click Options -> Right/Left halves set sens 1.05/1.10, Invert toggles, Back -> main, New Game -> click Easy -> `play: new game skill=0`, Esc -> click Quit -> exit 0. bqkey2.py gained `move X Y`, `click`, `rel DX DY` (relative motion for play/free-fly mouse-look; positive dy = look down).
- Screen messages (`messages.blood`, contract in game/AGENTS.md Wave 9): `Server.messages: Vec<ScreenMessage { kind, text }>` (kinds 0 BPRINT, 1 SPRINT, 2 CENTERPRINT, 3 DPRINT, 4 EPRINT, 5 COREDUMP, 6 ERROR, 7 WARNING), cleared at start of each Game.step; boot messages (e1m1: kind 0 "player" + " entered the game\n") exist until the first step. QC sends sprint **fragments** ("You got the ", "shells", "\n") -> `MessageState.pending` accumulates kind 0/1 text and only emits a trimmed line on '\n' (boot pair merges to one line "player entered the game"); centerprint (kind 2) replaces the block, trailing '\n' dropped, 3 s life (MSG_CENTER_TIME); sprint lines 2.5 s, last 4 kept (MSG_MAX_LINES). `expire(time)` drops old lines; `--say-test "TEXT"` pushes kind 2 "TEXT\n" + kind 1 "You got the "/"shells\n" at frame 20 (same post-step push trick as fx-demo). Draw: sprint stack top-left (10,12) scale 2.0 warm white, centerprint centred at y=sh*0.22 scale 3.0 wrapped to width, dark 0.45 backing per line; drawn after HUD/labels and before the debug overlay, play screen only (frozen in pause because snap.time freezes; draws while console open too). dprint/eprint/error: logged `msg[kind]: text` and copied to the console scrollback. Every message is logged `msg[kind]: <raw text>` in the run log; summary `messages: received=N center=N sprint=N ...`. `--frames 700 --play-input "walk=500"` showed no pickup along the straight corridor (e1m1 pickups are off-path): use `--say-test` for visual proof, `/tmp/opencode/bq_msgs.png`.
- Changelevel parms: `parms = game.changelevel_parms()` BEFORE unloading, `bqgame.load_game_skill_parms(target, next_level, cur_skill, parms)`; QC SetChangeParms layout (decoded by DecodeLevelParms): [0] items, [1] health, [2] armorvalue, [3] shells, [4] nails, [5] rockets, [6] cells, [7] weapon, [8] armortype*100 (SetChangeParms caps health 50..100, floors shells at 25, strips key/powerup bits). Summary `play: changelevel -> e1m2 (carried parms: items=4353 health=100 armor=0 shells=40 ... weapon=1)` via `parms_summary`. Fresh spawn is still used for New Game / Restart Map / console `map`/`restart`? NO — console `map` sets pending_changelevel so it goes through the same carry path (Restart Map menu action calls load_game_skill fresh). Verified: `--console-cmd "give health 80,give shells 40,map e1m2"` -> carried health=80 shells=40, `play end: health=80 ammo=40` (control `map e1m2` -> shells=25, health 100); e1m2 lightmaps 4463 faces / 172,209 texels / 1 atlas, glGetError 0.
- Powerup/god tints (`tint.blood`): `V_CalcPowerupCshift` (view.c:442-476) colours/percent: QUAD (0,0,255) 30 -> blue, SUIT (0,255,0) 20 -> green, INVIS (100,100,100) 100 -> grey, INVULN (255,255,0) 30 -> **yellow** in the C source (the "red" in the task text is not what V_CalcPowerupCshift has), else-if priority quad > suit > invis > invuln; god mode (engine addition) (255,220,0) 30 layered first; V_CalcBlend (view.c:480-527) accumulation `a2 = pct/255; a = a + a2*(1-a); mix w = a2/a`; GL overlay alpha = clamp(a*1.6, 0, 0.32), pulsed `* (0.85 + 0.15*sin(time*5))`; `draw_tint` = one full-screen alpha quad (`begin_2d_overlay` + `draw_solid_quad`) drawn after viewmodel/fx and BEFORE the HUD (HUD stays crisp), play screen only when console closed. HUD status labels (`draw_status_labels`): conchars scale 2.0 above the sbar left-aligned, dark backing + coloured names GOD/BIOSUIT/QUAD/INVULN/INVIS (colour looked up BY NAME — indexing by array position gave BIOSUIT GOD's yellow). `Snapshot` fields `godmode/biosuit/quad/invuln/invis` -> `snapshot_powerups(snap) -> PowerupFlags` (5 bools were a `bool_param_flag` lint advice when passed separately). `--debug-powerups "god,biosuit,quad,invuln,invis"` forces the listed flags after each fill_snapshot (engine debug override; real fields from the game provide the real values). Screenshots `/tmp/opencode/bq_tint_biosuit.png` (green + BIOSUIT), `/tmp/opencode/bq_tint_god.png` (god+biosuit yellow-green + GOD BIOSUIT), `bq_tint_quad.png`.
- Debug/overlay extras: `world geometry: batches=.. sky_batches=.. turb_batches=.. sky_tex=..` + `sky centroid`/`sky bbox`/`turb centroid` lines (used to aim sky/water screenshots); summary `lightmaps: faces=.. atlases=.. texels=.. rebuilds=.. style_changes=.. style0=.. style1=.. last_change_time=..`; overlay pos line gained `roll ..`, map line gained `lm <rebuilds>`.
- Perf (llvmpipe Xvfb, `--frames 300`, overlay off): R7c ~81 fps (frame 12.3 ms, draw_us ~11.4 ms, swap ~0.6 ms, game 0.10 ms, snap 0.013 ms) vs R7b's logged ~106-108 fps (draw ~6.6-6.7 ms, swap ~2.6 ms) — the second texture unit + lightmap/mip sampling is ~+4.7 ms per frame on software rasterisation; `--novsync` 79-83 fps (CPU-bound draw on llvmpipe). All runs glGetError 0.
- Verification numbers (real repo, game Wave 9 APIs landed uncommitted): workspace `blood check` ok, `blood lint` 0, `blood test` 203/203, `bqengine` 40/40, `blood build` ok. Screenshots: `/tmp/opencode/bq_parity_spawn.png` (e1m1 spawn, per-pixel lightmaps + linear/mip textures), `/tmp/opencode/bq_parity_sky.png` (e1m1 start courtyard sky, free-fly `--spawn 150,1000,40,120`, rel up), `/tmp/opencode/bq_parity_water.png` (turbulent slime), `/tmp/opencode/bq_menumouse.png`, `/tmp/opencode/bq_msgs.png`, `/tmp/opencode/bq_tint_biosuit.png`, `/tmp/opencode/bq_tint_god.png`, `/tmp/opencode/bq_tint_quad.png`. Sky/water animation proven by pixel diffs of two captures 1.3 s apart (sky crop 83k px, water crop 237k px differ). `bqkey2.py` helpers: `move/click/rel/type/tap/hold/sleep/geom`, `r7c-cap.sh NAME DELAY ARGS` and `r7c-fly.sh NAME SPAWN RELX RELY` capture helpers in /tmp/opencode.
- Remaining gaps: alias/entity lighting still the yaw-based shade (no lightmap/dlight sampling at entity origins); no dynamic lights (dlights) at all; sky face texture is the first sky texture only (Q2-style sky box layers not needed); submodel sky/turb faces go through the shared sky/turb lists (no brush transform, fine for e1m1/e1m2 where brush origins are 0); messages not shown for damage/bonus colour shifts (only powerups + god); no per-pickup sound/HUD flash beyond the tint/labels.

## Scars (blood 0.0.23, R7d: entity/pickup lighting, cshift tints, 10 Hz frame blend)

- Files: `lighting.blood` (new: `light_point_value`, `light_at`, `alias_light_values`, `alias_light`, test `lp_and_alias_light_values`); `entity_models.blood` (`alias_shade_dot` replaces `alias_shade`, `alias_vertex_light`, `mdl_mesh(..., shade_norm)`, `mdl_mesh_blend`, `ANIM_BLEND_STEP`, `AnimEntry`/`anim_step`/`AnimState`, tests `alias_shade_table` (rewritten), `alias_blend_frames`, `anim_step_state`); `tint.blood` (`contents_cshift`, `tint_blend`, `powerup_raw`/`powerup_mix` refactor, test `tint_cshift_blend`); `lightmap.blood` (`lm_build_set_sized`, `LM_MODEL_ATLAS_SIZE=128`); `world_scene.blood` (`load_play_geometry` now returns `(Scene, WorldStats, Palette, q1fs.Bsp)`, `append_entities` takes the bsp and lights static aliases); `play.blood` (lit BspModel pickups via `bsp_lit`/`bsp_lms`, per-index alias light cache `light_cache`, `AnimState`/`vm_anim`, `draw_snapshot_entities(..., bsp, styles, style_epoch, anim)`, `draw_viewmodel(..., shade_norm, anim)`, viewmodel hidden while `snap.invis` or dead, `tint_blend`, `apply_debug_flashes`, summary `anim:` + `light sample:` lines); `window.blood` (`--debug-flashes`).
- Entity light (GLQuake R_LightPoint -> R_DrawAliasModel): `q1fs.light_point(bsp, origin)` gives raw per-style samples; value = `sum_j raw_j * LightStyles.at(styles[j]) >> 8` (**>> 8**, not the >> 7 of lightmap texels — gl_rlight.c:319-321); a miss = 0 (C leaf miss -> 0; no-world-lightdata -> 255 doesn't happen for id1 maps). Clamps (gl_rmain.c:476-523): `ambientlight = shadelight = v`; viewmodel `if ambientlight < 24 -> 24`; `if ambientlight > 128 -> 128`; `if ambientlight + shadelight > 192 -> shadelight = 192 - ambientlight`; `shade_norm = shadelight / 200`. Per-vertex colour = `shadedots[lightnormal] * shade_norm` clamped 0..1 where `shadedots = 1 + dot(anorm, normalize(cos(-yaw), sin(-yaw), 1))` — the `anorm_dots.h` table equals 1+dot (verified numerically against the header; range 0.7..2.0), `gl_rmain.c:329/517`. C's `ambient` is NOT added to the vertex colour in GLQuake — only the shadelight clamps matter (test `alias_shade_table`: +Z at yaw 0 = 1.707, -Z = 0.293; with shade 0.46 -> 0.785 / 0.135). Sprites stay fullbright (R_DrawSpriteModel). Samples: e1m1 corridor mid-run R_LightPoint=126 -> ambient 126, shade 0.33 (126*2>192 -> 192-126=66); e1m2 spawn 170 -> ambient 128, shade 64 -> 0.32. Free-fly static aliases use default `LightStyles.new()` (264 = 'm').
- Light cache: `q1fs.light_point` is a full recursive BSP trace (~0.1 ms on llvmpipe); `PlayRender.light_cache[i]` (per snapshot index, reset when the entity count grows) reuses (origin, style_epoch, shade) while `style_epoch == scene.lightmaps.style_changes` and the entity is within 12 units of the last sample; style changes (~10 Hz) invalidate the epoch. The lightstyle epoch is `scene.lightmaps.style_changes` (incremented by `update()` per change).
- Pickup boxes (`ModelHandle.BspModel`): `bsp_model_batches` now uploads the model's textures (mips), packs `BspModelData.lightmaps` into `lm_build_set_sized(lightmaps, 128)` (fill + upload, atlas textures pushed to `pr.texture_ids`), converts `data.batches` with `convert_world_batches` (base + atlas uv, white texel for lm==0xFFFFFFFF; empty lightmaps -> lightmap 0 = unit 1 off, unlit fallback) and stores `pr.bsp_lit` + `pr.bsp_lms`; drawn with `draw_lit_mesh` + the brush transform. `run_play` runs `for m in mut pr.bsp_lms { m.update(srv.lightstyles, snap.time) }` each frame so pickups flicker with the world; `clear_play_textures` clears both lists. Verified: e1m1 20 / e1m2 38 pickup models drawn (`play drawn: bsp=...`), `/tmp/opencode/bq_light_entities.png` (e1m2 spawn: two lit grunts + lit shell box pickup, purple sky), `/tmp/opencode/bq_light_entities_freefly.png` (e1m1 free-fly soldier + dog at 220,1520,-160,180).
- Tints (`tint_blend(f, damage, bonus, armor, waterlevel, watertype, time)`), V_CalcBlend order (view.c:480-527): CSHIFT_CONTENTS (only `waterlevel >= 3`, C keys off the view leaf contents; watertype -3 water (130,80,50) 128, -4 slime (0,25,5) 150, -5 lava (255,80,0) 150 — view.c:255-257, 418-435) -> CSHIFT_DAMAGE (`percent = clamp(damage_flash,0,1)*255`, colour (255,0,0) no armor / (220,50,50) armor>0 — V_ParseDamage view.c:343-360 uses (200,100,100)/(220,50,50)/(255,0,0); snapshot only has `armor`, so armor>0 approximates with (220,50,50)) -> CSHIFT_BONUS ((215,186,69), percent = clamp(bonus_flash,0,1)*255 — V_BonusFlash_f view.c:405-408) -> god (255,220,0) 30 -> powerup chain; accumulation a2 = pct/255, a = a + a2*(1-a), colour mix w=a2/a; overlay alpha clamp(a*1.6, 0, 0.32); pulse ×0.85..1.0 sin(5t) ONLY for steady states (damage/bonus/contents flash holds still). `powerup_tint(f)` = god+powerup raw only; `powerup_tint_pulsed(f, t)` = `tint_blend(f, 0,0,0, 0,0, t)` (old tests unchanged). `--debug-flashes "damage=0.6,bonus=0.2,water=water|slime|lava[,waterlevel=N]"` forces snapshot fields after fill (`apply_debug_flashes`, test `debug_flashes_override`). Screenshots: `/tmp/opencode/bq_tint_damage.png` (red), `bq_tint_bonus.png` (gold), `bq_tint_water.png` (murky brown), `bq_tint_lava.png` (orange); HUD/sbar crisp (tint quad drawn before HUD); tint not drawn in menus/console.
- Frame interpolation: QC changes frames at 10 Hz; `AnimEntry { model, prev, cur, t }`, `anim_step(e, model, frame, dt)` — model change resets static (t=1), frame change sets prev=old cur, cur=new, t=0, else t += dt/0.1 clamped 1. `AnimState.advance(entities, dt)` drives per-snapshot-index entries (list rebuilt in edict order; size change -> fresh static entries; different model at an index resets that slot), counts `blends` (frame transitions) and `blend_frames` (rendered blends). Viewmodel uses one `AnimEntry` in run_play (same `anim_step`). `mdl_mesh_blend(mdl, prev, cur, t, origin, angles, shade_norm)`: single path when t >= 0.999 or prev==cur; else lerps raw pose bytes then scale+scale_origin (equivalent to lerping vertex_position) before the rotation; shading from the current frame's lightnormalindex. **Rotation trig is hoisted out of the vertex loop** (the old per-vertex `rotation_apply` called sin_cos 3x per vertex — 35k verts/frame; hoisting saved ~7 ms/frame on llvmpipe!). Test `alias_blend_frames` builds a synthetic 2-frame Mdl (`anim_test_mdl`, 1 triangle) and checks t=0/0.5/1 positions (x 100/105/110), UV, shade and single-frame equivalence; test name must not collide with the fn (`mdl_mesh_blend` was a duplicate_definition). Log: `anim: blends=N blend_frames=N vm_blends=N vm_blend_frames=N`; smoke run (300 frames, walk=60/jump=8/fire=20): blends=831 blend_frames=6244 vm_blends=7 vm_blend_frames=53.
- Perf (llvmpipe, `--frames 300 --play-input "walk=60,jump=8,fire=20"`): R7d 72-74.6 fps, frame 13.4-13.9 ms (draw_us 12.6-12.9, swap ~0.6, game 0.09, snap 0.012) vs R7c's 81 fps / 12.3 ms (draw 11.4). Measured split: with the alias blend branch disabled (temporarily forced single-frame) 73.3 fps / 13.66 ms -> the 10 Hz blending itself costs ~0-0.2 ms; the ~+1.2-1.5 ms is per-entity light sampling (cached/thresholded) + lit pickup models; the trig hoist kept the total from getting much worse (before hoisting blended play was 66 fps / 15 ms). Paused play (menu overlay, no game step) 81 fps / 12.4 ms.
- Friction: test names share the namespace with fns (`test "mdl_mesh_blend"` -> duplicate_definition); for-loops over `0..n` give u64 (no `.to_u64()`); `Vec.filled(n, CopyVal)` for cache growth (while-push trips `while_push_grow` advice); when temporarily patching files for perf A/B always restore with an absolute target path (a relative `cp play.blood` after `cd /tmp/...` silently leaves the patched file in the engine — one measurement accidentally ran with entity drawing disabled and looked 25% faster); XTest relative motion in play is unreliable when chunked (SDL relative-mode pointer warping makes per-step deltas huge — a 600 px turn became 3300°); `bqkey2.py rel` chunking was added then abandoned, prefer `--play-look` / `--debug-*` hooks for deterministic views.

## Scars (blood 0.0.23, R8: window modes + resolution)

- Files: `settings.blood` (`WindowMode { Windowed, Borderless, Exclusive }`, `DIM_MIN=320`/`DIM_MAX=7680`,
  `RES_PRESETS` 12 sizes, `Settings.width`/`height`/`window_mode` (defaults 1024x768 windowed),
  `clamp_dim`, `parse_dim` (0/garbage -> None, out-of-range clamps), `lower_ascii`, `parse_window_mode`
  (windowed|window|borderless|fullscreen|desktop|fullscreen-desktop|exclusive|fullscreen-exclusive,
  case-insensitive), `window_mode_text`/`window_mode_label`, `cycle_window_mode`, `resolution_text`,
  `parse_resolution` ("1280x720", "800X600", "1024,768", "1280 720"), `cycle_resolution` (presets, a
  non-preset current size is appended as a custom tail entry and wraps; prev from custom = 1600x1200),
  `settings_text`/`parse_settings` now also `width=`, `height=`, `windowmode=` (`window_mode`/`mode`
  aliases; old cfg with only mouse keys -> display defaults), `settings_line` gains
  `size=WxH mode=<text>`, tests `window_mode_helpers` + `settings_parse_format`); `window.blood`
  (`SdlDisplayMode`/`SdlRect` `@repr(C)`, new `Sdl` externs, `apply_window_mode`,
  `display_settled_line`, `effective_settings`, `enter_desktop_fullscreen`, `display_index`,
  `toggle_fullscreen_sized`, `Options.width/height/window_mode/display_warn`, `--width`/`--height`/
  `--window-mode`, USAGE, `options_args` tests); `menu.blood` (Options 5 rows, `options_value`/
  `menu_row_label`/`draw_menu` take `(mode, w, h)`, `menu_math` updated); `play.blood` (options row 2/3
  cycle actions, click halves, `resolution`/`windowmode` console commands, help line, F11/`fullscreen`
  -> settings toggle, `cfg_settings`/`settings`/`display_dirty`, `disp_report_in` settle line,
  `options_menu_enter` test).
- SDL layout: `SDL_DisplayMode` = `{ u32 format; i32 w; i32 h; i32 refresh_rate; void *driverdata }`
  (offsets 0/4/8/12/16, 24 bytes); `SDL_Rect` = 4 x i32 (16 bytes). Externs:
  `SDL_GetWindowDisplayIndex(window) -> i32`, `SDL_SetWindowDisplayMode(window, mode: SdlDisplayMode)
  -> i32` (flat `@repr(C)` struct value crosses as `const S*`), `SDL_GetClosestDisplayMode(display,
  want: SdlDisplayMode, mut closest: SdlDisplayMode) -> u64` (pointer result read as a word — avoids
  `Option<Ptr<()>>`), `SDL_GetDesktopDisplayMode(display, mut mode) -> i32`, `SDL_GetDisplayBounds(
  display, mut rect: SdlRect) -> i32`, `SDL_GetCurrentDisplayMode`, `SDL_Delay(ms: u32)`. Struct out
  params use the `let x = SdlX { zero }` + `mut x` call pattern (like `SdlAudioSpec`).
- `apply_window_mode(window, settings, mut out) -> AppliedDisplay { mode, requested_w/h, got_w/h, fallback }`
  (no failure: exclusive falls back to borderless) and prints one
  `display: mode=windowed|borderless|exclusive requested=WxH got=WxH drawable=WxH fullscreen=bool`
  line (+ ` fallback=exclusive` when exclusive failed). Windowed: if fullscreen `SetWindowFullscreen(0)`
  then `SetWindowSize(w,h)`, got = `SDL_GetWindowSize`, position kept. Borderless: (windowed first)
  `enter_desktop_fullscreen` = move/resize to display bounds while windowed then
  `SetWindowFullscreen(SDL_WINDOW_FULLSCREEN_DESKTOP)`; got = `SDL_GetDesktopDisplayMode` (monitor
  native res; width/height stay stored for going back to windowed). Exclusive: if fullscreen drop to 0,
  display = `SDL_GetWindowDisplayIndex` (respects `--window-pos`), want = `{format 0, w, h, refresh 0}`,
  `SDL_GetClosestDisplayMode`; NULL/err -> log `display: exclusive WxH failed (<reason>) — falling back
  to borderless` + borderless; else pre-size the windowed window to the mode, `SetWindowDisplayMode(
  closest)`, `SetWindowFullscreen(SDL_WINDOW_FULLSCREEN)`; success logs
  `display: exclusive WxH@RHz on display D`; closest != requested logs `display: note: requested WxH
  is not a display mode; closest is WxH@RHz`. X11 is async: the apply line's `drawable` can lag one
  ConfigureNotify; the play and free-fly loops print `display: settled window=WxH drawable=WxH
  fullscreen=bool` 12 frames later (`disp_report_in`, re-armed on every apply).
- WM-less Xvfb quirks (SDL 2.30 X11): desktop fullscreen is performed by the WM; on Xvfb
  `SetWindowFullscreen(DESKTOP)` updates SDL's cached size but does NOT move the X window and skips the
  resize when the window is larger than the screen — and SDL ignores `SetWindowSize`/`SetWindowPosition`
  while the window carries the fullscreen flag. Fix: resize/move to `SDL_GetDisplayBounds` while still
  windowed, then enter desktop fullscreen. Exclusive on Xvfb: `SDL_GetClosestDisplayMode` returns NULL
  when no mode is >= requested in both dims (Xvfb has only 1024x768: 1280x720 / 5000x3000 -> fallback;
  800x600 -> closest 1024x768@0Hz), `SDL_GetError()` is empty then, so the message doesn't print SDL's
  error; the "exclusive" attempt then logs fullscreen but without a WM the X window keeps its
  windowed size (Xvfb cannot do real exclusive — verify exclusive on the real monitor). Real check on
  Omen DP-3 (`--window-pos 3840,0`, display index 1): `--window-mode exclusive --width 1280 --height
  720` -> `display: exclusive 1280x720@60Hz on display 1`, xrandr DP-3 becomes 1280x720@60.00, xwininfo
  3840,0 1280x720, 60 fps vsync, exit restores 1920x1080@119.98, DP-5 untouched, glGetError 0. Same
  monitor: windowed 800x600 -> xwininfo 3844,36 800x600 (WM frame at 3840,0), 120 fps; borderless ->
  3840,0 1920x1080 drawable 1920x1080. Xvfb :99 1024x768: windowed 800x600 (X 800x600, drawable 800x600),
  borderless -> X 1024x768 at 0,0 fullscreen=true got 1024x768, exclusive 800x600 -> note closest
  1024x768; 1280x720/5000x3000 -> fallback borderless 1024x768 at 0,0.
- CLI/settings precedence: effective = bloodquake.cfg, then `--width`/`--height`, then `--fullscreen`
  (= borderless), then `--window-mode` (explicit mode wins over `--fullscreen`; "fullscreen" token =
  borderless). Invalid/0/out-of-range values: `parse_dim` rejects 0/garbage (warning line via
  `opts.display_warn`: `warning: ignoring malformed --width ...`), clamps >7680 / <320. The window is
  created at the effective size. CLI overrides are SESSION-ONLY: `run_play` keeps `cfg_settings` (what
  was loaded) and `settings` (effective, shown in the menu); at exit `save_settings` writes
  cfg_settings' display fields unless `display_dirty` (any display change from Options menu / console /
  F11) — verified: cfg 1280x720 exclusive + `--width 800 --height 600 --window-mode windowed` runs
  800x600 and leaves the cfg untouched; `--fullscreen` alone uses cfg 1280x720 with borderless.
- Options menu (`MENU_OPTIONS`, 5 rows): 0 Mouse Sensitivity, 1 Invert Mouse Y, 2 Display Mode
  ("Windowed"/"Borderless"/"Exclusive"), 3 Resolution ("800x600"), 4 Back. Left/Right (or click left/
  right half) cycle rows 0/2/3 and toggle row 1; Enter on row 2/3 = ACT_OPT_INC (forward cycle;
  `menu_enter(MENU_OPTIONS, 2|3) = ACT_OPT_INC`), row 4 = ACT_OPT_BACK; `ACT_OPT_DEC`/`ACT_OPT_INC`
  are handled together with `menu_sel` + `opt_dir`. Changes apply immediately (`apply_window_mode`),
  re-arm the settle report, `first_frame = true`, `display_dirty = true`, `settings_changed` saves
  (`settings: ... size=WxH mode=... (saved=true)`). F11 / Alt+Enter / console `fullscreen` now toggle
  `settings.window_mode` Windowed <-> Borderless through the same path (old `toggle_fullscreen` remains
  for the free-fly/demo F11 and the `--toggle-fullscreen-after` debug hook; free-fly restores its
  created window size).
- Console: `resolution <W>x<H>` (also `resolution W H`, alias `res`) and
  `windowmode <windowed|borderless|exclusive|fullscreen>` (alias `window_mode`) — no arg prints the
  current value + usage, bad arg prints a usage line, valid arg sets + applies + saves + prints
  `resolution = WxH` / `windowmode = <text>`; `help` adds `        resolution <W>x<H>, windowmode <mode>`
  (keep help lines <= ~58 chars at scale 2 / 1024 px).
- Friction: `let mut` isn't allowed (nor `let mut fell`); `AppliedDisplay` needed `@derive(Copy)` for
  lint `unmarked_copy`; `cycle_resolution` custom-tail wrap expectations (prev from a custom entry is
  the LAST preset 1600x1200, not 1920x1080). Menus + XTest on Xvfb: SDL delivers a pointer motion
  event with the pointer wherever the X cursor sits (center = 512,384 -> main-menu row 1 "Options"
  selected on startup, so one `Down` from a fresh menu lands on row 2, not 1) — park the pointer away
  from the menu band first and count from the known hovered row, or just click the row. Screenshots:
  `/tmp/opencode/bq_res_options.png` (800x600 Options with the 5 rows), `bq_res_options_borderless.png`
  (1024x768, Display Mode: Borderless / Resolution: 1024x768), `bq_f11_borderless.png` /
  `bq_f11_windowed.png`. Driving :0: a backgrounded bqengine in the tool shell's process group took
  the tool shell down with it (engine exited at the same instant, partial output, "Exit code: 1") —
  run :0 checks with `DISPLAY=:0 setsid <bqengine> ... & disown`, then probe xwininfo/xrandr in a
  separate command; never `import` on :0. Engine tests 47/47, workspace 215/215, lint 0.

## Scars (blood 0.0.23, R9: dynamic lights + 10 Hz entity origin interpolation)

- Constructor fixes for the new q1fs/game fields: `q1fs.FaceLightmap` literals now carry
  `origin`, `s_step`, `t_step` (tests in `lightmap.blood`); `RenderEntity` literals carry `id`
  first (tests in `entity_models.blood`); `LmFace` lost `@derive(Copy)` (holds `Vec<u8>` samples).
- Files: `dlights.blood` (new: `Dlight { alive, key, origin, color, radius, decay, minlight, die }`,
  `DlightState { lights, spawned, active, active_peak, version }`, `dl_spawn`, `dl_advance`,
  `dl_add_at`, `dl_brightness`, `dl_collect_near`, `dl_texel_add`, `angles_forward`,
  `dl_consume_tempents`, `dl_entity_effects`, `dl_player_muzzle`, tests `dl_spawn_decay_expire`,
  `dl_alias_add_and_brightness`, `dl_texel_add_and_near`, `dl_sources`); `lightmap.blood` (RGB
  atlas: `LightAtlas.pixels` = size*size*3, GL_RGB, `LmFace` + `origin/s_step/t_step/lit`,
  `lm_face_aabb`, `lm_eval_face`, `lm_blit_block`, `fill` (styles only), `fill_lit`, `update_dlights`,
  `update_lit(strings, time, dls)`, `lm_upload_rgb`, counters `dl_rebuilds/dl_version/dl_faces/
  dl_faces_total/fill_ns/upload_ns/full_rebuilds`, test `lm_dlight_fill`); `lighting.blood`
  (`alias_light_values_dl(point_value, dl_add, is_viewmodel)`, `alias_light_dl`, test additions);
  `entity_models.blood` (`INTERP_STEP=0.1`, `INTERP_SNAP_DIST=128`, `InterpEntry { id, from, to, t,
  last }`, `InterpState { entries, blends, snaps, max_step, max_frame_delta, moved_frames,
  sum_frame_delta }`, `interp_lerp`, `InterpState.advance/origin_at/reset`, test `interp_math`);
  `render.blood` (`Gl.tex_sub_image_2d`); `play.blood` (state `dls`, `interp`, `prev_view_effects`,
  `prev_weaponframe`, `debug_dlight_done`, `dt_clamped`; drawing at `interp.origin_at(i)`; light
  cache `LcEntry { o, epoch, raw }` + per-frame `dl_add_at`; `alias_light_dl` for the viewmodel;
  `update_lit` for world + `pr.bsp_lms`; summary lines `dlights:`, `entity interp:`,
  `lightmap update:`; resets on new game/load/restart/changelevel; fx consume moved BEFORE the
  dlight pass); `window.blood` (`--debug-dlight`, USAGE, options test).
- C references (GLQuake, this WinQuake tree HAS cl_dlights): `MAX_DLIGHTS` 32 (cl_main.c:51);
  `CL_AllocDlight` (cl_main.c:317-355: exact key match FIRST, even on an expired slot — C memsets
  keeping the key; else first dead slot `die < time`; else slot 0); `CL_DecayLights`
  (cl_main.c:360-380: `radius -= dt*decay`, floor 0); entity effects (cl_main.c:540-604):
  EF_MUZZLEFLASH -> key = entity number, origin = ent.origin + (0,0,16) + 18*forward(angles),
  radius 200+(rand&31), minlight 32, die time+0.1; EF_BRIGHTLIGHT -> origin + (0,0,16), radius
  400+(rand&31), die time+0.001; EF_DIMLIGHT -> radius 200+(rand&31), die time+0.001; the +0.001
  lights are refreshed EVERY frame in CL_RelinkEntities, so they die the moment the entity stops
  existing. TE_EXPLOSION (cl_tent.c:195-205): key 0, origin = pos, radius 350, die +0.5, decay 300.
  This tree has NO dlight for TE_TAREXPLOSION / TE_LAVASPLASH / TE_TELEPORT / lightning, and
  WinQuake's player viewent carries no effects: Tarexplosion (green 0.4,0.9,0.3 r300 decay 280),
  LavaSplash (orange 1.0,0.45,0.1 r350 decay 300), Teleport (blue 0.3,0.4,1.0 r300 decay 280),
  Lightning (0.7,0.8,1.0 r300, 0.2 s at the beam midpoint) and the player muzzle flash are OUR
  additions with the same shape. Player muzzle: trigger on the 0->EF_MUZZLEFLASH edge of
  `snap.view_effects` OR `snap.weaponframe == 1.0 && prev_weaponframe != 1.0` (weaponframe edge
  catches the second shot; the view_effects bit latches in the shipped progs), origin = eye +
  forward*70, colour (1.0, 0.85, 0.5), radius 200, life 0.1, key 0. Entity effect bits in id1:
  e1m1 snapshot 0 entities (the BSP entity lumps have no `effects` keys; light_fluoro spawns flame
  entities without bits), e1m2 1 entity (runtime QC set) -> `fx_entities=1`, dlights spawned.
  Random jitter `rand()&31` is replaced by `(id & 31)` (deterministic).
- Dlight list semantics (`dl_spawn`): keyed lights (key = entity id) reuse their slot by key;
  `same` = same key + identical origin/colour/radius/decay/minlight on a still-alive slot -> only
  `die` is refreshed, NO `version` bump, no `spawned` increment (a static torch costs nothing after
  its first frame); key 0 (transient) always counts `spawned` and bumps `version`; a keyed light that
  was expired (`alive == false`, set by `dl_advance`) counts as a new spawn when refreshed.
  FRAME ORDER MATTERS: spawns first (dl_consume_tempents -> dl_entity_effects -> player muzzle ->
  --debug-dlight) then `dl_advance(now, dt)` (expiry/decay, updates `active`/`active_peak`/version);
  `dl_add_at`/`dl_collect_near` early-out on `d.active == 0`, so they are only valid after the
  frame's advance. `version` bumps on spawn, on any radius change during decay (so a decaying light
  re-dirties its faces every frame for its lifetime), and on expiry.
- World/pickup lightmaps are now RGB: `LightAtlas.pixels` = size*size*3, GL_RGB (1024² atlas = 3 MB,
  model atlases 128² = 48 KB), white texel = (255,255,255) at ((size-1)*size+(size-1))*3. Lighting:
  base = `lm_texel_at` (unchanged formula, >>7); per texel world position = origin + sx*s_step +
  sy*t_step (the clamped gutter sample's position); for each dlight in the face's `near` list
  (dl_collect_near: sphere vs the face lightmap AABB from lm_face_aabb) with
  `dist = |pos - origin|`: if `dist < radius - minlight`, add `(radius - dist) * 2.0 * color` per
  channel (R_AddDynamicLights gl_rsurf.c:65-127 adds `(rad - dist)*256` to the 8.8 blocklights and
  R_BuildLightMap stores `>> 7` -> gain 2; GLQuake computes dist on the texel grid with the plane
  distance split out, we use Euclidean world distance + the world-mapped texel position; GLQuake
  dlights are white, ours coloured). `update_lit(strings, time, dls)`: a style change does a FULL
  `fill_lit` + glTexImage2D (as before, ~10 Hz); else if `dls.version != lms.dl_version` only
  `update_dlights`: faces skipped unless `near > 0` or `lit` (was lit last fill), block recomputed
  into one reused scratch `buf` (no per-face alloc), blitted into `pixels`, `lit = near > 0`, and
  uploaded with `glTexSubImage2D` of the (w+2)x(h+2) block at (x-1,y-1) — a muzzle flash dirties
  ~94-137 faces instead of 4563; else nothing. `lms.dl_version` starts 0xFFFFFFFFFFFFFFFF. Cost
  (host load avg 7-10 during this lane — user's Unity game eating 4+ cores — so absolute numbers are
  inflated): full rebuild fill_us ~4.0 ms + upload_us ~2.2 ms (RGB fill is ~3x the old luminance
  writes + blit; single-style i32 fast path and reusing the block buffer did not measurably change
  it, the per-texel loop dominates); style flicker ~10 Hz -> `lightmap update: avg_us` ~1.5-1.7 ms
  per frame, max 8.0-8.9 ms; dlight-only update ~2.4 ms for the whole explosion set; one persistent
  dlight = 1 rebuild then 0 (bq_dlight 52.8 fps vs bq_nodlight 53.2 fps at load ~7). A burst of
  `fill_lit` must stay allocated-free-safe: `LightmapSet` is not Copy; `lms.atlases[ai].pixels[i] =`
  direct indexing works, but `let pix = lms.atlases[ai].pixels.view_of()` is read-only.
- Alias/viewmodel dlight light: `alias_light_values_dl(point_value, dl_add, is_viewmodel)` =
  R_DrawAliasModel with dlights — `ambient = base + dl_add`, `shade = base + dl_add` for entities,
  viewmodel adds to `ambient` ONLY (gl_rmain.c:482-498, 679-701), then the existing clamps
  (ambient <= 128; ambient+shade > 192 -> shade = 192 - ambient; shade/200). `dl_add_at` =
  `sum(radius - dist)` over live lights with dist < radius, weighted by the brightest colour channel
  (scalar add, no colour tint on aliases — gap). `PlayRender.light_cache` now stores the raw
  R_LightPoint value (`LcEntry { o, epoch, raw }`, 12-unit + style-epoch invalidation unchanged)
  and the dlight add is computed every frame on top, so a muzzle flash / explosion does not re-trace
  every entity. `draw_snapshot_entities(..., anim, interp, dls, now)`.
- Entity origin interpolation (`InterpState`, `entity_models.blood`): keyed by `RenderEntity.id`
  (snapshot Vec order shifts as entities spawn/die; entities are ascending by id, `advance`
  merge-walks the previous entries with a pointer). Per id `from/to/t/last`: new id -> static
  (from=to=origin, t=1); origin == to -> keep blending; differs: `d = |origin - to|`,
  `d > INTERP_SNAP_DIST (128)` -> snap (from=to=origin, t=1, `snaps++`), else from = current
  `lerp(from,to,t)`, to = origin, t = 0, `blends++`; then `t += dt / 0.1` clamped 1 and
  `last = lerp(from,to,t)` = rendered origin (`origin_at(i)`). Linear blend (Quake CL_LerpPoint is
  linear; smoothstep would pulse velocity at each 10 Hz boundary). Ids absent from the snapshot are
  dropped (reappearance = fresh static entity). Applied to Alias, Sprite and BspModel entities for
  both draw position and the light sample; brush entities (doors/platforms) keep the snapshot
  origin; angles and the viewmodel are not interpolated. Test `interp_math`: 120 fps frames
  (dt=1/120) with 20-unit 10 Hz steps -> blends count 1, x 10 -> 11.667 -> 20 at 6 frames -> 30,
  max_frame_delta 1.67 (never the 20-unit step); 129-unit jump snaps, 128 blends; mid-blend change
  re-bases from the rendered position; id-keyed survival across death of another entity; reused id
  far jump = snap; status: `entity interp: blends=N snaps=M max_step=.. max_frame_delta=..
  moved_frames=.. avg_frame_delta=.. dt_clamped=..`. Smoke (`--frames 300 --play-input
  "walk=60,jump=8,fire=20"`): blends 464-476, snaps 0, max_step 12.4, avg_frame_delta 0.63-0.64 over
  ~1850 moved entity-frames, dt_clamped 0. max_frame_delta (~10-12) equals a full 10 Hz step only
  on a host-hitch frame (dt approaches the 0.1 clamp and t jumps to 1) — not a logic bug; under
  load avg 8-10 the host hitches regularly. e1m2 changelevel run: blends 545, snaps 2 (the
  changelevel's own snapshot swap), max_frame_delta 220 (a snap).
- Verification (Xvfb :99 1024x768, `--mute`, host load avg 7-10 — R8's 76 fps / 13.2 ms baseline was
  measured at low load, so compare within this lane): smoke `--frames 300 --play-input
  "walk=60,jump=8,fire=20"` -> fps 38-40, frame 26-27 ms, draw 22-23 ms, game 0.21 ms, `dlights:
  spawned=1 active_peak=1 rebuilds=0-2 fx_entities=0`, `entity interp: blends=464-476 snaps=0
  max_step=12.4 avg_frame_delta=0.63`, glGetError 0. `--fx-demo --frames 500`: `dlights:
  spawned=4 active_peak=4 rebuilds=20` (Explosion, LavaSplash, Teleport, Lightning), fps 54 / 18.8 ms
  at load ~7. `--frames 240 --play-input "walk=40,fire=120"`: `spawned=7 rebuilds=12 dl_faces=702`
  (ammo 25->18, 7 shots = 7 flashes). `--frames 200 --play-input "walk=40,fire=60"`: spawned=3
  rebuilds=6 dl_faces=702. `--debug-dlight --frames 200`: spawned=1 active_peak=1 rebuilds=1
  dl_faces=137. Changelevel e1m2 (`--frames 200 --changelevel-to e1m2 --changelevel-after 80`):
  `dlights: spawned=3 active_peak=1 rebuilds=8 fx_entities=1 dl_faces=790`, lightmaps faces=4463
  rebuilds=35, glGetError 0. Free-fly / demo-3d still render (RGB world atlases), glGetError 0.
  Screenshots: `/tmp/opencode/bq_dlight.png` (--debug-dlight: blue light (0.25,0.55,1.0) radius 260
  at eye+150 forward-24z lighting the corridor, vs `/tmp/opencode/bq_nodlight.png` baseline),
  `/tmp/opencode/bq_muzzle.png` (muzzle flash frame from an ffmpeg x11grab recording of
  `--play-input "walk=8,jump=40,fire=40"`; frames 27-30 are +13.2 lum and 43-45 +8.7 over the
  median corridor crop, `spawned=2`), `/tmp/opencode/bq_muzzle_before.png` (same run, frame 20).
  `import -window` takes ~0.2-0.3 s per grab and misses a 0.1 s flash — record `:99` with
  `ffmpeg -f x11grab -framerate 30 -video_size 1024x768 -i :99 -t 3.5 frames/%04d.png` instead and
  pick frames by crop luminance (PIL).
- Gates: workspace `blood check` ok, `blood lint` 0 findings, `blood test` 224/224 (engine 53/53),
  `blood build` ok. Only engine files changed (`dlights.blood` new; `entity_models/lighting/lightmap/
  play/render/window.blood` modified).
- Friction: Blood fixed-array out params (`mut near: [u8; 32]`) work but the array stays zero for
  index 0 — a light in slot 0 makes a weak test (assert with a light that is NOT in slot 0 to really
  prove write-back); `lms.faces[fi]` is a borrow (non-Copy struct with Vec) — don't hold it while
  calling a helper taking `mut lms`; `Vec<u8>` scratch reused with `buf.clear()` + `push` is fine
  but did not move fill time; per-frame `InterpState.advance` allocates a fresh Vec (76 entries) —
  negligible. Ordering trap: `--fx-demo` pushes tempents into `game.srv.tempents` inside the frame,
  so tempent consumers (fx.consume and dl_consume_tempents) must run AFTER that push.
  `e1m1.bsp` is inside `PAK0.PAK` (no loose maps/); read the entity lump via a tiny struct-unpack
  script if you need map facts. Host load from the user's Unity/wine session (load avg 7-10) skews
  all llvmpipe timings — check `uptime` before trusting a frame-time comparison.

## Scars (blood 0.0.23, R10 polish: coloured alias dlights, flashblend halos, F12 screenshots)

- Coloured alias/pickup dlight (per-vertex RGB; GLQuake's own alias path is grey only —
  gl_rmain.c:329-330 `l = shadedots[lni]*shadelight; glColor3f(l,l,l)` — and its dlights add
  `radius - dist` to ambient/shade without colour, gl_rmain.c:482-498/679-701): `dlights.blood`
  gained `DL_DEBUG_KEY = -1`, `ALIAS_DL_MAX = 4`, `ALIAS_DL_REACH = 80`, `AliasDlights { count,
  org[12], col[12], rad[4] }` (NOT `@derive(Copy)`: 120 bytes > 64 lint limit; params borrow it) and
  `dl_alias_set(dls, now, origin)` = the <= 4 nearest live lights with `|light - origin| < radius +
  80` (selection only; `dl_add_at`/`dl_brightness` scalar helpers were REMOVED). `entity_models.blood`:
  `alias_normal_world(lni, angles)`, `alias_dlight_rgb(dl, wx, wy, wz, nx, ny, nz)` (per light
  L = origin - vertex, d = |L|; if d < radius: w = max(0, dot(world_normal, L/d)) * (1 - d/radius);
  add += colour * w), `rot_vec_sc` (hoisted-trig normal rotation), `mdl_mesh_dl` /
  `mdl_mesh_blend_dl(mdl, prev, cur, t, origin, angles, shade_norm, dl)` (vertex rgb = clamp(shade +
  add, 0..1); `dl.count == 0` => identical to the old grey path; `mdl_mesh`/`mdl_mesh_blend` wrap
  them with an empty set). `lighting.blood` is back to the base-only `alias_light_values`/
  `alias_light` (the scalar dlight add is gone; dlights are RGB now). `play.blood`: alias branch
  `shade = alias_light_values(raw, false).1`, `dset = dl_alias_set(dls, now, o)` (interpolated
  origin), `mdl_mesh[_blend]_dl`; viewmodel `alias_light(..., true)` + `dl_alias_set(dls, now,
  view.origin)` passed to `draw_viewmodel(..., anim, dl)` (the gun gets per-vertex dlight RGB too —
  extension of C's ambient-only viewmodel add); summary `dlights:` line gained `alias_lit=N`
  (`PlayRender.alias_dl_ents`, alias entities that got `dset.count > 0` on the last frame).
  Pickup BspModels are NOT per-vertex coloured (texture * lightmap atlas only; their dlight colour
  comes from the atlas texels via `update_dlights`). Tests: `dl_alias_set_select`,
  `alias_dlight_rgb_math` (normal facing / perpendicular / away / outside radius / 45 deg / two
  lights / world-normal rotation / mesh integration blue tint with clamp / empty set == old mesh).
- Flashblend halos (`fx.blood`): GLQuake's `gl_flashblend` (cvar default 1, gl_rmain.c:95) is
  `R_RenderDlights` (gl_rlight.c:113-150): per live dlight a TEXTURELESS triangle fan with centre
  colour (0.2,0.1,0.0) -> black rim, `rad = radius * 0.35` (gl_rlight.c:84), centre vertex pushed
  `rad` toward the viewer along vpn, GL_ONE/GL_ONE additive, depth mask off; when the camera is
  inside `rad` it does `AddLightBlend(1, 0.5, 0, radius*0.0003)` instead and skips the fan.
  Ours: `make_dlight_halo_texture()` = procedural 64x64 RGBA (white, alpha = `halo_alpha(r)` =
  (1-r)^2 radial, `upload_texture_rgba_linear`, one texture per session, deleted at exit with
  `halo_tex`); `draw_dlight_halos(dls, now, camera, halo_tex)` = camera-facing quad at each live
  light, half-size `radius * DL_HALO_SCALE (0.35)`, colour = `dl.color * halo_intensity(radius)`
  (`DL_HALO_BASE 0.25 + DL_HALO_GAIN 0.35 * min(radius/400,1)` -> 0.425 for a 200 muzzle/DIMLIGHT,
  0.556 for a 350 explosion, 0.60 for BRIGHTLIGHT), GL_MODULATE with the radial-alpha texture,
  blend GL_SRC_ALPHA/GL_ONE (dst + colour*alpha), `Gl.depth_mask(0)` depth test on (walls occlude
  halos), skip when `|light - camera| < radius*0.35` (view inside; the AddLightBlend screen tint is
  NOT done — gap). New `Gl.depth_mask(flag: i32) = "glDepthMask"` and `fx.blood` local
  `FX_GL_TEXTURE_ENV/_MODE/MODULATE`. Draw order in run_play: world -> entities -> `draw_fx`
  (particles/beams) -> `draw_dlight_halos` -> viewmodel -> tint -> HUD (GLQuake R_RenderScene draws
  R_RenderDlights at gl_rmain.c:967 before R_DrawViewModel). `--no-flashblend` skips the call
  (opts.no_flashblend); `dlights:` summary gained `flashblend=on|off`. Test `halo_math`
  (`halo_alpha`/`halo_intensity`/constants).
- `--debug-dlight [DIST]`: now keeps a keyed light (`DL_DEBUG_KEY = -1`, life 0.2, refreshed every
  frame) blue (0.25,0.55,1.0) radius 260 at eye + forward*DIST - 24z, DIST default 150, optional
  numeric arg (`--debug-dlight 330`; Options.debug_dlight_dist). Walking re-dirties its lightmap
  faces every frame (debug only); standing still costs nothing after the first frame.
- Screenshots (`screenshot.blood` new): F12 (SDL scancode 69) and PrintScreen (70) set `shot_pending`
  on keydown (play: checked right after the fullscreen toggle, before console/menu/gameplay keys so
  it never leaks; free-fly/demo loops: in the key branch). At the end of the frame, after ALL
  drawing (world/entities/fx/halos/viewmodel/tint/HUD/menus/console/overlay/cursor) and BEFORE
  `SDL_GL_SwapWindow`, `capture_screenshot(screen_w, screen_h)` calls `read_framebuffer_rgb(w,h)`
  (`render.blood`: `glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE)` with `GL_PACK_ALIGNMENT = 1` —
  default 4 would skew 3*w rows), flips rows (`flip_rgb_rows`, GL row 0 = bottom), encodes
  `png_encode(w, h, rgb)` in pure Blood: PNG signature, IHDR RGB8 (depth 8, colour type 2), zlib
  `0x78 0x01` + stored deflate blocks (BFINAL|BTYPE=00 byte 0x00/0x01, LEN/NLEN LE, <= 65535 raw
  bytes per block) over filter-0 scanlines (1 + 3*w per row), Adler-32 BE, IDAT chunks <= 65535
  bytes, IEND; CRC-32 (reflected 0xEDB88320, table built per call) over type+data. File:
  `screenshots/bloodquake_<unix_ms>.png` relative to the engine cwd (`std.time.wall_ns()/1e6`,
  needs std.sys.Clock — added to run/run_play/run_3d_loop/run_triangle_loop/main needs),
  `Fs.make_dir_all("screenshots")`, `_1.._999` suffix if the name exists; on a write error it prints
  `screenshot: failed to write <path>` and never traps. `capture_screenshot` writes
  `screenshot: saved <path> (WxH, N bytes)` straight to stdout (not the exit-time `out` buffer, so
  interactive F12 shows it at once and the line appears once) and returns it; run_play
  `console.print`s it when the console is open. 1024x768 RGB = 2,360,744 bytes (uncompressed).
  `--screenshot-at N` (Options.screenshot_at) sets the same pending flag when `presented == N`
  (any screen; play, free-fly, triangle demo). Console command `screenshot` sets it too (captures
  with the console overlay drawn; the saved line lands in scrollback AFTER the frame so it is not
  in that image) and `help` lists `screenshot (or F12 / PrintScreen)`. USAGE + pause hint
  ("Esc resume  Enter  F5 save  F9 load  F11 fullscreen  F12 shot", 62 chars, fits 1024 like the
  old line) + main-menu hint ("... F11 fullscreen   F12 screenshot") updated. Tests
  `png_crc32_adler` (CRC-32("123456789") = 0xCBF43926, "IEND" CRC 0xAE426082, Adler "Wikipedia"
  0x11E60398), `png_encode_tiny` (decode round-trip, IHDR/IEND checks), `png_encode_multi_block`
  (100x300 = 2 stored blocks + 2 IDAT chunks), `flip_rows_test` (test name must not equal the fn
  `flip_rgb_rows`!).
- Verification (Xvfb :99, host load avg 6-11 — user's Unity game running): `--frames 60
  --screenshot-at 30` -> `screenshot: saved screenshots/bloodquake_<ms>.png (1024x768, 2360744
  bytes)`, PIL opens it (RGB 1024x768), manual check zlib.decompress(IDAT) == 768*(1+1024*3)
  bytes, every filter byte 0, mean rgb (31, 23, 15), 88% non-black — the frame with HUD/message/
  viewmodel. XTest F12 twice during `--frames 300 --play-input "walk=60,jump=8,fire=20"` -> 2 PNGs
  (different ms), ammo 23, 300/300 frames, glGetError 0 (no gameplay leak); XTest Print (PrintScreen)
  also saved. F12 in the pause menu (XTest Esc then F12) -> PNG contains the menu overlay + cursor
  + new hint. Free-fly `--screenshot-at 20` and `--demo-triangle --screenshot-at 10` both saved
  valid PNGs (mean rgb 28,22,14 / 43,49,60). Console: `--console-cmd "screenshot,help"` saved a
  PNG; typing `screenshot`+Enter in the interactive console (XTest grave/type/Return) saved one and
  `console: lines=3` (banner, prompt, saved line). Smoke `--frames 300 --play-input
  "walk=60,jump=8,fire=20"`: `dlights: spawned=2 active_peak=1 rebuilds=4 fx_entities=0 dl_faces=532
  last=120 flashblend=true alias_lit=0`, `entity interp: blends=481 snaps=0 max_step=14.4
  max_frame_delta=13.93 avg_frame_delta=0.65`, perf fps 39.5 / 25.9 ms (draw 22.4 ms; lightmap update
  avg_us=1699 max_us=9512 fill_us=4047 upload_us=2238), glGetError 0. Gates:
  workspace `blood check` ok, `blood lint` 0, `blood test` 231/231 (engine 59/59), `blood build` ok.
- Screenshots of this lane: `/tmp/opencode/bq_alias_dlight.png` (`--map e1m2 --debug-dlight 330`,
  halo on: blue glow at the door, the two door grunts blue-tinted, lower-left grunt slightly),
  `bq_alias_dlight_compare.png` (grunt 173 zoom: base vs `--debug-dlight 330 --no-flashblend`;
  light-facing pixels e.g. (520,392) base [61,42,33] -> [85,80,84], top deltas (24,38,51) blue;
  mesh probe of the same grunt: shade 0.345 -> max blue 1.0 vs max red 0.73), `bq_alias_dlight_nohalo.png`
  + `_base.png`, `bq_dlight_halo.png` vs `bq_dlight_noflash.png` / `bq_nodlight.png` (e1m1 spawn
  `--debug-dlight`: halo diff is a clean radial blue disc, max +117 blue; diff image
  `r10_halo_diff.png`), `bq_dlight_flash.png` (ffmpeg frame 43 of `--play-input
  "walk=8,jump=40,fire=40"`: warm muzzle flash halo veil + lit corridor, frame lum +37.7 over
  median; `spawned=3`), `r10_shot_at_view.jpg` / `r10_shot_menu_view.jpg` / `r10_shot_console_view.jpg`
  (F12 captures: play frame, pause menu, console open).
- Friction / diagnosis lessons: (1) WORLD LIGHTSTYLE FLICKER FOOLS A/B SCREENSHOTS — style1
  toggles 264<->~308 (~+10-16% on many e1m1 faces) at 10 Hz, so two runs of the "same" capture
  (different fps -> different game time at the wall-clock capture delay) differ globally with a
  greenish +10..20/channel delta that looks like a light; to isolate a dlight compare two
  captures with identical run params and no light, or use `--no-flashblend` for the halo-only
  delta, or read the CPU atlas (`dbg` counters) — the atlas and GPU readback (`glGetTexImage`,
  temporarily) agreed exactly (4468 blue texels both, bdiff 0), which is how the lightmap path was
  cleared. (2) A "blue tint" metric on a BROWN texture (r 120, g 90, b 50) shows up as
  green-ish/neutral brightening (texel add (0.25,0.55,1.0) * texture => g≈b>r); judge tint by the
  blue-minus-red of the *change* or by the vertex colours, not by eyeballing b-r. (3) The
  `--debug-dlight` light follows the camera: any monster closer than DIST is BACKLIT (no ndl on
  the camera-facing side) — aim with `--play-look` at a monster 150-380 units away
  (e1m2 spawn: grunt edict 173 at (1592,1296,200), `--play-look "13,285" --debug-dlight 330`, or
  330 puts the light at the door); monsters that walk up to you lose the tint. (4) Non-scripted
  state differs across runs at different fps (walk distance, AI); use static views (no play-input)
  for pixel comparisons. (5) e1m2's visible door/grunts are ~370-530 units from the spawn ledge
  (the room floor is at z 200 while the spawn eye is 310-319); a dlight 150 ahead of spawn lights
  the foreground platform only.

## Scars (blood 0.0.23, R11: muzzle flash white-out — bounded lightmap dlight add, halo fade + stack cap, AddLightBlend)

- SYMPTOM (user bug): "sometimes the muzzle flash is SUPER bright". Player muzzle light
  (`dl_player_muzzle`, `play.blood`): radius 200, colour (1.0, 0.85, 0.5), life 0.1 s, at
  eye + forward*70, transient key 0 (same pool as explosions).
- ROOT CAUSE — TWO UNBOUNDED ADDITIVE TERMS ON THE SAME LIGHT:
  1. Lightmap add: `dl_texel_add` was raw `(radius - dist) * DL_TEXEL_GAIN (2.0) * colour` =
     +400 at the light centre, +240 on a wall 80 units away, +120 at 140 -> every texel within
     ~145 units went >= 255 and clamped (white) for the whole 0.1 s; the baked texture and its
     lightstyle went with it. Measured `--no-flashblend` (lightmap only): flash frames mean lum
     ~44.5 vs 23.6 baseline.
  2. Halo quad: half-size `radius * 0.35` = 70 = the camera-light distance exactly; the skip
     test was `dist < k`, so the halo was skipped when the camera was inside but drawn at full
     0.425 centre additive the moment the light was > 70 away. Walking moves the eye ~2.8
     units/frame, so over the 0.1 s life the camera crossed that boundary: the "sometimes" was
     a full-screen additive veil on top of an already saturated lightmap. Measured default
     (both): frame 48 mean 62.3 / p99 147.7 vs 23.2 / 77 baseline, saturation 0.01% >= 250.
  3. GLQuake reference: `gl_flashblend` default 1 (`gl_rmain.c:95`); `R_PushDlights` returns
     early when flashblend is on (`gl_rlight.c:209`) and `R_DrawBrushModel` only marks
     world/brush dlights when `!gl_flashblend` (`gl_rsurf.c:1130`) -> with halos ON world
     surfaces get NO lightmap dlight add in C. Alias/viewmodel dlight adds are unconditional
     (`gl_rmain.c:482-498`, `689-701`); `R_RenderDlights` returns early with flashblend off
     (`gl_rlight.c:118`). Inside `rad`, C does `AddLightBlend(1, 0.5, 0, radius*0.0003)` and
     SKIPS the fan (`gl_rlight.c:85-90`); the blend accumulates in `v_blend` (V_CalcBlend) and
     R_PolyBlend draws it as a normal alpha blend.
  - DECISION: keep BOTH terms (the R9 lightmap dlight path is the main wall-lighting look and
    `--no-flashblend` stays the lightmap-only diagnostic) but bound each, and add the inside
    screen blend like C. Not a pure mirror of C (C's default = halo only for surfaces).
- FIX:
  - `dlights.blood`: `DL_TEXEL_MAX = 120.0` — `dl_texel_add` clamps each channel of the summed
    add to 120 (base ~60 -> ~180, ~3x, never 255; overlapping muzzle + explosion + monster
    muzzles also bounded). Tests: `dl_texel_add_and_near` (r 120 at 0/16/40 units, 0 at 100),
    `dl_sources` (3 overlapping lights -> (120, 120, 120)).
  - `fx.blood`: `DL_HALO_BASE 0.20` + `DL_HALO_GAIN 0.25` -> 0.325 muzzle (was 0.425), 0.419
    explosion 350, 0.45 BRIGHTLIGHT (was 0.60). `DL_HALO_TOTAL_MAX 0.65` +
    `halo_stack_scale(total)`: `draw_dlight_halos` is two-pass — pass 1 sums the faded
    intensities of the halos it will draw, every halo is scaled so the sum <= 0.65 (additive
    total <= ~166/255). `DL_HALO_INSIDE 1.05` + `halo_fade(radius, origin, camera)`: 0 inside
    `k*1.05`, linear to 1 at `k*1.5` (k = radius*0.35); fade <= 0 skips the quad; both passes
    use it. `halo_radius`, `halo_view_inside` helpers. `DL_FLASH_BLEND_SCALE 0.0003`,
    `DL_FLASH_BLEND_MAX 0.12`; `dlight_inside_flash(dls, now, camera) -> [r,g,b,a]` with the
    GLQuake V_CalcBlend accumulation (`a = a + a2*(1-a); w = a2/a; c = c*(1-w) + lc*w`,
    a2 = radius*0.0003), alpha capped at 0.12; `draw_flash_blend(t)` -> `draw_tint` (normal
    alpha blend, like R_PolyBlend). Test `halo_math` extended (fade, stack scale, inside pulse
    accumulation / colour mix / cap, far + expired lights).
  - `play.blood`: after `tint_blend`/`draw_tint`, `if !opts.no_flashblend {
    dlight_inside_flash(...); draw_flash_blend(...) }` — gated like C (flashblend 0 = no
    AddLightBlend). `--no-flashblend` now means "capped lightmap dlight adds only" (no halo, no
    inside tint). Halo call site comment updated.
  - `window.blood`: USAGE + `no_flashblend` doc. `lightmap.blood`: `lm_dlight_fill` expects the
    120 cap (t00 (120,100,50), t10 (120,84,42), t21 (120,64,32), two lights (120,120,100);
    gutter tests follow).
- RESULTS (Xvfb :99 1024x768, `--play-input "walk=8,jump=40,fire=40" --mute --screenshot-at N`,
  scene region y 25..678; old = HEAD 7452ee6 binary built in a worktree at /tmp/opencode/r11-base,
  same args, same helper /tmp/opencode/r11-shot.sh, r11-shot3.sh, r11-e1m2.sh):
  - default (lightmap + halo + inside tint), mean / p99:
    frame 46 pre 22.9/77.1 -> 23.3/76.9 | frame 48 62.3/147.7 -> 51.5/96.0 | frame 50 44.8/97.6
    -> 50.9/98.5 | frame 52 44.3/97.7 -> 52.0/100.3 | frame 60/62 pre+post both ~23.4/82.
    >= 250 saturation: old 0.01% at frame 48; new 0.00% on every frame. Peak mean dropped
    2.7x -> 2.2x baseline, peak p99 148 -> 96.
  - `--no-flashblend` (lightmap only): frame 48 old 45.8/100.3 -> new 40.4/90.3. Default new =
    lightmap 40.4 + inside tint ~11 (0.06 alpha over the full screen, the GLQuake AddLightBlend
    amount).
  - looking down at the floor (`--play-look 35,90`): frame 48 old 56.0/111.7 -> new 46.2/89.1.
  - e1m2 firefight (`--map e1m2 --play-input walk=45,fire=120`, ffmpeg 30fps; spawned=5
    active_peak=2): old peak frame 57 mean 43.9 p99 107.0 >=250 0.03% -> new 40.2/86.5/0.00%.
  - `--debug-dlight` still visible: spawn, no input, frame 50: blue-ish pixels
    (b > r+15 & b > 60) 7.79% old -> 3.49% new, mean rgb (45.1,42.7,30.7); `--debug-dlight
    --no-flashblend` 1.30% -> 0.13% (the 120 cap also bounds the blue texel add: add
    (30,66,120)); `--debug-dlight` + fire frame 50: active_peak=2, blue-ish 2.86%.
  - smoke `--frames 300 --play-input "walk=60,jump=8,fire=20" --mute`: 300/300 presented,
    glGetError 0, fps=72.7 frame_ms=13.92 draw_us=12693, `dlights: spawned=1 active_peak=1
    rebuilds=2 dl_faces=212 flashblend=true alias_lit=0`.
  - gates: workspace `blood check` ok, `blood lint` 0 findings, `blood test` 231/231 (engine
    59/59, re-run `--engine native`), engine `blood build` ok. (Workspace-root `blood build`
    errors "workspace root without a package.blood" — build in `engine/`.)
- Screenshots: `/tmp/opencode/bq_muzzle_fix_baseline.png` (old frame 46, baseline),
  `bq_muzzle_fix_before.png` (old frame 48: corridor washed gold-white), `bq_muzzle_fix_during.png`
  (new frame 48: warm lit corridor, texture detail intact), `bq_muzzle_fix_during_f52.png`,
  `bq_muzzle_fix_after.png` (new frame 62, back to baseline), `bq_muzzle_fix_during_nohalo.png`
  (new `--no-flashblend` frame 48), `bq_muzzle_fix_debug_dlight.png` (new, no input,
  `--debug-dlight`: blue haze at the corridor mouth), `bq_muzzle_fix_e1m2_before.png` /
  `bq_muzzle_fix_e1m2_after.png` (e1m2 firefight ffmpeg frame 0057).
- Friction: (1) The first fade span (1.0*k) dimmed the `--debug-dlight` halo to a barely visible
  0.27% blue-ish pixels because the debug light sits at 150 with radius 260 (k 91) -> fade
  0.598; half a halo radius (DL_HALO_FADE 0.5) makes 1.5*k the full-intensity point (debug
  150 > 141 full, muzzle 70-85 still faded) -> 3.49%. (2) `--no-flashblend` must also skip the
  inside tint (C's R_RenderDlights only runs with flashblend on) or the flag stops meaning
  "lightmap only" (it was +11 mean lum on flash frames before the gate). (3) `--screenshot-at
  N` is deterministic per frame while ffmpeg wall-clock capture drifts with fps/load — use
  `--screenshot-at` for A/B numbers, ffmpeg only for continuous sequences. (4) `blood test`
  reports cached results when only comments changed (`executed=0 cached=59`); `--engine native`
  forces all cases. (5) The muzzle light's 0.1 s lifetime spans 7-9 frames depending on fps, so
  "after" frames must be >= 60 to be sure the flash is gone (frame 56 was flash in one run,
  baseline in another).

## Windows build config (experimental)

- `engine/package.blood` has a `windows: Link { libs: ["SDL2", "opengl32"], lib_dirs: ["vendor/lib"],
  c_sources: ["gl_loader_win.c"] }`; the Linux link is unchanged (`libs: ["SDL2", "GL"]`, no c_sources).
- `gl_loader_win.c` supplies `glActiveTexture`, `glClientActiveTexture`, `glGenerateMipmap` for
  Windows (opengl32.dll only exports GL 1.1), loading each via `SDL_GL_GetProcAddress` on first use.
  It includes no headers on purpose (no SDL include dirs needed). Drop `SDL2.lib` in `vendor/lib/`
  and `SDL2.dll` in `vendor/bin/` or next to the exe.
- Verified from Linux: `clang --target=x86_64-pc-windows-msvc -fsyntax-only gl_loader_win.c` and
  `blood build bqengine.main --target windows-x64 --emit ir` (x86_64-pc-windows-msvc IR, 65 shards).
  Final link/run needs Windows (MSVC SDK) — not yet exercised.

## Scars (blood 0.0.23, R12: dlight occlusion, anisotropic filtering, full entity interpolation, pickup dlights)

- Files: `occlusion.blood` (new: `OcclCache`/`OclLight`/`OclFace`, `occ_nodes`, `occ_node_idx`,
  `occ_sample`, `occl_ray_clear`, `occl_update`, `occl_build_light`, `occl_compose`, `ocl_find`,
  `alias_dl_keep_mask`, `alias_dl_occlude`, tests `occl_lattice_math`, `occl_alias_compact`);
  `dlights.blood` (`dl_light_hits_box` extracted; `dl_collect_near` uses it); `lightmap.blood`
  (`lm_eval_face` + `fill_lit` + `update_dlights` + `update_lit` take `occ: OcclCache` and multiply
  the dlight add by `occ.masks[fi]`); `entity_models.blood` (`INTERP_SNAP_ANGLE`, `angle_wrap`,
  `interp_angles`, `InterpEntry` + `model`/`af`/`at`/`alast` (no longer Copy), `InterpState` +
  `angle_blends`/`angle_snaps`, `angles_at`; `interp_math` extended); `play.blood` (state `occ`,
  per-instance pickup caches `bsp_models`/`bsp_occ`/`bsp_o`/`bsp_a`, `bsp_place_frames`, pickup
  lightmap loop, alias occlusion in `draw_snapshot_entities(..., phys, ...)`, summary lines `occl:`
  and `pickups:`, `entity interp:` gained `angle_blends=/angle_snaps=`, `--freeze-styles` styles
  slice); `render.blood` (`Gl.tex_parameterf`/`Gl.get_floatv`, aniso constants, `ascii_contains`,
  `aniso_clamp`, `aniso_level`, `aniso_text`, `apply_aniso` in `upload_texture_mips` +
  `upload_texture_linear_mips`, test `aniso_helpers`); `window.blood` (`--no-dlight-occl`,
  `--freeze-styles` options + USAGE + tests, `aniso:` startup line).
- DLINE OCCLUSION: every live dlight is shadowed by a `q1fs.sv_move(phys, light, 0, 0, end,
  MOVE_NOMONSTERS, .None)` point trace to its lightmap texels. `phys` is the game's `PhysWorld`
  (`game.srv.phys`: world hull 0 + live SOLID_BSP brush entities — doors/platforms occlude;
  SOLID_BBOX monsters are not in `phys.brushes`, same as PF_traceline's nomonsters). Trace endpoint
  stops `OCCL_BACKOFF = 1.5` units short of the texel (`occl_ray_clear`) so the texel's own face is
  never its occluder; `occluded = fraction < 1.0 && !startsolid` — a trace that STARTS in solid
  (light embedded in a wall, e.g. muzzle flash at eye+70 hugging geometry) counts as visible, so a
  light in geometry keeps lighting instead of going black. Granularity: per face a lattice with
  `OCCL_STRIDE = 2` texels (nodes at 0 and w-1, `occ_nodes(w) = (w-1+1)/2+1 = 1..17`), one trace
  per node, bilinearly interpolated to per-texel visibility (`occ_sample`); measured 10.5 samples
  per face (e1m1 muzzle faces avg 26 texels), ~5.5x fewer traces than per-texel, smooth penumbra
  over ~2 texels (32 world units). Occluded texels keep `OCCL_VIS_OCCLUDED = 30` (12% of the add —
  soft shadow, not black). Per-light grids (`OclLight { have, origin, radius, faces: Vec<OclFace
  { face, gw, gh, v }> }`, sorted by face, binary search `ocl_find`); cache validity = same origin
  and radius did not grow (`radius <= cached + 0.001`), so a decaying explosion is NEVER retraced
  (visibility depends on the origin only) and a static keyed light is traced once; expiry/new
  origin rebuilds. `occl_compose` builds the per-face combined mask (`masks: Vec<Vec<u8>>`
  parallel to `lms.faces`, `w*h` bytes, min over the near lights' grids, empty = fully lit) once
  per changed set (`dirty`). `occl_update` early-returns while `dls.version` and the face count are
  unchanged. Build budget `OCCL_BUILDS_PER_UPDATE = 1`: a frame that spawns several lights (--
  fx-demo: 4) builds one per frame (`version` stays stale while pending, the waiting light is
  unshadowed for that frame) -> per-frame hitch = one light's cost.
  - Cost (llvmpipe, load ~1): ONE point trace = 0.70 us (1000 traces 699 us, 865 hits from the
    e1m1 spawn eye). `--debug-dlight` (radius 260, 150 ahead): 137 faces, 1443 traces, 697 blocked
    (48%), 1.3-1.7 ms per build, compose pass ~0.05 ms; standing = 2 builds total (21-24 frames),
    walking with `--debug-dlight` = a full retrace every frame (debug only: e1m2 firefight with
    the walking debug light + muzzle: 439k traces / 320 frames, 2.35 ms avg, max 5.04 ms).
    Radius-350 explosion (--fx-demo): 175 faces/light, ~1.9k traces, worst single update 2.88 ms
    (before the build budget 4 lights in one frame = 6.69 ms). Normal play smoke (muzzle only):
    1255 traces / 112 faces / 1 build, 1.28-1.35 ms one-time, total 1.35 ms in the whole run;
    fps with vs without occlusion 59.7/60.9 vs 61.3/60.3 (noise; the hitch is the spawn frame).
  - Alias dlights: `alias_dl_occlude(dl_alias_set(...), phys, entity_origin)` drops lights whose
    origin cannot see the entity origin (`occl_ray_clear`), `alias_dl_keep_mask` compacts the flat
    arrays; viewmodel dlights stay unoccluded (gun attached to camera, GLQuake never shadowed it).
    `alias_dropped` in `occl:` counted 0 in the e1m1/e1m2 scripts (no shadowed entity<->light pair
    occurred) — the shared `occl_ray_clear` path is what the lightmap masks use.
  - `--no-dlight-occl` (debug): skips `occl_update` -> masks stay empty = distance-only falloff
    (pre-R12 look) for A/B captures. `--freeze-styles` (debug): all 64 lightstyles pinned to 'm'
    (264) -> the 10 Hz world flicker (R10 friction 1) no longer confounds A/B screenshots.
  - Results (e1m1 spawn, `--debug-dlight`, `--no-flashblend --freeze-styles`, frame 30,
    `--screenshot-at`): lightmap dlight add (pixel - no-dlight baseline) >10: 627,458 px
    unoccluded -> 391,808 px occluded (38% of the lit area removed: the studded arch wall the
    light sits behind + near floor); 697/1443 samples blocked. With halos on: 267,946 px (34.1%)
    dimmed >10 vs `--no-dlight-occl`. e1m2 `--play-look "13,285" --debug-dlight 330`: 158 faces,
    1974 traces, 1154 blocked (58%, walls around the door corners), 2.1-2.5 ms build.
  - Screenshots: `/tmp/opencode/bq_dlight_occl.png` (occluded, halos on), `bq_dlight_occl_before.png`
    (`--no-dlight-occl`), `bq_dlight_occl_lightmap_only.png` / `bq_dlight_occl_before_lightmap_only.png`
    (no-flashblend pair), `bq_dlight_occl_diff.png` (R = dlight add without occlusion, G = with
    occlusion, Y = both: the arch wall is red-only, corridor interior yellow).
- ANISOTROPIC FILTERING: `render.blood` `aniso_level()` = 0.0 when `glGetString(GL_EXTENSIONS)`
  (`ascii_contains`) lacks `GL_EXT_texture_filter_anisotropic`, else `aniso_clamp(glGetFloatv(
  GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT))` = min(8.0, max). `apply_aniso()` sets
  `glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, level)` on the bound texture ONLY
  when level > 1 (no GL call -> no GL_INVALID_ENUM when the extension is absent; glGetError stayed
  0 on llvmpipe). Called from the two mipmapped upload paths: `upload_texture_mips` (world
  textures, pickup model textures) and `upload_texture_linear_mips` (alias skins); sprites, HUD,
  menus, lightmap atlases and sky/turb (unmipmapped) are untouched. `glTexParameterf`/`glGetFloatv`
  are GL 1.0/1.1 -> exported by opengl32 on Windows, no shim needed. Startup log line after
  GL_VERSION: `aniso: on(8x)` (llvmpipe/Mesa 26.1.6 here supports the extension; driver max 16 ->
  capped 8). Cost on llvmpipe: draw 13.47 ms (off) vs 14.97/15.12 ms (4x/8x) -> ~1.5 ms/frame
  software cost, fps 67.9 -> 60.6; 4x is NOT cheaper than 8x on llvmpipe; on a real GPU it is
  ~free. Test `aniso_helpers`. Screenshot `/tmp/opencode/bq_aniso.png` (e1m1 spawn, frozen styles).
- FULL ENTITY INTERPOLATION: `InterpState` now carries angles for every entity and covers brush
  entities. `InterpEntry` (no longer `@derive(Copy)` — 80+ bytes would trip unmarked_copy):
  `{ id, model, from, to, t, last, af, at, alast }`. `angle_wrap(d)` into (-180, 180];
  `interp_angles(a, b, t)` = yaw shortest arc (result wrapped back into (-180, 180]; 350 -> 10 at
  t=0.5 gives 0, 170 -> -170 at t=1 gives -170) and linear pitch/roll. `advance`: same id + new
  `model` -> hard snap of origin and angles (`snaps++`); angle step with |dpitch| or |dyaw| or
  |droll| > `INTERP_SNAP_ANGLE = 90` -> snap (`angle_snaps++`), else rebase from the current
  blended angles with the shared t (`angle_blends++`); an angle-only change pins the origin
  (`from = cur`, `to` kept; an in-flight origin blend keeps running, t restarts) — origin rule
  unchanged (128-unit snap, linear 0.1 s). `play.blood`: brush branch now translates/rotates by
  `interp.origin_at(i)` / `angles_at(i)` (was snapshot origin+angles), BspModel by interpolated
  origin+angles, alias mesh gets interpolated angles, sprites keep interpolated origin (billboard
  ignores angles). Moving brush entities (doors/platforms move every frame in the snapshot) blend
  with the same 0.1 s step, i.e. they trail the server collision position by ~0.1 s at constant
  speed — acceptable, noted. Viewmodel unchanged (attached to the camera). Log: `entity interp:`
  gained `angle_blends=N angle_snaps=M`. Counts: e1m1 smoke 300 frames blends=349 angle_blends=56;
  e1m1 idle 200 frames blends=200 angle_blends=49 (one continuously moving/rotating brush entity);
  e1m2 `walk=120` 300 frames blends=702 angle_blends=146 snaps=3; e1m2 firefight 320 frames
  blends=946 angle_blends=276 angle_snaps=0. Test `interp_math` extended: wrap, shortest-arc
  blend, 10 Hz 30-deg turn at 120 fps (92.5 after one frame), 170 -> -170 +20 through 180,
  >90 snap, pitch/roll linear, model-change snap, angle-only change mid-origin-blend.
- PICKUP BOXES + DLIGHTS: BEFORE this lane `pr.bsp_lms` was one LightmapSet per pickup MODEL
  (shared by all its instances) and its `FaceLightmap` origin/s_step/t_step were model-local
  (from the model's own BSP), so the world-space dlight add compared against model-local texels —
  pickups effectively got lightstyles only. NOW `bsp_model_batches(mut pr, store, ent, o, a, id)`
  is keyed by ENTITY id (`pr.bsp_ids`) with `pr.bsp_models` (model id; an edict reused for another
  model rebuilds the slot), and each instance owns its `LightmapSet` (128^2 atlas), `OcclCache`
  (`pr.bsp_occ`) and `bsp_o`/`bsp_a` (the transform the frames were placed for).
  `bsp_place_frames(lms, data.lightmaps, o, a)` moves each face frame into WORLD space with
  `brush_vertex` (R = Rz(yaw) Ry(+pitch) Rx(roll); origin' = o + R*origin, s_step' = R*s_step,
  t_step' = R*t_step) — the world-space dlight pass, the occlusion tracer and `dl_light_hits_box`
  then work on pickups unchanged. A moved/rotated instance re-places the frames, resets its occ
  cache and dl_version. run_play per frame: for every instance `if !opts.no_dlight_occl {
  occl_update(mut pr.bsp_occ[k], game.srv.phys, pr.bsp_lms[k], dls, snap.time) }` then
  `pr.bsp_lms[k].update_lit(style_strs, snap.time, dls, pr.bsp_occ[k])`. Summary line `pickups:
  instances=N dl_rebuilds=.. occl_builds=.. occl_faces=.. occl_updates=.. occl_mask_faces=..
  occl_traces=.. occl_ms=..`. Verified e1m2 (`--debug-dlight 330/380`): 38 instances,
  `dl_rebuilds=18-298` (pickup atlases rebuilt by dlights), `occl_mask_faces=8-12` (pickup faces
  shadowed), `occl_traces=216-8096`; e1m1 smoke: 20 instances, `dl_rebuilds=0` (no dlight reaches
  one in that walk). Crop A/B (`--map e1m2 --play-look "13,285" --debug-dlight 380
  --no-flashblend --freeze-styles` vs no light): blue pickup box at (388-432,400-470) +4.0/+6.1/+6.0
  mean rgb (bluish, max +22), small box at (452-500,395-425) +10.9/+9.6/+3.9 (max +86).
  Screenshot `/tmp/opencode/bq_pickup_dlight.png` vs `bq_pickup_dlight_base.png`.
- PNG SCREENSHOTS: skipped. `screenshot.blood` already writes valid PNGs with STORED deflate
  blocks (2,360,744 bytes for 1024x768 RGB); adding LZ77 + fixed-Huffman in Blood is >200 lines
  (match finder, bit writer, distance codes) and would run per capture in the interpreter — not
  worth it for a debug screenshot; stored deflate is fine on disk.
- Gates: workspace `blood check` ok, `blood lint` 0, `blood test` 234/234 (engine 62/62,
  `--engine native`), engine `blood build` ok. Smoke `--frames 300 --play-input
  "walk=60,jump=8,fire=20" --mute`: 300/300, glGetError 0, fps 60.0-60.6 frame 16.7-16.9 ms
  (draw 14.9 ms; with `--no-dlight-occl` 61.3/16.5, without aniso 67.9/14.9), `dlights: spawned=1
  active_peak=1 rebuilds=1 ... dl_faces=112`, `occl: traces=1255 traces_last=0 blocked=625
  builds=1 faces=112 updates=3 mask_faces=0 total_ms=1.35 max_ms=1.28`, `pickups: instances=20
  dl_rebuilds=0 ... occl_ms=0.09`, `entity interp: blends=349 ... angle_blends=56 angle_snaps=0`.
  `--fx-demo --frames 120`: glGetError 0, 4 lights, `occl: builds=4 faces=700 traces=7424
  max_ms=2.88 total_ms=11.45`. `--debug-dlight --frames 60`: glGetError 0, `occl: builds=2
  faces=274 traces=2886 blocked=1394 max_ms=1.36`. `--no-flashblend` variant the same.
- Friction: (1) Blood fixed-array index init: `let idx: [u32; 32] = [0; 32]` is ALL ZERO, not "none"
  — using 0xFFFFFFFF as the "no grid" sentinel without initialising every slot per face trapped
  (`bounds_check ... len 0`) as soon as a near light had no grid (pending build); reset `idx[k] =
  0xFFFFFFFF` for k in 0..n at the start of each face. (2) `let lms = pr.bsp_lms[slot]` borrows
  `pr` and blocks `pr.bsp_lms[slot] = lms` (view_escapes) — pass the indexed element straight to a
  `mut` param (`bsp_place_frames(mut pr.bsp_lms[slot], ...)`). (3) `let mut` is refused and `let x:
  [str] = if c { a.view_of() } else { b.view_of() }` IS allowed (slice-typed local from an if) —
  used for the `--freeze-styles` slice. (4) Test names vs fns: `angle_wrap`/`interp_angles` are
  fns, tests named `occl_lattice_math`, `occl_alias_compact`, `aniso_helpers`. (5) Angle
  interpolation wraparound subtleties: `interp_angles` wraps the yaw RESULT into (-180,180], so
  `interp(170, -170, 1.0) = -170` but `interp(350, 10, 0.25) = -5` (not 355) and a snap of
  angles [0,300,0] renders as -60 — tests must expect the wrapped value. (6) A/B screenshots
  without `--freeze-styles` are useless (style flicker moved ~34% of pixels between identical
  runs); with frozen styles the occlusion diff is exactly the dlight add. (7) The dlight add on
  wall lightmaps is a sum with no normal term, so a light BEHIND a wall lights the wall's front
  face in the pre-R12 look — that is why the occlusion diff is so large (arch wall front face
  fully lit before, shadowed now), not a bug.

## Scars (blood 0.0.30, R13: performance pass — section timers, lightmap partial style updates, VBOs, alias mesh cache, turb sin table)

- Files: `timings.blood` (new: `Timings`, `tm_avg_us`, `timings_draw_line`/`timings_more_line`/
  `timings_loop_line`, test `timings_avg`); `debug.blood` (`DebugInfo.sec_draw`/`sec_more`/`sec_loop`,
  FULL overlay page adds 3 lines, tests); `lightmap.blood` (`LightStyles.animate_mask`,
  `lm_face_uses_style`, `lm_update_faces`, `lm_merge_dirty` + `DirtyBlock`/`DirtyRect`,
  `lm_update_faces`/`update_dlights`/`update_lit` rewritten, `LightmapSet.dirty/style_faces_total`,
  `LM_GL_UNPACK_ROW_LENGTH`, test `lm_partial_update_math`); `render.blood` (`lit_vbo_upload`,
  `delete_lit_vbo`, `draw_lit_vbo`, `lit_pass_begin`/`draw_lit_vbo_pass`/`lit_pass_end`,
  `ViewFrustum`/`view_frustum`/`frustum_has_sphere`/`sphere_in_view`, test `sphere_cull`, VBO
  externs); `world_scene.blood` (`LitBatch.vbo`/`bsph`, `TurbBatch.mesh`/`bsph`, `turb_make_mesh`,
  `flat_bounds_sphere` (+test), `upload_lit_vbos`/`upload_scene_vbos`/`delete_scene_vbos`/
  `draw_lit_batches`, `draw_world_scene(mut scene, camera, aspect, realtime, mut tm)`, `draw_turb`
  rewrite, `turb_vert_count`/`sky_vert_count`); `entity_models.blood` (`mdl_mesh_blend_dl_into`,
  `alias_dl_eq`, per-mesh shade LUT, test `alias_shade_lut_exact`); `play.blood` (`PlayRender.
  alias_mesh`/`vm_mesh`/`alias_rebuilds`/`alias_reuses`, `AliasCacheEntry`, `alias_mesh_prepare`,
  `tm` section timers, `load:` line, `--fixed-dt` dt, summary `draw sections:`/`loop sections:`,
  pickup VBO upload/free, `draw_snapshot_entities(..., aspect, ..., mut tm)`, `draw_viewmodel(...,
  move dl, mut tm)`); `window.blood` (`--fixed-dt`, free-fly `fr_dt`, `draw_world_scene(mut scene,...,
  aspect, ..., mut tm)`, `draw_brushes(..., fr)`); `gl_loader_win.c` (glGenBuffers/glBindBuffer/
  glBufferData/glDeleteBuffers for Windows; `clang --target=x86_64-pc-windows-msvc -fsyntax-only`
  passes).
- INSTRUMENTATION: `Timings` accumulates ns per section (one `std.perf.now_ns` pair per guard, ~25
  guards/frame, <3 us; overhead checked: fps before/after instrumentation 64.8-67.2 Xvfb, 120/481
  GPU — unchanged). Summary lines: `draw sections: clear_us world_us sky_us turb_us brush_us bsp_us
  alias_cpu_us alias_gl_us alias_rebuilds=N alias_reuses=M sprite_us vm_cpu_us vm_gl_us fx_us halo_us
  tint_us hud_us msgs_us overlay_us` and `loop sections: events_us dlight_us occl_us lm_us sound_us
  shot_us draw_us swap_us frame_us frames=N`. F3 overlay FULL page adds 3 short lines (<=63 chars):
  `sec draw: clr .. wld .. sky .. trb .. brs .. bsp ..`, `sec more: alC .. alG .. vm .. fx .. halo
  .. hud .. ovl ..`, `sec loop: ev .. dl .. occl .. lm .. snd .. draw .. swap ..`. `blood profile
  --lines` needs `perf` (not installed) and `--sample` needs libprof.so -> the in-engine timers are
  the profiler.
- WHERE THE TIME WENT (baseline, before any R13 optimization):
  - Xvfb llvmpipe 1024x768, `--frames 300 --play-input "walk=60,jump=8,fire=20" --mute`: fps 64.3-
    64.6 frame 15.7 ms draw 13.9-14.0: world batches ~5.5 ms (mostly 40k world verts vertex work, NOT
    fill — 320x240 gave the same), vm_gl 5.6 ms (viewmodel fill — llvmpipe raster), alias_cpu 0.71,
    alias_gl 0.76, turb 2.24 (hidden inside "world" until split!), brush 0.35, bsp 0.28, hud 0.09,
    clear 0.04; lm avg 0.80 ms, max 5.8 ms, 45-46 style rebuilds (fill 2.94-2.97 ms + upload
    1.64-1.65 ms each).
  - Omen DP-3 1024x768: vsync 120 fps frame 8.33 draw 2176 swap 5670 lm avg 355 max 5016; novsync
    496.5 fps frame 2.04 draw 1939. Section split showed world batches only ~20 us (after VBO) /
    ~250 us (client arrays) — 889 us of the 1.13 ms "world_us" was `draw_turb` (2 sin_cos per vertex
    over 44,730 subdivided verts in e1m1: `turb_verts=44730`)! Lesson: instrument inside
    `draw_world_scene` before blaming world batches.
- OPTIMIZATIONS (all visual-preserving; fixed-dt A/B below):
  1. Lightmap style updates are PARTIAL: `LightStyles.animate_mask` returns a bitmask of changed
     styles; `lm_face_uses_style` selects faces; `lm_update_faces` refills only those faces (e1m1
     style 1 touches ~120 of 4563 faces = 2.6%; style_faces=4740-4911 per 300 frames) and dlight-
     dirty faces (`n > 0 || lit`), blits each block into `pixels`, queues it in `lms.dirty`
     (`DirtyBlock`), then `lm_merge_dirty` coalesces the shelf-pack-ordered blocks into per-row
     `DirtyRect`s uploaded with `glTexSubImage2D` + `GL_UNPACK_ROW_LENGTH` (0x0CF2, reset to 0
     after) from `px[off..]` (computed slice of the atlas Vec). `update_lit` no longer calls
     `fill_lit` on style changes (`fill_lit` stays for initial fill/tests). Counters: `fill_ns`
     = fill pass, `upload_ns` = upload pass, `full_rebuilds` = style updates, `style_faces_total`.
     RESULTS: Xvfb lm avg 797-809 -> 41-43 us, max 5813 -> 1492-1531, fill 2944-2971 -> 146-149,
     upload 1641-1650 -> 74-76; GPU vsync lm avg 355 -> 31, max 5016 -> 1594, fill 3142 -> 189,
     upload 601 -> 48; GPU novsync avg 123 -> 12, max 5800 -> 1013.
  2. Alias mesh cache: `AliasCacheEntry { valid, id, model, cur, prev, blend, t, o, a, shade, dl,
     mesh }` per snapshot index (parallel to `light_cache`, keyed by entity id) + `vm_mesh` for the
     viewmodel; `alias_mesh_prepare(mut e, mdl, id, model, cur, prev, blend, t, o, a, shade, move
     dl)` returns true (reuse) while every input is identical, else stores them and rebuilds INTO
     `e.mesh` via `mdl_mesh_blend_dl_into` (clear + push, capacity kept). `alias_dl_eq` compares
     AliasDlights (count + rad[4] + org/col[12]). Caches cleared in `clear_play_textures`.
     `alias_rebuilds=1828 alias_reuses=7172` (novsync smoke), `6251/2749` at 120 fps (blends last
     ~12 frames at 120 fps, so animated aliases legitimately rebuild more). GPU alias_cpu 631 ->
     34-47 us (novsync).
  3. Per-mesh shade LUT in `mdl_mesh_blend_dl_into`: `alias_vertex_light` went through
     `alias_shade_dot` = sin_cos + pow PER VERTEX; the shade vector depends only on yaw ->
     `shade_tab[162]` built once per mesh with the exact same operation order; colour read per
     vertex from `shade_tab[lni]`. Test `alias_shade_lut_exact` asserts bit-exact equality with
     `alias_vertex_light` for 6 yaws x 3 pitches and the into-variant round trip.
  4. VBOs for static lit geometry (world batches, brush submodels, pickup instances):
     `LitBatch.vbo` filled by `upload_lit_vbos`/`upload_scene_vbos` (map load) and in
     `bsp_model_batches` (pickup create); `draw_lit_batches(batches, fr, cull)` takes a shared
     `lit_pass_begin()/lit_pass_end()` run when every batch has a VBO AND a lightmap (8 GL calls per
     batch instead of ~30: bind buffer, 4 array offsets, 2 texture binds, draw), else the isolated
     `draw_lit_batch`/`draw_lit_vbo`; `LitBatch.mesh` is kept for the fallback + vertex count.
     Buffers deleted in `clear_play_textures` (pickups), changelevel, run_play exit, free-fly exit.
     Net: world batches GPU ~250 us -> ~20-27 us (llvmpipe ~300 us saved). `lit_vbo_upload` copies
     the mesh with one trailing 1.0 float (see colour-pointer note below).
  5. `draw_turb`: 256-entry sin table built once per call with the exact `turb_sin_idx` expression
     (bit-identical), per-frame uv-only update of the `TurbBatch.mesh` built once at load (8 floats
     per vertex; only floats +3/+4 rewritten), no per-frame Vec growth. e1m1 has 44,730 turb verts.
     GPU turb 889 -> 275-337 us, Xvfb 2235 -> 1399-1416 us.
  6. Frustum culling: `ViewFrustum` (eye, rolled basis, tan_x/tan_y from DEFAULT_FOV_Y + aspect,
     built once per frame — no per-batch trig) + `frustum_has_sphere` (6 conservative plane tests)
     + `flat_bounds_sphere` (AABB centre, half diagonal; r = 0 never culled). World `LitBatch.bsph`
     and `TurbBatch.bsph` culled in `draw_lit_batches(..., fr, true)` / `draw_turb(..., fr)`; brush
     submodel and pickup batches are map/local space -> `cull=false`. (At the e1m1 spawn view
     nothing is culled: batches are grouped by texture across the map so their spheres span it, and
     the slime pit is in the frustum but behind walls; the cull helps looking away.)
  7. `--fixed-dt MS` (Options.fixed_dt; play + free-fly): constant frame delta instead of the wall
     clock so a scripted run is frame-deterministic (player position, 10 Hz animation, interp,
     sky/turb scroll) and two builds at different fps compare pixel-for-pixel. `--freeze-styles`
     alone was not enough.
  8. `load: engine_geom_ms=.. game_ms=..` at boot: e1m1 ~63-71 ms engine geometry (BSP parse, world
     build, lightmap atlas fill, texture upload, VBO upload) + ~40 ms `bqgame.load_game_skill`.
- RESULTS (old = baseline binary built in a worktree with ONLY `--fixed-dt` added; same script):
  - Xvfb 1024x768 smoke: fps 64.3-64.6 -> 75.9-76.8, frame 15.7 -> 13.0-13.2 ms, draw 13.9-14.0 ->
    12.1-12.3 ms. New sections: clear 31-32, world 2907-2927, sky 81-84, turb 1399-1416, brush
    340-342, bsp 270-271, alias_cpu 247-254, alias_gl 738-739, vm_gl 5403-5405, hud 73-75, fx 4,
    msgs 12; loop: events 6, dlight 1, occl 5, lm 34-35, draw 11.6-12.1 ms, swap ~0.7, frame
    12.5-13.1.
  - Omen DP-3 1024x768 vsync: fps 120.0 -> 122.7, draw 2176 -> 1199 us (swap 5670 -> ~7000: the
    frame waits on vsync), lm avg 355 -> 31, max 5016 -> 1594. Sections: clear 22, world 27, sky
    15, turb 297, brush 63, bsp 51, alias_cpu 244 (6251 rebuilds at 120 fps), alias_gl 93, vm 8,
    hud 11; loop events 10, occl 5, lm 20, draw 865, swap 7383.
  - Omen DP-3 1024x768 novsync: fps 496.5 -> 1570.5, frame 2.04 -> 0.65 ms, draw 1939 -> 574 us.
    Sections: clear 23, world 22, sky 13, turb 337, brush 54, bsp 55, alias_cpu 47, alias_gl 114,
    hud 9; loop events 6, occl 5, lm 11, draw 721, swap 185/33, frame 964.
  - Omen DP-3 1920x1080: vsync fps 120 -> 120 (draw 2249 -> 905 us); novsync 485.9 -> 1516.3 fps,
    frame 2.10 -> 0.67 ms, draw 1976 -> 595 us.
  - `--fx-demo --frames 150` Xvfb: fx_us=319 with 3024 particles (alive_end 1024), fps 91.4,
    glGetError 0. Sound (unmuted Xvfb): sound_us=11, mixed_frames=169432/300 frames, 7 sounds
    decoded, audio=on -> not a bottleneck. `--debug-dlight --frames 60`: occl total 3.2 ms max 1.65,
    glGetError 0.
- VISUAL A/B (`--freeze-styles --fixed-dt 16.6667`, Xvfb, old vs new, ImageMagick AE of 1024x768):
  `--play-input "walk=60,jump=8,fire=20" --frames 150 --screenshot-at 120`: 1164 px differ (0.15%;
  blue channel only, +<=18) = the 2 pickup boxes' last-vertex colour (see below); idle
  (`jump=60`): 0; static frame 50: 49 px (same box); `--debug-dlight --frames 60 --screenshot-at
  50`: 49 px; free-fly water (`--freefly --spawn 1002,1960,-380,90 --frames 40 --screenshot-at 30`):
  0 px (turb rewrite is bit-identical). Baseline old-vs-old walk = 0 px (so these are real R13
  deltas, all from the pickup last-vertex colour).
- COLOUR-POINTER QUIRK (kept for visual parity): the lit vertex layout is x,y,z,u0,v0,u1,v1,r,g,b
  (10 floats) but `draw_lit_mesh` has always pointed the colour array at float 8 = (g, b, NEXT
  vertex's x). Fixed-function clamps coordinates >1 so white world vertices render white, and the
  mesh's LAST vertex reads one float PAST the Vec (stable heap garbage in practice; pickups read
  ~0, world meshes >=1). "Fixing" the pointer to float 7 changed 2956 px vs baseline (faces where
  next.x < 1 or < 0) -> reverted. The VBO path uses offset 32 (float 8) and pads the uploaded
  data with one trailing 1.0 so the last vertex reads 1.0; pickups' baseline garbage was ~0, hence
  the residual 49-1164 px above. A proper fix is a padded stride-11 layout (insert a pad float
  after v1 so colour at float 8 is the real r,g,b) for both paths + VBOs at once.
- REMAINING BOTTLENECKS / IDEAS: GPU novsync (0.65 ms) is turb (300-340 us: 44.7k verts uv rewrite
  in Blood + 1.43 MB client upload per frame) and alias CPU (up to 244 us at 120 fps while
  animated aliases blend). Ideas: turb static pos/colour VBO + dynamic uv VBO (glBufferSubData) or
  precomputed uv tables per wave phase; world/brush/pickup geometry as one buffer; portal/leaf
  occlusion culling (frustum cull cannot remove the behind-walls slime pit); lightmap dlight path
  for muzzle flashes was not re-measured this lane. llvmpipe is rasterization-bound (vm_gl 5.4 ms,
  world 2.9 ms vertex work, turb 1.4 ms, alias_gl 0.74) — nothing more without LOD.
- GATES: workspace `blood check` ok, `blood lint` 0, `blood test` 239/239 (engine 67/67,
  `--engine native`), engine `blood build` ok; `gl_loader_win.c` syntax-checked for windows-msvc.
- Friction: (1) A failed `cp` ("same file") in an `&&` chain aborted the chain before a worktree
  `cd`, so the next `blood build` + `cp` silently overwrote the baseline binary with the NEW build
  and the A/B compared new-vs-new (AE 0!). Verify a baseline binary by md5/size or by a new
  output line being ABSENT. (2) GL_TEXTURE_COORD_ARRAY client state is per CLIENT-ACTIVE texture
  unit: enabling it once while `client_active_texture` is TEXTURE0 leaves unit 1's array disabled
  -> unit 1 samples texcoord (0,0) -> the whole world rendered ~3x darker when switching to the
  shared lit pass (680k-px diff); must `client_active_texture(TEXTURE1)` before enabling it. (3)
  In a lit pass with both units ON, a batch with `tex1 == 0` would sample the previous batch's
  unit-1 texture -> `draw_lit_batches` only takes the pass path when every batch has a VBO and a
  lightmap. (4) Wall-clock dt makes scripted A/B useless across builds (different fps -> different
  walk distance/animation frame: ~700k px); add/keep `--fixed-dt`. (5) Blood 0.0.30: `.len()` is
  u64 (no `.to_u64()`); an indexed element view (`let vs = batches[bi].verts.view_of()`) blocks
  writing a sibling field (`LenderKilled`) — index directly; a fixed-array literal `[0; 32]` is
  all zeros (not "none"); `std.num.parse_f64` needs the `try { .Some(..?) } catch { std.Malformed {
  .. } => .None }` pattern; `run_3d_loop(..., mut scene)` at call sites when the callee mutates.

## Scars (blood 0.0.30, R14: VSync option + cfg persistence, console scripting: exec/autoexec/alias/unalias/wait/echo)

- FILES: `settings.blood` (`Settings.vsync`, `parse_bool_token`, `on_off_text`, `settings_text`
  `vsync=1|0`, `parse_settings` `vsync=` key, `settings_line` ` vsync=on|off`, tests);
  `window.blood` (`Options.vsync: Option<bool>` — `.None` default, `--novsync` `.Some(false)`, new
  `--vsync` `.Some(true)`; `effective_settings` applies it; `run()` swap interval from
  `disp_settings.vsync`; USAGE; tests); `menu.blood` (`OptionsView` Copy struct
  `{sens,invert,mode,width,height,vsync}` + `options_view(settings)`; `options_value(i, ov)`,
  `menu_row_label(kind, i, ov)`, `draw_menu(..., ov, mesh)`; Options = 6 rows: 0 Mouse Sensitivity,
  1 Invert Mouse Y, 2 Display Mode, 3 Resolution, 4 VSync, 5 Back; `menu_math`); `play.blood`
  (`ACT_OPT_VSYNC = 16`, `apply_vsync`, `persist_settings`, `settings_changed(s, cfg,
  display_dirty, vsync_dirty, out)`, `vsync_dirty`, console `vsync`, `DebugInfo.vsync =
  settings.vsync`, `draw_menu(..., options_view(settings), ...)`; plus the scripting refactor
  below); `console_script.blood` (new: `split_statements`, `split_script`, `join_statements`,
  `count_statements`, `tokenize_args`, `AliasEntry`, `AliasTable`, `alias_substitute`,
  `AliasStep`/`alias_step`, `ScriptState`/`take_deferred`, `EXEC_MAX_DEPTH`,
  `ALIAS_MAX_DEPTH`, tests `console_tokenizer`, `console_alias_math`).
- VSYNC: persisted as `vsync=1|0` in bloodquake.cfg (`parse_bool_token` accepts
  1/0/true/false/on/off/yes/no case-insensitively; missing/garbage -> true, old cfg tolerant).
  Precedence: cfg value loaded, CLI `--novsync` / `--vsync` override for the session only.
  `persist_settings(s, cfg, display_dirty, vsync_dirty)` is what gets written to the cfg: live
  sens/invert, cfg display fields unless `display_dirty`, cfg vsync unless `vsync_dirty` — so
  CLI overrides are never written back (also fixes the older wrinkle where any in-game settings
  change with `--width`/`--novsync` active wrote the CLI value into the cfg). All saves
  (`settings_changed` on every user change, exit `to_save`) go through it; `vsync_dirty` is set
  only by user toggles (Options row / console). Overlay `vsync=true|false` now shows
  `settings.vsync` (effective), not `opts.vsync`.
  Options row 4 "VSync: On|Off": Enter / click / Left / Right toggle; `menu_enter(MENU_OPTIONS, 4)
  = ACT_OPT_VSYNC`, 5 = ACT_OPT_BACK, >5 = ACT_NONE; click branch treats rows 1 and 4 via
  `menu_enter`; Left/Right (ACT_OPT_DEC/INC) on `menu_sel == 4` toggle. Console
  `vsync [on|off|0|1|true|false]` (no argument = toggle; bad token = usage line). Every toggle
  calls `apply_vsync` = `Sdl.gl_set_swap_interval(1|0)` immediately + log
  `vsync: swap interval N (rc=..)` + `settings_changed` (`settings: ... vsync=on|off (saved=true)`).
  `--help`/USAGE lists `--novsync`, `--vsync`, the VSync row and console `vsync`.
  Verified on Xvfb :99 (rc=-1 = SDL has no swap-interval control there, harmless; the call still
  logs): `--console-cmd "vsync off"` -> `vsync: swap interval 0 (rc=-1)`, `settings: sensitivity=1.00
  ... vsync=off (saved=true)`, cfg gets `vsync=0`; restart without CLI -> `swap interval: 0` +
  `settings: ... vsync=off (bloodquake.cfg)`; cfg `vsync=1` + `--novsync` -> `swap interval: 0`,
  cfg stays `vsync=1`; cfg `vsync=0` + `--vsync` -> `swap interval: 1`, cfg stays `vsync=0`; bare
  `vsync` toggles (`vsync = on`, cfg `vsync=1`); interactive console via XTest (grave, type
  `vsync off`, Return) -> same log lines + cfg `vsync=0`; XTest menu drive Esc -> Down x4 -> Return
  (Options) -> Down x4 -> Return (VSync) -> `vsync: swap interval 0`, `settings: ... vsync=off
  (saved=true)`, cfg `vsync=0`; screenshot `/tmp/opencode/bq_r14_options_after.png` shows the 6
  rows with `VSync: Off` highlighted and `Back` below it (rows still fit above the hint line:
  last row bottom 525 < 688).
- CONSOLE SCRIPTING — ONE COMMAND PATH: the old inline `if console_exec.len() > 0 { ... }` chain in
  run_play became `execute_command(mut console, mut cf: CmdFlags, mut settings, cfg, mut game,
  window, level, mut out, mut script: ScriptState, stmt)` (engine commands + `game.console_command(
  stmt)` fallback) and `run_text(...)` (split_script -> per statement). Typed console Enter,
  `--console-cmd`, deferred `wait` entries, `exec <file>`, `autoexec.cfg` and alias expansions all
  call `run_text` — there is no second dispatch path. `CmdFlags` (@derive(Copy)) carries the
  loop-local state the dispatcher may change (`pending`, `display_dirty`, `vsync_dirty`,
  `first_frame`, `disp_report_in`, `console_want_close`, `shot_pending`); run_play copies its
  locals into `cf` before a dispatch and back after (the loop body keeps plain locals). The
  scripting state local is called `cscript` in run_play (`script` is already the `PlayScript`).
  `console.commands` now counts executed STATEMENTS (each expanded alias statement too), not
  dispatched lines.
- LINE PARSING (`console_script.blood`, pure): `split_statements(line)` splits on `;` outside
  double quotes, `//` outside quotes starts a comment to the end of that line, trims, drops empty
  statements, tolerates CRLF; `split_script(text)` = per-line `split_statements` flattened (a `//`
  comment only eats its own line — the first exec run failed because the multi-line file was fed to
  the single-line splitter and the header comment swallowed everything!); `tokenize_args(s)`:
  whitespace-separated, double quotes group a token (quotes stripped, `""` -> empty token), no
  backslash escapes; `join_statements(stmts, from)` rebuilds a `; `-joined remainder;
  `count_statements(text)` = split_script length.
- `exec <file>`: reads the text with `std.sys.Fs.read_text(fname)` (relative to the engine cwd or
  absolute), prints `execing <file>`, runs it through `run_text` with `script.exec_depth + 1`;
  missing/unreadable -> `couldn't exec <file>`; `script.exec_depth >= EXEC_MAX_DEPTH (8)` ->
  `exec: too many nested execs (<file>) — depth limit 8` (that level's remaining commands still
  run as the recursion unwinds). Nested exec works (a.cfg `exec b.cfg` -> b runs, then a
  continues).
- `autoexec.cfg`: at startup in run_play right after the settings/console setup and before the
  loop (`std.sys.Fs.exists("autoexec.cfg")`), logs `console: autoexec.cfg (N commands)` (N =
  statements) and runs through `run_text`; silent when missing; `wait` remainders it pushes run
  from frame 1; a `quit`/`exit` in it sets `running = false` (loop skipped); display/vsync/first
  frame flags are copied back like a normal dispatch. Verified: autoexec with `echo autoexec-ran`,
  `alias heal ...`, `sensitivity 0.9` -> those log lines + `settings: sensitivity=0.90 ...
  (saved=true)`.
- ALIASES (`AliasTable` in `ScriptState.aliases`, session only, NOT persisted): `alias <name>
  <value...>` defines/replaces (name lowercased; value = the remaining argument tokens joined by
  one space, so quotes are stripped: `alias heal "give health; give shells 10"` -> value `give
  health; give shells 10`); `alias <name>` shows `alias <name> = <value>` (or `alias: <name> not
  defined`); `alias` alone -> `alias: N defined (name1, name2)`; `unalias <name>` -> `unalias
  <name>` / `unalias: <name> not defined`. Expansion happens in `run_text` via `alias_step(t,
  depth, stmt)`: if the first token names an alias, the value is substituted and run through
  `run_text` recursively (so its `;` split into statements and further aliases expand), depth+1
  up to `ALIAS_MAX_DEPTH (8)` -> `alias: too many nested aliases (<name>)`. Substitution
  (`alias_substitute`): `$1`..`$9` = the extra TOKENS after the alias name (missing -> empty), `$*`
  = all extra tokens joined by one space, `$$` = literal `$`, any other `$x`/trailing `$` kept
  verbatim; values are inserted verbatim and then re-tokenized (quotes in the invocation do not
  survive into the substituted text — same as Quake's Cmd_Args).
- `wait`: handled in `run_text`; pushes the remaining statements of the current list (joined with
  `; `) as ONE deferred entry into `ScriptState.deferred` and stops the current list. run_play
  takes at most one deferred entry per frame and runs it through `run_text` (a `wait` inside
  exec/alias text defers that text's remainder). Priority: deferred entries run ahead of the
  `--console-cmd` queue, only while in-game and the console is closed (a deferred `map e1m2` etc.
  would wait for the console to close like normal commands). Verified: `--console-cmd "echo
  before; wait; echo after"` with `--frames 3` logs only `echo before`, with `--frames 6` logs
  `echo after` too.
- `echo <text>`: prints the rest as a console line (`console: <text>`).
- `help`/`cmdlist` now lists `script: exec <file>, echo <text>, wait` / `alias [name] [value],
  unalias <name>` / `(autoexec.cfg runs at startup; ; splits, // comment)` (all lines <= 63 chars
  at scale 2.0); USAGE has a `scripting:` paragraph.
- RUNTIME VERIFICATION (Xvfb :99, scratch cwd /tmp/opencode/r14-run, all glGetError 0): test.cfg =
  `// header`, `echo hello; god`, `alias heal "give health; give shells 10"`, `heal`, `wait`,
  `echo after-wait`, `map e1m2` run via `--console-cmd "exec test.cfg" --frames 70`: log shows
  `console: > exec test.cfg`, `console: execing test.cfg`, `console: > echo hello`, `console:
  hello`, `console: > god`, `console: godmode ON`, `console: > alias heal ...`, `console: alias
  heal = give health; give shells 10`, `console: > give health`, `console: > give shells 10`,
  `console: > echo after-wait`, `console: after-wait`, `console: > map e1m2`, `play: changelevel
  -> e1m2`, `console: commands=8`, 70/70 frames, glGetError 0. Missing exec: `couldn't exec
  nope.cfg`. Self-recursive exec: error line once, 25 commands (8 levels + unwinds' `echo never`).
  Alias show/listing/unalias/`$1`/`$*`/`$2`/`alias loop "loop"` -> `alias: too many nested
  aliases (loop)`. `--console-cmd` still splits its own argument on commas (pre-existing quirk:
  quoting commas inside it is not supported — use exec/alias for anything with commas).
  Interactive console via XTest (grave / type `vsync off` / Return) works through the new path.
  300-frame smoke (`walk=60,jump=8,fire=20`, muted): `console: commands=0`, 300/300, glGetError 0;
  `--fx-demo` glGetError 0.
- GATES: workspace `blood check` ok, `blood lint` 0, `blood test` 241/241 (engine 69/69
  `--engine native`), engine `blood build` ok. Only engine files touched (`menu.blood`,
  `play.blood`, `settings.blood`, `window.blood`, `console_script.blood` new); test cfgs were
  written only in the scratch cwd; no git-commit.
- Friction: (1) Blood string literals interpolate `$x` — a literal dollar is `$$` in ANY string
  literal, including test expectations (`"$x stays"` is a compile error `unbound_name x`; write
  `"$$x stays"` and the expected `== "$$x stays"` means the runtime string `$x stays`). (2) Two
  `script` locals: the console scripting state is `cscript` in run_play. (3) `CmdFlags` (all-value
  struct) needs `@derive(Copy)` for the lint; adding a second bool parameter to Options helpers
  tripped `bool_param_flag` -> grouped into the Copy `OptionsView` struct (also cleans up
  `draw_menu`'s 12-arg signature). (4) The old inline console block already logged `console: >
  line` and incremented `console.commands`; keeping that in the new `execute_command` header while
  the extracted body still had those two lines produced a double echo + commands=2 — check the
  seam when extracting code textually. (5) `split_statements` is line-oriented (`//` to end of
  line); multi-line scripts MUST go through `split_script` (or a header comment eats the file).
  (6) `exec` output ordering: `console: > stmt` lines are logged as statements run, so an alias
  invocation shows only its expanded statements, not the invocation itself.

## Scars (blood 0.0.30, R15: GLSL fragment-shader liquid (turb) surfaces + fixed-function vertex-warp fallback)

- FILES: `liquid_shader.blood` (new: `LIQUID_VS`/`LIQUID_FS` CStr constants, `LiquidShader`,
  `liquid_shader_init`/`liquid_shader_free`/`liquid_shader_off`, `liquid_text`, `LiquidParams`,
  `liquid_params`, `liquid_kind_from_name`/`liquid_kind_text`, `turb_warp_uv`, `turb_fast_uv`,
  test `liquid_params_math`); `render.blood` (GLSL externs in `Gl`, `vbo_upload_f32`);
  `world_scene.blood` (`TurbBatch.fast_mesh`/`fast_vbo`/`fast_verts`/`liquid`, fast mesh built in
  `convert_world_batches` kind 2, `upload_turb_vbos`/`delete_turb_vbos` called from
  `upload_scene_vbos`/`delete_scene_vbos`, `draw_turb(batches, realtime, fr, liquid)` split into
  `turb_draw_shader` + `turb_draw_vertex_warp`, `draw_world_scene(..., liquid)`,
  `turb_fast_vert_count`, `turb_liquid_summary`, `WS_GL_*` shader-pass constants);
  `play.blood` (liquid init/log/pass/summary/free in `run_play`); `window.blood`
  (`Options.no_shader_liquid`, `--no-shader-liquid`, USAGE, option test, free-fly loop init/log/
  draw/free); `gl_loader_win.c` (16 lazy GLSL wrappers).
- GL ENTRY POINTS ADDED to `Gl` (all GL 2.0, verified exported by Linux libGL via `nm -D
  /usr/lib/x86_64-linux-gnu/libGL.so`: T glCreateShader, glDeleteShader, glShaderSource,
  glCompileShader, glGetShaderiv, glGetShaderInfoLog, glCreateProgram, glDeleteProgram,
  glAttachShader, glLinkProgram, glGetProgramiv, glGetProgramInfoLog, glUseProgram,
  glGetUniformLocation, glUniform1f, glUniform1i): `create_shader`, `delete_shader`,
  `shader_source(shader, count, @ptr [u64] ptrs, @ptr [i32] lens)`, `compile_shader`,
  `get_shader_iv`, `get_shader_info_log`, `create_program`, `delete_program`, `attach_shader`,
  `link_program`, `get_program_iv`, `get_program_info_log`, `use_program`,
  `get_uniform_location(prog, std.ffi.CStr) -> i32`, `uniform_1f`, `uniform_1i`. Windows:
  same 16 symbols as wrappers in `gl_loader_win.c` (SDL_GL_GetProcAddress lazily; NULL -> return
  0 / no-op / -1 so an ancient driver just fails `glCreateShader() == 0` -> fallback).
  `clang --target=x86_64-pc-windows-msvc -fsyntax-only -Wall -Wextra -Werror gl_loader_win.c`
  clean.
- BLOOD -> glShaderSource: the GLSL lives in `pub const LIQUID_VS: std.ffi.CStr = c"..."` /
  `LIQUID_FS` constants (c-string literals: `\n` escapes AND real embedded newlines both work;
  `$` never appears in the source; no runtime str->CStr arena needed). `liquid_compile` builds
  `let ptrs: [u64; 1] = [src.as_ptr()]` and `let lens: [i32; 1] = [src.len().to_i32()]` and calls
  `Gl.shader_source(sh, 1, ptrs, lens)`; uniform names are `c"tex"`/`c"time"`/`c"amp"`/`c"freq"`/
  `c"speed"` literals. (A scratch experiment showed `std.ffi.cstr_static("...")` also exists, but
  `c"..."` constants are simpler.)
- SHADER (GLSL 1.20, `#version 120`, compatibility built-ins):
  - VS: `gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex; gl_FrontColor = gl_Color;
    gl_TexCoord[0] = gl_MultiTexCoord0;` — gl_Vertex/gl_Color/gl_MultiTexCoord0 are fed by the
    legacy client arrays / VBO byte offsets under a bound program on Mesa llvmpipe AND NVIDIA
    (verified); writing `gl_FrontColor` explicitly is required for the FS's `gl_Color`.
  - FS: `uv = gl_TexCoord[0].st; ph = time * speed; w.x = uv.x + amp * sin(uv.y * freq + ph);
    w.y = uv.y + amp * sin(uv.x * freq + ph); gl_FragColor = texture2D(tex, w) * gl_Color;` —
    uniforms `tex` (sampler, unit 0), `time` (realtime seconds, set once per pass), `amp`, `freq`,
    `speed` (per batch from `liquid_params`). With a program bound the texture-env mode is
    bypassed; `* gl_Color` keeps the white vertex-colour path.
  - MATH PARITY: the fixed-function warp is `s = (os + 8*sin(2*pi*(((int)((ot*0.125 + t) *
    TURBSCALE)) & 255)/256))/64` (t swapping os/ot), TURBSCALE = 256/(2*pi) = 40.743665. With
    u0 = os/64, v0 = ot/64 that is exactly `u0 + 0.125*sin(v0*8 + t)` — the table only quantizes
    the phase to 256 steps and time to 1/40.74 s steps. The shader with water params (amp 0.125,
    freq 8, speed 1) is that continuous function (smooth). Test `liquid_params_math` compares
    `turb_warp_uv` against the legacy table formula over a 5x5 grid x 5 times: max deviation
    < 0.01 uv units (exactly 0 at the origin, t = 0) and checks the amplitude (u = 0.125*sin(2) at
    v = 0.25).
  - PER-LIQUID PARAMS (`liquid_params(kind)`): water = amp 0.125, freq 8.0, speed 1.0 (the
    fixed-function wave), slime = 0.15 / 6.0 / 0.55 (slower, thicker, longer wavelength), lava =
    0.115 / 10.0 / 1.6 (hotter/faster shimmer), teleport = 0.13 / 8.0 / -1.4 (fast, negative
    speed = wave travels the other way), other/unknown = the water set. Kind from the texture name
    at load (`lower_ascii(name).contains`: teleport > lava > slime > water > other) -> stored in
    `TurbBatch.liquid`. e1m1 = slime,teleport,water; e1m2 = water,teleport.
- GEOMETRY: the shader path draws the ORIGINAL un-subdivided kind-2 fan triangles (from
  `WorldBatch.vertices`) as an 8-float interleaved mesh (x,y,z, uv = `turb_fast_uv(u, tw)` =
  u*tw/64 — the fixed-function warp's final `/64` uv units, white colour), uploaded once with the
  generic `vbo_upload_f32` (the lit helper pads and assumes the 10-float lit stride, so it is not
  reused). Vertices: e1m1 3,366 (3 batches) vs 44,730 subdivided; e1m2 2,526 (2) vs 44,475.
  VBOs uploaded in `upload_scene_vbos` (`upload_turb_vbos`), freed in `delete_scene_vbos`.
  `turb_draw_shader`: bind program once, `uniform_1i(tex, 0)` + `uniform_1f(time, realtime)`,
  per visible (frustum-culled by the same `bsph`) batch: amp/freq/speed uniforms, `bind_texture`
  (skipped when unchanged), bind the VBO, `vertex_pointer_off(3, FLOAT, 32, 0)`,
  `tex_coord_pointer_off(2, FLOAT, 32, 12)`, `color_pointer_off(3, FLOAT, 32, 20)`,
  `draw_arrays(TRIANGLES, 0, fast_verts)`; then client arrays off, `bind_buffer(ARRAY_BUFFER, 0)`,
  `use_program(0)`. Verified the passes after the liquid (entities/fx/viewmodel/HUD) are
  unaffected: play frame 120 (e1m1 spawn, liquid behind walls) shader vs `--no-shader-liquid`
  = 0 px differing.
- FALLBACK + LOGS: `liquid_shader_init()` drains stale GL errors, creates VS+FS, compiles
  (`GL_COMPILE_STATUS` + `glGetShaderInfoLog`), links (`GL_LINK_STATUS` + `glGetProgramInfoLog`),
  queries the 5 uniform locations, checks `glGetError()`; any failure -> `ok = false` with a
  reason (`vertex compile: <log>`, `fragment compile: <log>`, `link: <log>`, `GL error N`,
  `no GLSL (glCreateShader returned 0)`). Startup line (play and free-fly):
  `liquid: shader (glsl 1.20)` or `liquid: fixed-function (fallback: <reason>)`;
  `--no-shader-liquid` (Options.no_shader_liquid) forces
  `liquid: fixed-function (fallback: --no-shader-liquid)`. Play summary adds
  `liquid: <text> turb_batches=N turb_fast_verts=M turb_liquids=slime,teleport,water`.
  Compile-failure path exercised by temporarily corrupting LIQUID_FS: log was `liquid:
  fixed-function (fallback: fragment compile: 0:13(35): error: syntax error, unexpected
  NEW_IDENTIFIER, expecting ',' or ';')` with glGetError 0 (then restored).
- VERIFICATION (Xvfb :99 / Omen DP-3 `--window-pos 3840,0`, 300-frame play smoke
  `--play-input "walk=60,jump=8,fire=20" --mute`):
  - Xvfb llvmpipe: shader `turb_us=206` vs fixed 1420 (draw 10.2 vs 12.1 ms, fps 91.4 vs 77.0);
    glGetError 0 both.
  - Omen DP-3 novsync: turb_us 5 (shader) vs 340 (fixed), draw_us 337 vs 761, frame 0.44 vs
    0.87 ms (2470 vs 1204 fps); vsync: draw 562 vs 936 us (120 fps held, swap wait).
    `liquid: shader (glsl 1.20)` on NVIDIA, glGetError 0 both modes.
  - Free-fly slime pit (`--freefly --spawn 1002,1960,-380,90 --fixed-dt 16.6667 --mute`):
    screenshots `/tmp/opencode/bq_liquid_shader.png` (frame 30) vs `bq_liquid_fixed.png` (shader vs
    `--no-shader-liquid` at the same frame): both read as the same olive slime with ripples; the
    two differ in the liquid region (37,090 px >10, mean 5.3, max 35 — fragment warp is smooth/
    per-pixel vs the 64-unit vertex warp, expected not identical). Animation: frame 90 vs 30
    (0.5 s) differs 31,111 px >10 in the liquid region for the shader (30,893 for the fixed path;
    both animate). `bq_liquid_shader_t90.png` / `bq_liquid_fixed_t90.png`.
  - e1m2: 2 turb batches (water, teleport), 44,475 subdivided vs 2,526 fast verts; same summary
    line. `--fx-demo`, `--debug-dlight`, console scripting (`exec`/alias) still glGetError 0 in
    shader mode.
  - GATES: workspace `blood check` ok, `blood lint` 0, `blood test` 242/242 (engine 70/70,
    `--engine native`), engine `blood build` ok; `gl_loader_win.c` strict syntax check clean.
- REMAINING NOTES: the shader path always uploads the fast VBOs (even with
  `--no-shader-liquid`; ~36 KB on e1m1, unused in fallback); sub-turb water alpha (translucent
  water with depth write off) does not exist in this port (turb surfaces are opaque, same as
  before); the shader needs GL 2.0 (GLSL 1.20) for the fragment stage only; GL ES / core profiles
  would need a different shader (GL 4.6 compat + NVIDIA 4.x tested).
- Friction: (1) Blood `str` cannot be handed to glShaderSource directly — use `c"..."` constants
  (`std.ffi.CStr`, `.as_ptr()`/`.len()`) and `[u64; 1]`/`[i32; 1]` arrays; also remember `$x` in
  ordinary `"..."` strings interpolates, so keep GLSL and its comments free of `$`. (2) The R13
  `lit_vbo_upload` pads a float and assumes the 10-float stride; the turb fast mesh is 8-float ->
  added `vbo_upload_f32` rather than hacking the lit helper. (3) The liquid pass must undo
  everything it enables (client arrays, GL_ARRAY_BUFFER, program) — a bound program also bypasses
  GL_TEXTURE_ENV, so the FS multiplies by `gl_Color` itself. (4) Free-fly (`run_3d_loop`) has its
  own loop and draws liquids through `draw_world_scene` -> needs its own liquid init/log/free.
  (5) `draw_turb` takes the `LiquidShader` struct (with `str` reason) by value; build it once in
  the loop and pass it (params borrow). (6) In `turb_draw_shader` iterate with `batches[bi]`
  (a slice param is already `[TurbBatch]`; `.view_of()` on it does not exist).

## Scars (blood 0.0.30, R15c: liquid look rework after the R15b rejection — single ripple, multiply tint, real translucency, no blobs)

- WHY R15b WAS REJECTED (user: "not translucent, visual glitches, clearly a pattern, worse than before"):
  1. NOT TRANSLUCENT: alpha 0.70 + `base*tint*1.5` + 30% tint mix + Fresnel made the 70% water
     layer a bright saturated cyan field, so the 30% of dark Quake floor was invisible; worse,
     brush submodels / pickups (the "crate") / aliases / sprites were drawn AFTER turb (inside
     draw_world_scene), and with depth writes off the water never blended over them — anything
     in the water was drawn over the water instead of seen through it.
  2. PATTERN: two regular sine warp components + wave slopes turned into a pseudo-normal + Blinn
     lobe produced white specular blobs on a periodic grid; crest glow tied to the ripple phase
     added repeating bright spots.
  3. SMEARS: the second warp harmonic and the scroll flow dragged the repeating texture across
     large screen areas at grazing angles (mip stretching) = the long streaks.
  4. NEON: 1.5x multiply + mix + Fresnel brightened the body well above R15 luminance, fullbright
     in dark rooms.
- FILES: `liquid_shader.blood` (rewritten VS/FS + `LiquidParams` 14 floats `@derive(Copy)`:
  amp/freq/speed, glow_freq/glow_speed/glow_power, tint[3], glow[3], alpha, emissive;
  `LIQUID_ALPHA_SOLID=0.8`, `liquid_luma`, `liquid_alpha_solid`, `liquid_glow_crest`,
  `liquid_grade`, `turb_warp_uv`, test `liquid_params_math`); `world_scene.blood`
  (`draw_turb` = opaque pass / fixed warp, new `draw_turb_translucent`, `turb_draw_shader_pass`
  with `TURB_PASS_OPAQUE=0`/`TURB_PASS_TRANSLUCENT=1`, `parse_spawn_override` optional 5th
  value = camera pitch degrees positive-up); `play.blood` (calls `draw_turb_translucent` after
  `draw_snapshot_entities`, timing into `tm.turb`); `window.blood` (USAGE spawn pitch; free-fly
  calls `draw_turb_translucent` after `draw_sprites`). `render.blood`/`gl_loader_win.c` are
  UNCHANGED since R15b (`Gl.uniform_3f` + Windows lazy `glUniform3f`). No new GL functions.
- FINAL SHADER (GLSL 1.20; VS same as R15). FS uniforms: `tex`(0), `time`, `w1`(amp,freq,speed),
  `w2`(glow_freq,glow_speed,glow_power), `tint`, `glow`, `alpha`, `emissive`.
    p1 = uv.y*w1.y + time*w1.z;  p2 = uv.x*w1.y + time*w1.z*0.85;
    w  = uv + w1.x*vec2(sin(p1), sin(p2));                 // THE R15 ripple only
    col = texture2D(tex, w).rgb * gl_Color.rgb * tint;      // pure multiply, no additive body
    q = (uv.y + uv.x*0.4)*w2.x + time*w2.y;                 // slow glow wave (not the ripple)
    crest = 0.5 + 0.5*sin(q);
    col += glow * emissive * pow(crest, w2.z) * (0.75 + 0.25*sin(time*2.2));
    gl_FragColor = vec4(clamp(col, 0.0, 1.0), alpha);
  NO pseudo-normal, NO specular, NO Fresnel, NO scroll, NO second warp component. Water and
  slime have emissive 0 (no additive term at all); only lava and teleport glow, from a broad
  low-frequency wave (1.8/1.6 per uv vs ripple freq 10/8) that cannot line up with the ripple.
- PARAMS TABLE (`liquid_params`; luminance factor = `liquid_luma(tint)` <= 1 for all):
  | kind     | amp/freq/speed | tint            | lum  | glow           | g_freq/g_speed/pow | alpha | emissive |
  | water    | 0.125/8/1.0    | 0.84,0.96,1.00  | 0.94 | 0,0,0          | 1.7/0.5/2          | 0.45  | 0        |
  | slime    | 0.15/6/0.55    | 0.80,1.00,0.50  | 0.92 | 0,0,0          | 1.7/0.5/2          | 0.90  | 0        |
  | lava     | 0.115/10/1.6   | 0.85,0.78,0.72  | 0.65 | 1.00,0.42,0.10 | 1.8/0.55/2         | 0.95  | 0.22     |
  | teleport | 0.13/8/-1.4    | 0.72,0.60,1.00  | 0.65 | 0.35,0.65,1.00 | 1.6/1.1/2          | 0.55  | 0.10     |
  | other    | water set                                                                                         |
  Water = light cool multiply cast on the R15 texture (0.94 luminance), alpha 0.45; slime = R15
  ripple + toxic yellow-green tint, opaque, no glow; lava = R15 fast shimmer, dark rock-red
  tint, pulsing orange crest glow (whole-frame mean rises ~11% vs R15); teleport = R15 reverse
  ripple, violet tint, 0.55 alpha, faint cyan glow band. Test `liquid_params_math` asserts the
  water/slime/lava/teleport grading of the real miptex means (water *water0 -> cool teal with
  b>g>r and luma <= base; *04water1 -> b/r ratio up 1.15x and luma <= base; slime -> g>r>b;
  teleport -> r,b > g; lava -> r > 3g), alpha classes, tint luminance <= 1, emissive ordering.
- TRANSLUCENCY + DRAW ORDER (the real fix for "not translucent"):
  - opaque liquids (slime 0.90, lava 0.95) draw in `draw_world_scene` after sky as before
    (depth writes on, no blend);
  - translucent liquids (water 0.45, teleport 0.55) draw via `draw_turb_translucent` AFTER the
    opaque entity passes: `run_play` right after `draw_snapshot_entities` (world + brushes +
    pickups + aliases + sprites are already in the colour/depth buffer) and the free-fly loop
    after `draw_sprites`. Blend SRC_ALPHA/ONE_MINUS_SRC_ALPHA, depth test on, `depth_mask(0)`;
    restored after: `depth_mask(1)`, blend off, client arrays off, ARRAY_BUFFER 0,
    `use_program(0)`. So nothing opaque under the water is drawn after the water, and the water
    blends over the world floor AND the crate/ledge/pickups.
  - Proof (temporarily force FS output alpha 1.0, restore by md5): e1m1 pool view 922,642 px >4
    differ (mean 6.0, max 66); poolfloor 1,304,409 px (mean 5.5); e1m2 7,557 px (mean 0.51,
    max 14 — e1m2's *04water1 is naturally close to its stone floor).
  - post-turb passes unaffected: e1m1 play frame 120 (liquid offscreen, shader vs
    `--no-shader-liquid`, freeze-styles + fixed-dt) = 0 px differing.
- VERIFICATION at 1920x1080 (Xvfb :99 `-screen 0 1920x1080x24 +extension GLX`, but the window is
  `--width 1920 --height 1080`; all runs `--fixed-dt 16.6667 --freeze-styles --mute`, frame 30
  and 60 = 0.5 s apart; all glGetError 0, `liquid: shader (glsl 1.20)`):
  - views: pool = e1m1 under-bridge pool `--freefly --spawn "900,860,-255,90,-25"` (the metal
    ledge/crate box over the water — the user's spot); poolfloor `740,880,-275,90,-55`; slime
    `--freefly --spawn "1002,1960,-380,90"`; e1m2 = play spawn `--map e1m2`; lava =
    `--map e1m7 --freefly --spawn "415,30,10,90"` (e1m1/e1m2 have no lava); inside
    `--freefly --spawn "538,1003,-330,90,-10"` (camera under the e1m1 water surface).
  - screenshots (1920x1080 PNG): new `/tmp/opencode/bq_liquid_new2_{pool,poolfloor,slime,e1m2,
    lava,inside}.png` + `_t60` animation; R15 shader built from a b975bef worktree
    `/tmp/opencode/bq_liquid_old_r15_*.png`; R15b rejected built from a 04aa001 worktree
    `/tmp/opencode/bq_liquid_old_r15b_{pool,slime,e1m2}.png`; fixed `--no-shader-liquid`
    `/tmp/opencode/bq_liquid_old_fixed_*.png`; 4-up sheets
    `/tmp/opencode/bq_liquid_new2_compare_{pool,e1m2,slime,lava}.jpg`; forced-opaque
    `/tmp/opencode/bq_liquid_new2_forced_opaque_{pool,poolfloor,e1m2}.png`; e1m2 translucent
    proof zoom `/tmp/opencode/bq_liquid_new2_proof_e1m2_pools.jpg`.
  - checked by eye: no white blobs / no grid (pool, poolfloor, slime, lava, e1m2); no long
    streaks at grazing angles (pool view vs R15b's streaky cyan); ledge/crate crisp; water
    natural dark blue-grey texture detail (R15b was bright cyan); water does not glow in dark
    rooms — pool water-region mean new (29.2,30.9,28.8) vs R15 (36.2,36.5,34.7) = 0.84x, vs
    R15b (43.2,79.9,99.2); e1m2 pool band new (21.0,16.3,9.7) vs R15 (23.5,17.4,10.3) vs R15b
    (26.3,35.3,36.2), floor (22.4,15.8,8.1); slime frame mean new 15.9 vs R15 16.8; lava new
    (65.1,23.6,9.7) vs R15 (58.7,19.9,9.0).
  - animation frame 30 vs 60 px>6 (frozen styles): pool 432,228 (mean 3.11, max 25);
    poolfloor 619,850 (4.34); slime 103,570 (0.83); e1m2 69,956 (0.78); lava 729,828 (14.98);
    inside 127,878 (0.95) — subtle ripple motion, no full-area reshuffle.
  - compile-failure fallback re-exercised (corrupt FS): `liquid: fixed-function (fallback:
    fragment compile: 0:19(43): error: ...)`, glGetError 0 (restored, md5 checked).
  - PERF (300-frame play smoke `--play-input "walk=60,jump=8,fire=20" --mute`): Xvfb e1m1
    shader turb_us 340 / fps 86.0 (frame 11.66 ms) vs fixed 1495 / 74.1 (13.50 ms); e1m2 (pools
    on screen) shader 217 / 86.8 (11.57) vs fixed 2156 / 53.9 (18.94). Omen DP-3
    (`--window-pos 3840,0`, RTX 4060, `liquid: shader (glsl 1.20)`, glGetError 0): e1m1 novsync
    shader turb_us 8 / frame 0.39 ms (2621 fps) vs fixed 313 / 0.71 ms (1457 fps); e1m2 novsync
    6 / 0.49 ms (2194 fps) vs fixed 281 / 0.65 ms (1539 fps); vsync 120 fps both modes (draw_us
    e1m1 599 vs 873, e1m2 595 vs 888).
  - GATES: workspace `blood check` ok, `blood lint` 0, `blood test` 244/244 (engine 70/70
    `--engine native`), engine `blood build` ok; `clang --target=x86_64-pc-windows-msvc
    -fsyntax-only -Wall -Wextra -Werror gl_loader_win.c` clean.
- REMAINING NOTES / HONEST GAPS:
  - teleport: still not visually captured (e1m1/e1m2 teleport pads live inside trigger-texture
    brush faces that freefly draws as stretched "Trigger" walls; play spawn is far away); its
    translucent pass is the same one water exercises and `liquid_params_math` pins its numbers.
  - e1m1's pool floor is nearly black underwater (freefly probe straight down from below the
    surface: mean rgb ~(9,7,3)), so "floor showing through" there is a darkening/ledge-silhouette
    effect rather than visible tiles; e1m2's basins are dim too (*04water1 ≈ its stone floor in
    brightness). The translucent blend is measurably active in both (forced-opaque A/B above)
    and invisible-to-opaque where the floor is lit. The user's play-mode "crate" pickup is a
    BspModel that free-fly does not draw, so the pool view shows the metal ledge instead.
  - turb surfaces still ignore world light/lightmaps (tint multiply of the raw texture; only
    lava/teleport have a glow); no refraction/FBO; no sloped-face normal (no normals at all now).
  - `--spawn` gained an optional 5th value: pitch in degrees, positive = up (camera convention,
    -30 looks down) — used for the pool screenshot views; USAGE updated.
- FRICTION: (1) The R15b lane "passed its own tests" and still failed the user: look changes
  must be judged on 1920x1080 screenshots against the R15/R15b looks side by side, not only on
  code + unit tests. (2) To get matched old-look screenshots at pitched freefly views, the two
  throwaway worktrees (b975bef, 04aa001) had the 5th spawn value backported (parse_spawn_override
  only, no rendering change) — remove them when done. (3) Always `--freeze-styles` for frame A/B:
  lightstyle flicker swamps water diffs. (4) An opaque-water yardstick is useful: temporarily
  force `alpha` -> 1.0 in the FS and diff (backup/restore by absolute path + md5). (5) `let mut`
  is refused; `LiquidParams` 14 floats is Copy; earlier water tint tests broke when tuning —
  assert ratios (b/r up, luma <= base) rather than absolute channel ordering on both textures.

## Scars (blood 0.0.30, R16: fixed-tick simulation — exact game speed and no snagging at any render rate)

- SYMPTOM (user, vsync off at ~3k fps): "everything runs SUPER fast and I get hung up on
  everything, even just a flat path". CAUSE: play fed the wall delta straight to Game.step as
  dt, measured with SDL_GetTicks64 (1 ms resolution) and clamped to >= 1 ms
  (`dt = clamp((now_ms - last_ms) * 0.001, 0.001, 0.1)`, play.blood). Above 1000 rendered fps
  most frames read 0 ms -> dt pinned to 1 ms -> 3000 one-ms steps per wall second at 3000 fps =
  3x game speed. Measured on DP-3 novsync (old binary, 640x480): 15000 frames in 7.52 s wall
  ran 16.15 s of game time (2.15x at ~2065 fps); the same wall time with the fix runs 14.93 s
  of game. 1 ms steps are also the collision-drift regime the lift bug came from
  (game/AGENTS.md "Pusher float drift at high fps"), but plain WALKING is not snagging at
  1 ms in the server: a 3 s e1m1 spawn-corridor walk covers 590.0 units at 10 ms, 588.5 at
  1/60, 571.5 at 2 ms and 582.4 at 1 ms (within 3%, Quake accel/friction dt-dependence), 0
  stuck frames — the old high-fps "hung up" was the 3x rate slamming the player into geometry.
- DESIGN: `tick.blood` (new): `SimClock` accumulates `std.perf.now_ns()` in INTEGER ns and
  returns a `TickPlan { steps, alpha, dt }` per rendered frame. Fixed 100 Hz tick (`SIM_HZ=100`,
  `SIM_TICK=0.01`, `SIM_TICK_NS=10_000_000`): at 10 ms a falling player moves g*dt*dt = 0.08
  units per step, above DIST_EPSILON (0.03125), so SV_FlyMove keeps re-deriving the standing
  contact each step (the drift regime starts around 160 Hz) and a 320 ups player moves 3.2
  units/step (no tunnelling). 100 Hz is not tied to any refresh: 60 Hz display -> 1-2 ticks a
  frame, 144 Hz -> 0-1, 3000 fps -> 0-1 every ~30 frames. `SIM_MAX_STEPS=8` (80 ms of catch-up
  per frame) and `SIM_MAX_FRAME_NS=100 ms` (a stalled frame credits 100 ms); excess is DROPPED
  and counted (`dropped_ns`, `clamped_frames`) so a hitch cannot spiral. `view_render` blends
  the previous tick's snapshot view toward the latest by `alpha` (leftover accumulator / tick)
  with `interp_lerp`/`interp_angles`; a > VIEW_SNAP_DIST (64 units) origin step
  (teleport/respawn/changelevel) snaps the origin, angles always blend (shortest arc).
  `TickPlan.fixed(dt)` is `--fixed-dt`: steps 1, alpha 1.0 (render the latest snapshot
  untouched), dt = fixed ms clamped to 1 ms..0.1 s.
- play.blood: loop locals `start_ns`, `clock = SimClock.new(...)`, `view_prev`/`view_cur`
  (ViewState of the last two ticks), `step_index`; `plan` replaces the old dt computation and
  `dt = plan.dt` is the wall seconds for render-side timers; every `last_ms = Sdl.get_ticks64()`
  reset became `clock.reset(std.perf.now_ns())`, and the ones after a `fill_snapshot` also
  reset `view_prev = view_cur = snap.view`. The playing block is now: mouse look (once) ->
  `while s < plan.steps { build_play_cmd(keys, script, step_index, ...); game.step(tick_dt,
  cmd); step_ns += ..; fill_snapshot; view_cur = snap.view; [debug overrides]; [fx-demo /
  say-test pushes on the LAST tick]; fx.consume; dl_consume_tempents / dl_entity_effects /
  muzzle edge; handle_messages; messages.expire; drain_logs; mixer.play_events; changelevel }`
  and then ONCE per rendered frame: `fx.advance(dt)`, debug dlight, `dl_advance(dls,
  snap.time, dt)`, `interp.advance(entities, dt)`, `anim.advance(entities, dt)`, vm_anim step,
  bob_time += dt / roll, lightmap + pickup updates + occl, audio mix + queue fill. WHY THE
  SPLIT: Game.step clears tempents/particles/sounds/messages at the START of the next step, so
  with 2 ticks in one frame the first tick's events must be consumed before the second step
  runs (otherwise every other tick's sounds/tempents/muzzle flash are lost); render-side
  timers advance with wall dt so particles and blend timers stay smooth on frames that ran 0
  ticks. The camera, viewmodel, viewmodel light and its dlight set use `rview =
  view_render(view_prev, view_cur, plan.alpha)`; everything else still reads `snap.view`
  (server truth, overlay, save). `build_play_cmd`'s frame argument is now `step_index`, so
  `--play-input "walk=N"` = N ticks (10 ms each) in wall-clock play and N rendered frames
  under `--fixed-dt` (step_index == presented there). USAGE updated.
- window.blood free-fly: `last_ns = std.perf.now_ns()`, dt = ns * 1e-9 through `clamp_dt`
  ([0, 0.1], no floor), so `realtime` (sky/turb/liquid animation, camera fly) is ns-smooth at
  high fps; new line `freefly: realtime_s=<s> wall_s=<s> frames=N` (2419 fps: 1.65 / 1.65;
  vsync 120: 4.98 / 5.00). Play summary adds `sim: mode=tick|fixed-dt tick=100hz steps=N
  game_s=<steps*0.01> wall_s=<s since clock start> dropped_ms=.. clamped_frames=..`.
- --fixed-dt IS UNCHANGED: baseline (0b5f035 build in a worktree) vs new with `--fixed-dt
  16.6667 --play-input "walk=120,jump=8,fire=20" --frames 400 --screenshot-at 300` on Xvfb:
  summary identical except the new `sim:` line, frame-300 PNG byte-identical; free-fly
  `--fixed-dt 16.6667` slime-pit screenshot byte-identical. `--fixed-dt 1` still steps 1 ms
  per frame (tiny-dt behaviour is deterministic and unchanged; walking is 1.5% slower than
  10 ms, not snagged).
- VERIFICATION (DP-3 `--window-pos 3840,0`, never DP-5; Xvfb :98 for fixed-dt):
  - same args `--play-input "walk=300"`, 640x480, new binary: vsync 120 Hz ends at
    (480, 268.3653, 46.03125), steps 599, game 5.99 / wall 6.01 s; --novsync ~2100-2200 fps
    (15000 frames, 6.98 s wall) ends at EXACTLY the same (480, 268.3653, 46.03125), steps 695,
    game 6.95 / wall 6.96, dropped 0, clamped 0 -> the tick simulation is render-rate
    independent (same tick script = same end state).
  - old binary, same args: 16.14872 s game for 7.52 s wall (2.15x), and because the script
    phases counted rendered FRAMES, walk=300 lasted 0.14 s (ends y -224 instead of 269).
  - long walk: new `--frames 32000 --play-input "walk=1500"` -> game 14.93 / wall 14.94, ends
    y 687.97 (the corridor wall); old `--frames 15000 --play-input "walk=15000"` -> 16.09 s
    game in 7.74 s wall, same end point.
  - Xvfb smoke `--frames 300 --play-input "walk=60,jump=8,fire=20"`: steps 330, game 3.30 /
    wall 3.32, ammo 24, fx spawned 120 alive_end 0, interp blends 264, glGetError 0; save/load
    (`--save-at 120 --load-at 160`) and changelevel (e1m2) reset the clock (game 2.22 / wall
    2.30 and 2.49 / 2.61 — the loading stall is dropped, not owed).
  - gates: workspace `blood check` ok, `blood lint` 0, `blood test` 250/250 (engine 71/71),
    engine `blood build` ok. New tests: tick.blood `sim clock exact ticks at any fps`,
    `sim clock accumulator carry and alpha`, `sim clock cap drops excess and never spirals`,
    `sim clock reset drops the pause backlog`, `view render interpolation` (60/144/240/1000/
    3000/4000 fps: 1000 ticks in 10 s, integer walk_ns - steps*tick < one tick, carry exact);
    game/phys_tests `bq phys walk at sim tick dt no snag` (e1m1 corridor at 10 ms and 1/60:
    590.0 vs 588.5 units, 0 stuck frames, within 2%).
- Friction: (1) The old `--play-input` phases counted rendered frames, so comparing "walk=N"
  across speeds was apples to oranges — the first old-vs-new run looked like the old build
  snagged (y -224) when its 300-frame script had simply finished in 0.14 s. Use the same tick
  count (or a whole-run script) for A/B. (2) Game.step clears per-step queues at the START of
  the step: anything that pushes into them (fx-demo, say-test) must do so after the last tick
  of the frame, and every consumer must run inside the tick loop. (3) `fx.advance` was dropped
  in the first split (fx alive_end=120 at exit) — the fixed-dt summary diff caught it; keep
  that A/B as the guard. (4) `std.perf.now_ns()` needs no `needs` anywhere; `std.sys.Stdio`
  inside an engine test needs a layer, so pure tests assert on integer values instead of
  printing (and keep u64 subtractions non-negative in expected values). (5) `--screenshot-at`
  /`--frames` stay rendered-frame based; only simulation and script input moved to ticks.

## Scars (blood 0.0.30, R17: e1m2 exit "ghost" = open exit door z-fighting the brick wall)

- SYMPTOM (user screenshots at 1920x1080, ~3.1k fps, standing at -335.6 -661.9 502, yaw
  -1241..-1261, pitch -0.9..-11.1): near the exit arch a diagonal checkerboard/dither lets the
  brick wall show through a ribbed "curtain", present in 5-6 of 8 F12 shots and gone in others.
- NOT WHAT IT LOOKED LIKE: the "curtain" is NOT the world exit02_2 texture (ribbed bone, faces
  295/296/4861.. on plane x=-608) and NOT the translucent liquid pass (e1m2 turb batches are
  water+teleport, both drawn in draw_turb_translucent with depth_mask(0) far from the exit, 0
  turb shader output there; `liquid:` summary shows no turb on screen; --no-shader-liquid
  identical). Dumping the miptex identified the pattern as metal5_6 (vertical folds + scalloped
  valance) AND the raycast at the user's pose showed every dithered pixel is on world face 97
  (wbrick1_5, plane x=-640) — the ghost is the exit DOOR brush drawn after the world.
- ROOT CAUSE — MAP GEOMETRY + DEPTH PRECISION, PRE-EXISTING (not the R16 tick/interp change):
  e1m2's exit doors are two func_door brush submodels, *33 (angle 90) and *34 (angle 270),
  targetname t110, opened by trigger_once *35 (bbox x -639..-633, y -559..-401, z 465..575).
  They slide 65 units in y: door *34 moves to y -681..-553. Its front face (submodel 34 face
  5140, plane x=-640, normal +X) then OVERLAPS and is EXACTLY COPLANAR with world brick face 97
  (wbrick1_5, plane x=-640, y -768..-660, z 456..640) over a 21-unit strip (y -681..-660,
  z 457..639). The port asks for a 24-bit depth buffer (SDL_GL_DEPTH_SIZE 24), so the two
  rasterized depths differ only by f32 interpolation rounding ULPs whose sign flips per pixel:
  the door wins some pixels and the brick others -> diagonal hatch. At 16-bit depth (GLQuake)
  both quantize to the same value, GL_LEQUAL lets the later-drawn brush win, so the original
  game shows a solid door sliver there with no dither. Whether a given frame dithers is a
  knife-edge function of the exact view matrix (the user's live camera is rview with fractional
  angles; mouse-driven poses land on both sides).
- PROOF IT IS NOT R16: built 0b5f035 in a worktree with the two temp debug hooks backported;
  --fixed-dt 16.6667 (no interpolation, one step/frame) reproduces the dither identically
  (dither-pixel metric 1013 at pitch -10.9 yaw -1241.5 in both builds). R16's view
  interpolation only changes which sub-degree yaw/pitch a frame lands on.
- REPRO (temporary hooks, removed before commit): `--debug-teleport "-636,-480,480"` sets
  player edict 1 origin onto trigger *35 once after load (a view override alone never touches
  the trigger, so the doors stay shut and the wall is clean); `--debug-pos "x,y,z,pitch,yaw"`
  overrides snap.view after each tick; then `--map e1m2 --fixed-dt 16.6667 --frames 200
  --screenshot-at 180 --mute` -> the doors are open (interp converge to y -65/+65 in 0.1 s).
  Sweep 12 poses (pitch -11.4..-10.7, yaw -1242..-1241.3): old build dither metric 0,1,1013,2,
  0,100,1263,68,31,40,10,0 (8 of 12 poses dither); fixed build 0 on all 12. Old-vs-fixed
  whole-frame diff is confined to the door/wall overlap bbox (e.g. pose 7: 1016..1207 x
  373..800, 23737 px) — nothing else in the frame changes.
- FIX: `render.blood` adds `Gl.polygon_offset` (glPolygonOffset, GL 1.1 — exported by libGL and
  opengl32.dll, so NO gl_loader_win.c entry), `GL_POLYGON_OFFSET_FILL` (0x8037),
  `BRUSH_BIAS_FACTOR = 0.0`, `BRUSH_BIAS_UNITS = -4.0` and `brush_depth_bias_begin/end`
  (enable + polygon_offset(factor, units), end: disable + polygon_offset(0, 0)). Wrapped
  around every brush submodel draw: `play.blood` draw_snapshot_entities .Brush branch (doors/
  platforms/buttons) and .BspModel branch (pickups), `world_scene.blood` draw_brushes (free-fly).
  Negative units bias the later-drawn brush toward the eye so it wins coplanar ties
  deterministically (GLQuake behavior); the bias is ~0.003 world units at 300 (24-bit depth) —
  the nearest real world surface behind these doors is 32 units away. Pickups resting on floors
  get the same tie rule (consistent with GLQuake drawing brush models after the world).
- VERIFICATION: e1m1 play fixed-dt walk=120,jump=8,fire=20 frame 300 is BYTE-IDENTICAL to the
  0b5f035 build (md5 0bd44c738f7fd2afb5b4bf4052d8e23f, 0 px differ) — the bias changes nothing
  where no brush is coplanar with the world. e1m2 free-fly exit screenshot (draw_brushes path)
  renders as before; e1m2 play spawn + changelevel to e1m2 glGetError 0; e1m1 pool liquid
  shader vs --no-shader-liquid glGetError 0 and `liquid: shader (glsl 1.20)`; GPU (Omen DP-3
  --window-pos 3840,0, novsync) e1m1 smoke 3099 fps (draw 241 us), e1m2 hold 3415 fps (draw
  221 us), entity interp/brush counts unchanged (e1m2 brush=34 bsp=38 alias=29). Gates:
  blood check ok, blood lint 0, blood test 250/250, engine blood build ok, windows shim
  `clang --target=x86_64-pc-windows-msvc -fsyntax-only -Wall -Wextra -Werror gl_loader_win.c`
  clean (file untouched).
- FRICTION / lessons: (1) The user's "ribbed greenish curtain" description sent the first pass
  at exit02_2 (world); dumping every miptex used near the exit (64x64 PNGs) identified metal5_6
  as the door texture in minutes — check textures before theorizing. (2) In play mode the exit
  door is OPEN only if the player actually touches trigger *35; overriding only the view left
  the doors shut (clean) and wasted a repro round. (3) The 8 user shots look angle-random
  because a sub-degree view change flips the coplanar tie; a pose sweep is the reliable repro,
  not a single pose. (4) Shot 8's whole-frame diff was rview lagging snap.view by one tick on a
  14.5 ms hitch frame (overlay shows snap.view, render uses rview) — not a render bug.
  (5) The temp `--debug-pos` override sets snap.view = view_prev = view_cur so rview is exact;
  a live mouse-driven camera never equals a round degree and behaves differently at the same
  "printed" pose. (6) Blood: eprintln in a helper needs `std.sys.Stdio` added to its `needs`
  (propagates to run_play, which already has it); `catch { _ => .. }` works for VmError,
  `q1qc.VmError { .. }` is refused.

## Scars (blood 0.0.30, R18: baked world ambient occlusion)

- FILES: `engine/ao.blood` new (`AO_VERSION=1`, `AO_SAMPLES=12`, `AO_STRENGTH=0.85`,
  `AO_FLOOR=0.45`, `AO_DIST=48.0`, `AO_BIAS=1.0`, `AO_CACHE_HEADER=40`, `AO_CACHE_MAGIC`,
  `AoStats`, `ao_baked_line`/`ao_summary_line`, `ao_hemi_dir`, `ao_rotate_z`, `ao_hash`/`ao_phase`,
  `ao_face_normal`, `ao_tangent`, `ao_factor`, `ao_factor_byte`, `ao_ray_blocked`,
  `ao_compute_face`, `ao_compute`, `ao_stats_of`, `ao_layout_checksum`, `ao_map_key`,
  `ao_cache_dir`/`ao_cache_path`, `ao_cache_encode`/`ao_cache_decode`, `ao_apply`; tests
  `ao_hemisphere_pattern`, `ao_factor_monotone_and_clamp`, `ao_cache_roundtrip`,
  `ao_room_corner_vs_open_floor` (synthetic 256^3 room BSP built in-test), and
  `ao_lightmap_multiply_and_dlight_add` in the same file); `engine/lightmap.blood` (`LmFace.ao:
  Vec<u8>` empty = no AO, `lm_build_set_sized` sets `ao: []`, `lm_eval_face` multiplies the base
  intensity by `ao[sy*w+sx]/255` BEFORE the dlight add); `engine/world_scene.blood` (`Scene.ao:
  AoStats`, `load_map_geometry(..., with_ao)`, `load_world_scene`/`load_play_geometry` gain a
  `with_ao: bool` arg, `ao_apply` runs on the built `LightmapSet` right before the first `fill()`,
  needs `std.sys.Env` added); `engine/play.blood` (`run_play` needs `std.sys.Env`, both
  `load_play_geometry` calls pass `!opts.no_ao`, startup `ao:` line right after `lightmaps:`,
  changelevel logs the new map's `ao:` line, summary `ao summary:` after `lightmap update:`);
  `engine/window.blood` (`Options.no_ao` default false, `--no-ao`/`--ao`, USAGE line,
  `run_3d_loop` summary, freefly load + `ao:` startup line, `options_args` assertions).
- DESIGN: per lightmap texel reconstruct pos = `origin + x*s_step + y*t_step` and normal =
  normalize(cross(s_step, t_step)), oriented to the non-solid side via `world_headnode(bsp,0)` +
  `q1fs.hull_point_contents` probes at center +/- n (1 unit). A 12-direction cosine-weighted
  hemisphere (golden-angle disk: r = sqrt(u), z = sqrt(1-u), mean z = 2/3) is rotated per texel by
  `ao_phase(fi,x,y)` (32-bit hash -> [0,2pi)) and traced from `pos + n*AO_BIAS` out to `AO_DIST`
  with `q1fs.clip_move_to_brush(bsp, 0, 0, zeros, start, zeros, zeros, end)` — the same SV_Move
  world clip `occlusion.blood`'s `occl_ray_clear` uses (no PhysWorld needed: world hull only, so
  brush-entity doors are NOT AO occluders; submodel faces that have lightmaps ARE included because
  `World.lightmaps` covers every lightmapped face; pickup `maps/b_*.bsp` LightmapSets are out of
  scope and get no AO). blocked = fraction < 1 && !startsolid.
  `factor = clamp(1 - 0.85*blocked/12, 0.45, 1.0)`, stored byte = factor*255 rounded. AO is a
  MULTIPLIER on base lightmap RGB only: `lm_eval_face` applies `ao/255` to the intensity before
  dlight adds, so lightstyle rebuilds (`fill`, `update_lit`, partial style refills) re-apply AO and
  dlight adds (plus their occlusion masks) stack on top un-darkened. `--no-ao` -> `ao: []` on every
  face -> lm_eval_face takes the `have_ao = false` path; verified BYTE-IDENTICAL screenshots vs
  77f0ca2 on e1m1 and e1m2 spawn (fixed-dt, freeze-styles, 1920x1080).
- CACHE: `$XDG_CACHE_HOME/bloodquake/ao/<map>.ao`, default `~/.cache/bloodquake/ao/`, fallback
  `./ao_cache` when neither XDG_CACHE_HOME nor HOME is set (works from any cwd). File name =
  `ao_map_key(map_file)` (basename without .bsp, other bytes -> `_`). Only AO bytes derived from
  the map's own BSP geometry are stored. 40-byte little-endian header + payload: magic "BQAO" (4),
  version u32 (4), nfaces u32 (8), samples u32 (12), strength/floor/dist f32 (16/20/24), layout
  checksum u32 (28, FNV-1a over map name + face count + per-face w/h/num_styles/9 frame f32 bits),
  payload checksum u32 (32, FNV-1a over AO bytes), texels u32 (36); payload = per-face w*h bytes
  in lightmap order. Decode rejects any magic/version/count/sample/param/checksum/length mismatch
  (truncated, corrupt, stale or retuned cache) and recomputes; read or write errors (missing,
  unreadable, read-only dir) just fall back to compute (`cache=write-failed` in the summary).
  e1m1 file 138,420 bytes, e1m2 172,249 bytes. Header carries samples/strength/floor/dist, so
  tuning constants invalidates old caches automatically (no manual version bump needed).
- LOGS: startup line after `lightmaps:` (play + freefly): `ao: off` or
  `ao: baked (samples=12, strength=0.85, cached 1 ms)` / `computed 245 ms`; changelevel prints the
  new map's line; end summary: `ao summary: faces=4563 luxels=138380 min=0.45 mean=0.87
  samples=12 strength=0.85 cache=hit|written|write-failed|miss ms=0.79`.
- TIMINGS (llvmpipe host, Xvfb :98, 1920x1080): uncached compute e1m1 242-249 ms, e1m2 264-269 ms
  (1.66M / 2.07M point traces ~0.15 us each; single-threaded, no tasks needed); cached load 0.8-1.1 ms
  (read+decode ~140-172 KB). engine_geom_ms with AO computed 427-434 vs cached 62-69 (the uncached
  run adds the ~245 ms compute on top of the ~65 ms geometry load).
  Changelevel e1m1 -> e1m2 hits the e1m2 cache (`cached 1 ms`). Per-frame cost: none (AO only read
  in lm_eval_face on style/dlight rebuilds; lightmap update avg_us 52 on vs 54 off in a live-style
  run = noise).
- TUNING TRIPS: AO_DIST 96 + strength 0.85 gave mean 0.78 on e1m1 and visibly darkened whole
  corridor walls (mean screen ratio 0.74 at spawn = mud); 48 units (3 texels) + 0.85 gives mean
  0.87/0.88 and local contact darkening only (spawn screen ratio 0.89, e1m2 spawn 0.97, pool
  under-ledge 0.91; e1m1/e1m2 min factor 0.45 = floor reached at some luxels). Pool freefly view
  `900,860,-255,90,-25` shows the metal ledge/steps darkening under the overhang with the turb
  water crop pixel-identical (max diff 5) — liquids/turb are untouched. Liquid shader default on.
- VERIFICATION: `blood check` ok, `blood lint` 0, `blood test` 255/255, `(cd engine && blood
  build)` ok, `gl_loader_win.c` strict syntax check clean (untouched, no new GL functions).
  Screenshots 1920x1080 Xvfb :98 `--fixed-dt 16.6667 --freeze-styles --mute`:
  `/tmp/opencode/ao_final_e1m1_on.png` / `ao_base_e1m1.png` (77f0ca2, == `ao_new_noao_e1m1.png`),
  `/tmp/opencode/ao_final_e1m2_on.png` / `ao_base_e1m2.png` (== `ao_final_e1m2_noao.png`),
  `/tmp/opencode/ao_final_pool_on.png` / `ao_final_pool_off.png` (+ `ao_final_pool_diff.png`),
  `ao_e1m1_spawn_diff2.png` (darkening heatmap: arch undersides and wall/floor contacts).
  Live-style run (no --freeze-styles): style_changes=17 rebuilds=11 style_faces=2175, AO-on/off
  ratio identical at frames with style1=308 (f30, 0.8896) and style1=264 (f90, 0.8896), darkening
  pattern correlation 1.0 -> AO survives lightstyle rebuilds. `--debug-dlight 330
  --no-flashblend` e1m2: dl_faces=1553, glGetError 0. Cache tests: corrupt byte / truncated file
  -> `computed ... cache=written`; read-only dir -> `computed ... cache=write-failed`, game
  continues, glGetError 0. All runs glGetError 0.
- FRICTION: (1) `PhysWorld.new` is `move`, so the load path cannot build one from the `bsp` it
  must return; `q1fs.clip_move_to_brush(bsp, 0, 0, zero, ...)` is the free-function world clip and
  avoids changing q1fs. (2) Blood tests can use `?` (no `fails` row needed) — `let bsp =
  q1fs.Bsp.parse(...)?` turns a bad synthetic fixture into a test failure; `q1fs.BspError` is an
  enum so `{ .. }` catch patterns are refused. (3) `str + str` is rejected; build paths with
  clone+push or `"${a}/b"`. (4) `FaceLightmap` has no face index/normal: normal comes from
  cross(s_step, t_step) and any remaining handedness flip is resolved by hull point-content probes
  at center +/- n (1 unit) — costs 2 cheap BSP walks per face. (5) e1m1 style 1 flicker is not on
  screen at the spawn view under fixed-dt (f30 vs f90 pixel-identical even though style values
  differ), so prove AO-on-style-rebuild with the pure `ao_lightmap_multiply_and_dlight_add` test
  (fill at 264, change style to 550, fill, check AO scaled again; dlight add not scaled).
## Scars (blood 0.0.30, R18b: per-pixel alias lighting shader + entity-box dlight shadows)

- FILES: `alias_shader.blood` (new: `ALIAS_VS`/`ALIAS_FS` CStr GLSL 1.20 constants, `AliasShader`,
  `alias_shader_init`/`alias_shader_free`/`alias_shader_off`, `alias_text`, `draw_alias_shaded`,
  pure mirrors `alias_shade_vec_model`/`alias_shadevec_world`/`alias_base_light`/
  `alias_dlight_pixel_rgb`, test `alias_shader_math`); `render.blood` (`Gl.normal_pointer` =
  glNormalPointer, GL 1.1, no Windows shim needed); `entity_models.blood`
  (`mdl_mesh_blend_dl_normals_into`, test `alias_normals_builder`; the fixed-function
  `mdl_mesh_blend_dl_into` body is UNTOUCHED); `dlights.blood` (`AliasDlights.key[4]` =
  light owner keys); `occlusion.blood` (`OcclBox`, `occl_boxes_fill`, `occl_box_contains`/
  `occl_box_hits_sphere`/`occl_box_blocks_segment`/`occl_box_segment_blocked`,
  `alias_dl_box_keep`, `alias_dl_occlude_boxes`, `occl_apply_box_shadow`,
  `occl_update_entities`, OcclCache emasks/dirty/entity counters, test `occl_box_shadow_math`);
  `lightmap.blood` (lm_eval_face multiplies the dlight add by min(world mask, entity mask)/255;
  lm_update_faces refills `emask_dirty` faces; update_lit treats `occ.entity_dirty` as dirty);
  `play.blood` (alias_shader init/log/free, eboxes fill per frame after interp.advance,
  occl_update_entities, shader vs fixed alias/viewmodel paths, alias dlight occlusion with
  boxes, viewmodel occlusion, `occl:` summary fields `entity_active/faces/refills/ms/max_ms`);
  `world_scene.blood` (`DrawBatch.normals/shadevec/shade_norm`, free-fly alias batches build
  normals); `window.blood` (`Options.no_alias_shader`, `--no-alias-shader`, USAGE, option test,
  free-fly init/log/draw/free).
- SHADER (GLSL 1.20, compatibility built-ins; no new GL 2.0 entry points, no $ in GLSL):
  - VS: `v_wpos = gl_Vertex.xyz; v_wnrm = gl_Normal; gl_TexCoord[0] = gl_MultiTexCoord0;
    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;` — geometry positions are already
    world-space (view matrix is the modelview), normals come from the GL 1.1 `glNormalPointer`
    array (ALIAS_GL_NORMAL_ARRAY 0x8075, stride 12) enabled around the alias draw only.
  - Normals: MDL has no geometric normals; we use the lightnormalindex anorm vectors rotated by
    the entity R = Rz(yaw)Ry(-pitch)Rx(roll) (same rot_vec_sc as per-vertex dlights), stored in a
    parallel `Vec<f32>` normal buffer (3/vertex) by `mdl_mesh_blend_dl_normals_into`; the shader
    interpolates + normalizes => smooth per-pixel base shading and close to old brightness.
  - FS: `N = normalize(v_wnrm); base = clamp(clamp(1 + dot(N, shadevec), 0, 2) * shade_norm, 0, 1)`
    (== alias_vertex_light at a vertex), then up to 4 per-pixel dlights using the exact
    `alias_dlight_rgb` formula (`L=org-P; d2=dot(L,L); if d2>=r^2||d2<=1e-6 skip; ndl=dot(N,L)/d;
    if ndl<=0 skip; add += col*(ndl*(1-d/r))`), `light = clamp(base+add,0,1)`,
    `gl_FragColor = vec4(texture2D(tex, uv).rgb * light, 1)`. `shadevec` uniform =
    `alias_shadevec_world(angles)` = R * normalize(cos(-yaw), sin(-yaw), 1) so
    dot(N_world, shadevec) == dot(anorm, shadevec_model); `shade_norm` = shadelight/200 from
    lighting.blood (viewmodel keeps its min-24/ambient clamps via alias_light(..., true)).
  - Uniforms are 15 NAMED scalars/vec3s (`tex`, `shadevec`, `shade_norm`, `dl_count`, `dl_org0..3`,
    `dl_col0..3`, `dl_rad0..3`) set with existing glUniform1f/1i/3f; `tex` unit 0 set once at
    init. Texture = the same palette-expanded skin texture `alias_tex` binds (skin/fullbright
    state unchanged). Draw helper binds program/texture/arrays (vertex, texcoord, normal),
    draws, disables arrays and `use_program(0)`; post-alias passes (sprites, translucent liquid,
    fx/halos, HUD/menus) unaffected (glGetError 0).
  - Lights in the shader = the per-entity set AFTER `dl_alias_set` + `alias_dl_occlude_boxes`
    (nearest <=4 lights the entity can actually see; occluded ones do not contribute), so
    per-entity visibility gates which lights hit a model while falloff is per pixel.
  - `--no-alias-shader` = legacy lighting: fixed-function per-vertex alias path AND pre-R18
    occlusion (no entity boxes anywhere, no viewmodel occlusion), so output is byte-identical
    to 77f0ca2. Automatic fallback (compile/link/uniform/GL error, no GLSL -> glCreateShader 0)
    logs `alias lighting: fixed-function (fallback: <reason>)` and keeps entity shadows on.
    Log line is `alias lighting: shader (glsl 1.20)` or the fallback, printed at startup in
    both run_play and free-fly. Compile-failure path exercised with a broken ALIAS_FS
    (`fragment compile: 0:38(2): error: ...`, glGetError 0).
- ENTITY SHADOWS (default on; `--no-alias-shader` restores the exact legacy path):
  - Boxes come from `game.srv.entity_boxes` (SOLID_BBOX/SOLID_SLIDEBOX monsters/player/crates,
    ~45 on e1m1) converted by `occl_boxes_fill` (world AABB = origin+mins/maxs) and shifted by
    the render interpolation delta of the matching snapshot RenderEntity id so shadows track
    the drawn (10 Hz-interpolated) origins.
  - World/brush/pickup lightmap dlights: per-light world grids (R12, unchanged) + a separate
    per-face entity overlay `OcclCache.emasks[fi]` (w*h bytes, empty = no shadow). Per frame
    `occl_update_entities` gathers candidate boxes per live gridded light (skip owner key ==
    box.id, skip box containing light origin, skip box outside light sphere), walks the faces
    in that light's cached `OclLight.faces` plus faces shadowed last frame, and for each
    (face, light, box) calls `occl_apply_box_shadow`: orient face plane normal toward light,
    side-prefilter box (behind face / beyond light), project the 8 box corners onto the face
    plane to get a tight texel rect (+1 texel margin, full face only if a corner is parallel),
    then exact segment-vs-AABB slab test per texel in that rect only (OCCL_VIS_OCCLUDED = the
    existing 12% soft remnant). Face mask = any box blocked; mask bytes compared with last
    frame; changed faces flagged `emask_dirty` and listed, `occ.entity_dirty` true ->
    `update_lit` refills/sub-uploads only those faces (combined with world mask by min in
    lm_eval_face). Faces with no shadow left are cleared and refilled. Pickup BSP LightmapSets
    don't get entity shadows (world only). Halos/flashblend unchanged.
  - Cost: no full-map face scan (uses cached per-light face lists); work is O(lights * boxes *
    touched faces * 8 projections) + per-texel slab only inside projected rects. Measured GPU
    (RTX 4060, novsync): e1m2 monsters+fire 320 frames entity_ms total 1.0 ms (0.08 ms max
    call); worst-case moving --debug-dlight e1m2 walk entity_ms 18.2 ms total over 320 frames
    (~57 us/frame avg, 0.10 ms max) vs world occl total 586 ms; monsters idle with a steady
    light only recompute when boxes/light move. In the common no-dlight frame it's a few
    checks (0.00 ms).
  - Alias/viewmodel dlights: `alias_dl_occlude_boxes(set, phys, origin, boxes, self_id)` keeps
    a light only if the world ray is clear AND no box blocks light->origin (`occl_box_segment_
    blocked`: skips the lit entity's own box `self_id`, the light owner's box via
    `AliasDlights.key`, and any box containing the light origin). Entities pass their RenderEntity
    id; the viewmodel now also occludes from the eye origin with self_id = 1 (player edict) and
    is excluded from its own box; player muzzle flash key 0/owner rules keep self-shadowing off.
  - Owner conventions: light owner box skipped for that light; boxes containing/overlapping the
    light origin skipped (light overlapping a monster does not black out); self box never blocks
    the entity being lit.
- TESTS: `alias_shader_math` (base formula == alias_vertex_light over normals/yaws/pitch/roll/
  shade_norm; per-pixel dlight == alias_dlight_rgb incl. degenerate/back/outside/multi-light;
  fallback text), `alias_normals_builder` (normals match alias_normal_world + unit length, mesh
  byte-identical to mdl_mesh/blend, fixed builder == mdl_mesh_dl), `occl_box_shadow_math`
  (segment slab, self/owner/contains rules, alias_dl_box_keep, face box shadow rect: blocked
  centre, behind face/beyond light/off-side none, EntityBox->OcclBox + interp delta), plus
  `--no-alias-shader` option test. Gates: blood check ok, blood lint 0, blood test 253/253
  (engine + q1fs + game), engine blood build ok, `clang --target=x86_64-pc-windows-msvc
  -fsyntax-only -Wall -Wextra -Werror gl_loader_win.c` clean (file untouched; glNormalPointer is
  GL 1.1, exported by opengl32/libGL).
- VERIFICATION (Xvfb :99 llvmpipe + Omen DP-3 `--window-pos 3840,0` RTX 4060 novsync):
  - A/B vs 77f0ca2 (worktree /tmp/opencode/bq_basewt): `--no-alias-shader` deterministic
    captures are BYTE-IDENTICAL (md5 equal, 0 px) on e1m1 play walk+fire frames 60/90, e1m2 play
    walk frame 60, e1m1 free-fly spawn 220,1520,-160,180. Shader-on differs only on alias
    pixels (e1m1 play f60 3847 px >0 max 11; e1m2 6049 px max 16; free-fly 13142 px max 30).
  - Screenshots `/tmp/opencode/bq_light_*`: e1m1 free-fly grunt+dog shader vs legacy + crop
    (`bq_light_e1m1_freefly_{shader,legacy}.png`, `bq_light_e1m1_ff_crop.png`) — per-pixel smooth
    vs per-vertex facets; e1m2 play grunt with debug dlight 150 (`bq_light_e1m2_dlight_*` +
    `bq_light_dlight_crop.png`); monster shadow: e1m2 play walk=190 look 0,265, --debug-dlight
    205: `bq_light_e1m2_shadow_{shader,legacy}.png` + `bq_light_shadow_crop.png` +
    `bq_light_shadow_diff.png` (shadow wedge on platform floor + door frame left of the grunt,
    6717 px >10 diff, max 30); muzzle flash/fire frames e1m2 (`bq_light_e1m2_fire_*`) and e1m1
    play (`bq_light_e1m1_play_*`).
  - Perf RTX novsync: e1m1 play walk+fire 320f 1024x768 new 1620 fps / 0.62 ms vs legacy
    1785 / 0.56 (alias_cpu 285 vs 241 us, alias_gl 108 vs 71 us, frame +60 us); 1920x1080 e1m2
    monsters+fire new 1638 fps / 0.61 ms vs legacy 1890 / 0.53 (alias_cpu 255 vs 208, alias_gl
    101 vs 69). Off-screen free-fly e1m1 320f: new 2176 fps vs legacy 2206 vs base 2191 (no
    regression). Legacy vs base e1m1 play: 1920-2017 fps vs 1910-2017 (alias_cpu 220 vs 212 us,
    within run noise; fixed builder untouched). `--no-shader-liquid`, `--fx-demo`, `--debug-
    dlight`, e1m1/e1m2 play fire all glGetError 0.
- NOTES / CAVEATS: entity shadow is a per-face single visibility byte combined across lights by
  min (same approximation as the world mask): a texel shadowed from light A is attenuated for
  all lights on that face. Box shadow uses the full segment (no OCCL_BACKOFF) and no soft edge
  beyond the lightmap's linear filter + 12% remnant, so shadows read as 1-2 texel soft smudges
  (16-unit lightmap texels) — stronger with warm/closer lights. Viewmodel occlusion is new
  behavior (GLQuake never shadowed the gun); it only drops lights blocked by world/boxes from
  the eye. Free-fly has no entity boxes/dlights (static alias shader base lighting only;
  normals prebuilt at load). `--no-alias-shader` intentionally disables entity shadows too so
  it stays byte-identical to 77f0ca2; automatic shader fallback keeps them.
- FRICTION: (1) glNormalPointer has NO size argument (GL_NORMAL_FLOAT_ARRAY is always 3) —
  signature is (type, stride, pointer); passing 4 args shifted everything and threw
  GL_INVALID_VALUE/ENUM (MESA_DEBUG=1 found it). (2) `let mut` is banned; `for..break true} else
  {false}` is the searched-loop idiom. (3) Eval/play scripts: `--play-input walk` moves along the
  view yaw, so changing `--play-look` changes where you end up (our e1m2 walk=190 / yaw 265 vs
  270 lands at the same room spot; yaw 240 walks into a different room). Debug dlight = view
  forward*DIST − 24z, so large DIST with downward pitch puts the light under the floor; pitch 0
  keeps it at eye-24. (4) `--debug-dlight` re-places a keyed light each frame while the view
  moves -> grid rebuilds every frame (expected debug cost); stationary view rebuilds once.

## Scars (blood 0.0.30, R19: Doom-style automap overlay — Tab, on by default)

- FILES: `engine/automap.blood` new (`LIQ_*`, `AM_WALL_NZ_MAX=0.6`, `AM_MIN_SEG_LEN=2.0`,
  `AM_ZOOM_LEVELS=7`, `MapSeg`/`MapBounds`/`MapView` (Copy), `Automap`, `automap_empty`,
  `am_round_i64`, `face_is_wall`, `face_has_surface`, `liquid_kind_name`, `seg_key`,
  `automap_add_seg`, `automap_build`, `automap_bounds`, `automap_status_text`, `automap_zoom`,
  `zoom_step`, `automap_margin`, `map_fit`, `map_view`, `map_to_screen`, `arrow_points`,
  `seg_quad`, `automap_rgb`, `draw_automap`; tests `automap_projection_math`,
  `automap_zoom_steps`, `automap_arrow_yaw`, `automap_face_filter`, `automap_liquid_kinds`,
  `automap_segment_dedupe`, `automap_seg_quad_math`); `window.blood` (`Options.no_automap`
  default false, `Options.automap_at`, `--no-automap` / `--automap` / `--automap-at N`, USAGE
  lines, `options_args` asserts); `play.blood` (`PLAY_TAB=43`, `PLAY_MINUS=45`, `PLAY_EQUALS=46`,
  `PLAY_KP_MINUS=86`, `PLAY_KP_PLUS=87`, `PLAY_MOUSEWHEEL=0x403`; `amap` built right after
  `bsp = geom.3` and rebuilt on changelevel; state `automap_open`, `automap_zoom_idx`,
  `automap_toggles`, `automap_frames`, `automap_draw_ns`; Tab toggle in the SCREEN_GAME key
  branch; wheel zoom in the event loop; draw after `draw_messages` and before the F3 overlay;
  summary line). NO new GL entry points (`gl_loader_win.c` untouched: `draw_mesh`,
  `draw_solid_quad`, `draw_textured_2d` only). README: engine table, controls table, flags,
  front-end bullet, Automap limits gap row, screenshot row (`docs/screenshots/automap.png`,
  `automap-zoom.png`), 265 tests / ~49k lines.
- EXTRACTION (`automap_build(bsp)`): world model faces only — `submodels[0]`'s
  `firstface..firstface+numfaces` range (fallback: every face when numfaces == 0);
  brush submodels (doors/platforms/buttons/pickups) are NOT in that range and are not drawn.
  Per face: skip `SURF_DRAWSKY` (4) | `SURF_DRAWSPRITE` (8); plane normal flipped when
  `face.side != 0`, skip when `|nz| > 0.6` (floors/ceilings/sloped floors); remaining faces are
  walls. Liquid tint = texture name via `texinfos[texinfo].texture` -> `bsp.texture_name` ->
  `liquid_kind_name` (lower_ascii contains: teleport > lava > slime > water > none). Boundary
  edges (`face_vertex_index` around the polygon, closing edge included) are projected to XY;
  edges shorter than 2 units are dropped; dedupe = canonical (rounded-to-unit, ordered-endpoint)
  string key in a `Map<str, u64>` so an edge shared by two wall faces (or traced backwards) is
  emitted once. No collinear merging needed — it reads clean. Bounds = min/max of the kept
  segments (e1m1 x -592..1504 y -416..3064; e1m2 x -784..2144 y -1408..1736; the BSP submodel 0
  bbox is 15 units wider each side = the hull expansion, so the map covers the level geometry).
  Counts: e1m1 5059 faces seen / 3013 wall faces -> **3456 segments, 1 liquid** (one short
  teleport-textured wall); e1m2 4892 / 2888 -> **3917 segments, 10 liquids** (teleport lines
  visible purple). e1m1 segments >=16 units: 3126 of 3456 (no point raising the min length).
  Built once at map load (~ms) — skipped entirely with `--no-automap`.
- MAPPING: `MapView { center_x, center_y, scale, cx, cy }`; `map_fit(b, sw, sh, margin)` =
  min((sw-2m)/w, (sh-2m)/h) (aspect preserved, 0.01 floor for degenerate bounds);
  `automap_margin(sw, sh)` = `sh*0.075` clamped to >= 36 px and <= 20% of the width (57.6 px at
  768, 81 at 1080). `map_view`: zoom step 0 centres the bounds (ignores the player); any zoomed
  step centres on the player so the arrow stays on screen. `map_to_screen`: +X right, +Y flipped
  up (screen y down). Zoom levels 1, 1.5, 2, 3, 4, 6, 8 (`automap_zoom(idx)` / `zoom_step(idx,
  dir)` clamp 0..6). Player arrow `arrow_points(sx, sy, yaw_deg, size)`: Quake yaw 0 = +X (screen
  right), +90 = +Y (screen up), tip = p + (cos yaw, -sin yaw)*size, base 0.6*size behind,
  +-0.55*size sideways (tip + 2 tail corners; e1m1 spawn yaw 90 points up, e1m2 spawn yaw 270
  points down). Segments are quads (`seg_quad`, 4 screen corners, half_px thick and extended
  half_px at both ends so joints close; half_px = max(0.85, sh*0.0011) = 1.7 px wide at 768).
- DRAW (`draw_automap(am, font_tex, title, px, py, yaw_deg, zoom_idx, sw, sh, mut mesh)`):
  `begin_2d_overlay` -> OPAQUE dark backdrop quad (0.015, 0.02, 0.03, alpha 1.0 — tried 0.92 and
  0.96, the HUD and the "player entered the game" message ghosted through the map lines) -> one
  untextured 8-float mesh (walls 6 verts each with per-kind colour, yellow arrow (1, 0.85, 0.2),
  grey north triangle at top centre) drawn with `draw_mesh` -> dark backing strips behind the
  title / "N" / hint text -> text mesh (conchars scale 2.0: title "AUTOMAP  <level>" top-left,
  "N" under the compass, "TAB close   wheel / +/- zoom   zoom 1.0x" bottom-left) via
  `draw_textured_2d` -> `end_2d_overlay`. Colours `automap_rgb`: wall (0.86, 0.88, 0.92), water
  (0.40, 0.68, 1.0), slime (0.45, 0.85, 0.35), lava (1.0, 0.45, 0.18), teleport (0.78, 0.5, 1.0).
  Game-state independent: every world wall is always drawn, no fog of war.
- CONTROLS / STATE: Tab in play (`SCREEN_GAME`, console closed, `!opts.no_automap`) flips
  `automap_open` (the check is the small `else if down && !repeat && sc == PLAY_TAB` arm in
  run_play's SCREEN_GAME key branch — a later rebind / Options row replaces it). Mouse wheel
  (`SDL_MOUSEWHEEL = 0x403`, x int32 @16, y int32 @20, +y = up) and `-`/`=`/KP-`/`+` zoom while
  open (ignored when closed). Game keeps running underneath (no pause, no cheat, no faked state); mouse
  LOOK is ignored while open (`if !automap_open { look_delta ... }`), keyboard movement, firing
  and impulses still work. Resets `automap_open = false` on: Esc pause, `--menu-at` hook,
  console open (grave), ACT_MAIN_MENU, ACT_START_SKILL, ACT_LOAD, ACT_RESTART, changelevel;
  `automap_zoom_idx = 0` on new game/load/restart/changelevel (zoom survives a pause). Tab in a
  menu/console/free-fly does nothing (free-fly has no automap at all). Draw order: HUD -> menus
  -> console -> messages -> AUTOMAP -> F3 overlay -> cursor -> screenshot, so F3/console/menus
  stay on top (verified). `--automap-at N` debug hook opens it at frame N (counts as a toggle;
  also added to the `start_in_menu` condition).
- LOGS: startup (after the `ao:` line) and changelevel: `automap: on (segments=N, liquids=M)` or
  `automap: off` (with `--no-automap` the map is not built at all: `segments=0`). Summary line
  after `messages:`: `automap: segments=N liquids=M toggles=T open_frames=F draw_us=U zoom=Z`
  (draw_us = average of the automap draw only over frames it was drawn).
- TESTS (7): projection math (fit height-limited 0.64 for a 1000-unit square at 1024x768 with
  64 px margin, corners on the margin box, Y flip, +X right, width-limited wide bounds centred
  vertically, 1920x1080, margin clamp, degenerate bounds), zoom steps + player-centred zoomed
  view (marker at screen centre), arrow yaw 0/90/180/270 tip + tail corners + 45 deg, face
  filter (|nz| <= 0.6 boundary, sky/sprite flags vs turb/plane/back bits), liquid name
  classification + colour separation, segment dedupe (repeat, reversed, sub-unit rounding,
  < 2 units dropped, bounds growth, liquid counter, status text), seg_quad (horizontal, vertical,
  diagonal centre/width, zero-length safe).
- VERIFICATION (Xvfb :99 1024x768 unless noted; Xvfb :98 1920x1080 for the FHD shots; all runs
  `--mute --fixed-dt 16.6667 --freeze-styles`, glGetError 0 everywhere):
  - Screenshots: `/tmp/opencode/bq_automap_e1m1_1024.png`, `bq_automap_e1m2_1024.png`,
    `bq_automap_e1m1_1080.png`, `bq_automap_e1m2_1080.png` (frame 35, `--automap-at 20`):
    recognizable e1m1/e1m2 layouts filling the margin box, crisp 2 px walls, yellow arrow at the
    spawn pointing north (e1m1) / south (e1m2), compass + title + hint, purple teleport lines on
    e1m2, one on e1m1; arrow crop `r19_arrow_e1m1.png`, `r19_arrow_e1m2.png`.
  - Closed path is PIXEL-IDENTICAL to 2fc6ab2: built the baseline in a worktree
    (`/tmp/opencode/r19-base`), same args `--frames 70 --fixed-dt 16.6667 --freeze-styles
    --screenshot-at 50`, md5 equal for e1m1 idle, e1m1 `--play-input "walk=60,jump=8,fire=20"`,
    e1m2 idle, e1m2 walk — and `--no-automap` gives the same md5s (5 comparisons, 0 differing px).
  - Live XTest sequence (`/tmp/opencode/r19_live.sh`, `bqkey2.py`, 1500 frames, `--debug-overlay`
    on): Tab -> map over the frame with the F3 overlay on top; hold W 0.55 s -> arrow moved 40 px
    up the corridor with the map open (game live, keyboard works); `=` x3 -> ZOOM 3.0X centred on
    the arrow; Tab -> normal game with HUD at the new position; Tab then Esc -> pause menu drawn
    normally (no map; Tab while paused ignored); Esc, Tab -> map again; grave -> console open
    with the map closed (reset), grave -> game. `automap: segments=3456 liquids=1 toggles=4
    open_frames=370 draw_us=519`. Shots `/tmp/opencode/bq_automap_live_{0..9}_*.png`.
  - Mouse-look gate: same `rel 200 0` XTest motion with `--automap-at 1` -> `play view end`
    angles stay (0, 90, 0); without the map the same motion turns the view to yaw -1035 (the
    usual relative-mode over-accumulation). Wheel: XTest buttons 4,4,5 while open -> zoom 1.5
    (2 ups, 1 down); while closed -> zoom stays 1.0. `--no-automap`: 3x Tab -> `automap: off`,
    `toggles=0 open_frames=0`, `--automap-at 5` ignored, frame is the plain game
    (`/tmp/opencode/bq_automap_noauto.png`). Changelevel (`--automap-at 5 --changelevel-to e1m2
    --changelevel-after 100`): open for frames 5..99 then closed, second `automap: on (segments=
    3917, liquids=10)` line, summary segments=3917 open_frames=95. Quickload (`--automap-at 5
    --save-at 20 --load-at 60`): open_frames=55 (closed by the load).
  - Perf: closed = zero cost (no build with `--no-automap`; nothing drawn when closed). Open:
    Xvfb 1024x768 300-frame smoke `walk=60,jump=8,fire=20` off 84.2 fps / 11.90 ms (draw 10.91)
    -> on 80.9 fps / 12.37 ms (draw 11.16, automap draw_us=623). Omen DP-3 (`--window-pos
    3840,0`) novsync: off 3281 fps / 0.31 ms (draw 268 us) -> on 1546 fps / 0.65 ms (draw 604 us,
    automap draw_us=192); vsync 120 fps both (draw 771 -> 891 us, automap 209 us). The cost is
    the per-frame mesh build (3456 segs x 6 verts = 20,736 `push_vertex` calls) + 20k untextured
    verts; a cached world-space VBO + GL translate/scale would cut it but adds GL state.
  - Gates: workspace `blood check` ok, `blood lint` 0 findings, `blood test --engine native`
    265/265 (258 + 7), `(cd engine && blood build)` ok, `gl_loader_win.c` untouched.
- CAVEATS: world model only (doors/platforms/buttons/pickups are brush submodels outside the
  world face range, so e1m2's exit doors and the lifts/doors in general are missing); almost no vertical
  liquid faces exist in id1 maps (liquids=1 on e1m1, 10 on e1m2), so the liquid tint is a
  detail, not a feature you see at a glance; the title/hint/compass are covered by the F3
  overlay when it is on; screen messages (centerprint) drawn before the automap are hidden by
  the opaque backdrop while the map is open; no panning and no player-centred scroll at zoom 1
  (step 0 always fits the whole level); the map is not drawn in free-fly; Settings.no_automap /
  Options row / rebindable action are left for the Enhanced-options lane (this lane has
  `Options.no_automap` + `--no-automap`/`--automap` + the small Tab check in run_play).
- FRICTION: (1) `blood check automap.blood` accepts a single file but `Bsp.face_vertex_index`
  is a method (`bsp.face_vertex_index(fi, c)`); `kind.clone()` on a `u8` is nonsense and the
  checker refused it before it became a runtime surprise. (2) The USAGE string in window.blood
  mixes real newlines (first half) with `\n` escapes (second half) — scripted replacements must
  match whichever the target line uses. (3) Backdrop alpha: 0.92 and 0.96 both ghosted the HUD
  and the boot message through the walls; opaque is what actually reads as a map. (4) In the
  XTest wheel test the first wheel event landed before `--automap-at 10` opened the map
  (`open=false`), so two ups and one down netted zoom 1.0 — use `--automap-at 1` for wheel/key
  tests. (5) `to_i32()` on a u32 from the event bytes gives the signed y (-1 for wheel down) —
  the wheel branch works; the only bug in that test was the timing.

## Scars (blood 0.0.30, R19b: automap floor-plan filter — drop ceiling structures)

- WHY: user feedback on R19 ("a bunch of ceiling structures on the map... clean floor-plan map, walls
  that bound playable space only"). Diagnosed by bucketing the kept wall faces by z / height /
  texture / "distance to solid below the face base" (throwaway BSP analyzer in Python, cross-checked
  against the engine counts): e1m1 kept 3456 segments from 3013 wall faces but only ~1247 faces
  actually stand on a floor. The clutter is 16-unit-tall faces high above the floor:
  - e1m1 north room: the octagonal dome/skylight rim + diagonals (`tech04_1` z 128..160 / 96..144)
    over a floor at -176/-80 (ceiling 128/224) — the "starburst" on the map;
  - e1m1 NW room: coffered ceiling grid (`tech04_1` z 208..224) under the ceiling at 224;
  - e1m1 big hall (NE): coffer grid `tech04_1` z 96..112 above the ceiling slab at 92 (132
    segments) plus upper wall pieces over the pit (e.g. x=1024 z -256..144, a ceiling step above the
    lower room's ceiling at -256);
  - e1m2: `wizmet1_2` ceiling structures z 400..416, 576..640, 696..707 (the "X" tower roof, hall
    coffers), `wiz1_1` z 272..288, `wizwood1_5` — all with their bases 60..600 units above any floor.
  Face-base → solid distance for wall faces: 0..4 units 1688 segments, 4..9 29, 9..17 23, 17..25 42,
  25..33 4, >33 ~1395 — a clean gap above ~32 units.
- FIX (`engine/automap.blood`): `AM_FLOOR_PROBE = 24.0` (1.5 Quake steps), `AM_FLOOR_OFFSET = 2.0`,
  `AM_PROBE_LIFT = 2.0`, `AM_BASE_Z_TOL = 1.0`; `face_probe_base(vs, n)` = bottom-edge midpoint
  (average XY of vertices within 1 unit of the lowest) + n*2 into the air side, z = zmin + 2;
  `face_stands_on_floor(bsp, vs, n)` probes hull-0 point content (`q1fs.world_headnode(bsp, 0)` +
  `q1fs.hull_point_contents(bsp, 0, head, p)`) at the base point and then downward in 1-unit steps up
  to 24: floor-adjacent when the base is already non-empty (buried base) or the first non-empty
  content (solid OR liquid: `!= q1fs.CONTENTS_EMPTY`, so pool walls rising from a water surface
  count) is reached within 24 units. Pure decision `probe_floor_ok(top, hit_depth)`. `automap_build`
  gathers a face's vertices first, rejects faces failing the probe, then emits edges as before;
  `Automap.faces_floor` counts kept floor walls. Segment dedupe is unchanged and still keeps the XY
  line of a wall the BSP split into stacked faces (its floor-standing piece contributes it), so a
  wall that runs down to the floor is never lost; faces that never reach a floor (lintels, ceiling
  steps, upper walls over open space) drop out. Toggle / zoom / tint / arrow / draw path untouched.
- COUNTS (engine log, verified against the Python analyzer exactly): e1m1 **3456 → 2223 segments**
  (liquids 1, bounds unchanged -592..1504 / -416..3064), e1m2 **3917 → 2221** (liquids 10, bounds
  unchanged -784..2144 / -1408..1736). Map-load cost ~3 ms (game_ms 39 with `--no-automap` → 42).
  Automap draw cost on Xvfb 1024x768 fell: 671 → 450 us (e1m1), 775 → 460 us (e1m2) per open frame.
- TESTS: new `automap_floor_filter`: `face_probe_base` (quad → (2, 32, 2); flipped normal → -2; sloped
  face with one low corner → that corner + normal), `probe_floor_ok` boundaries (solid/water/slime
  top → true; empty with hit 3/24 → true, 24.5/25/99/-1 → false), and a synthetic `q1fs.Bsp` literal
  (`am_test_bsp()`: 128-unit room, hull-0 nodes/leafs with solid/empty/water leaves, 6 vertical
  +x faces + 1 floor quad) → `automap_build` gives faces_seen 7 / wall 6 / floor 4, 4 segments at
  x = 0, 64, 112, 120, bounds 0..120 × 0..64, liquids 0: x=0 floor wall KEEP, x=32 hanging face
  (bottom 96 above floor) DROP, x=64 base 20 above floor KEEP (probe hit 23), x=96 base 30 above
  floor DROP (hit 33), x=112 buried base KEEP, x=120 wall rising from water KEEP, floor quad skipped.
  Fixture gotchas: hull-0 node planes with a negative normal need `PLANE_ANYX/ANYY/ANYZ` (a
  `plane_type < 3` plane uses `point[type] - dist`, ignoring the normal sign), and a leaf child code
  is `-(leaf + 1)` (leaf 0 → -1 solid, leaf 1 → -2 empty, leaf 2 → -3 water).
- VERIFICATION (worktree `/tmp/opencode/bq_amwt`, branch `automap-filter`; Xvfb **:98** only — the
  Enhanced-options lane owns :99; never :0): `--automap-at 20 --screenshot-at 35 --mute --fixed-dt
  16.6667 --freeze-styles` at 1024x768 and `--width 1920 --height 1080`: screenshots
  `/tmp/opencode/bq_automap2_{e1m1,e1m2}_{1024,1080}.png` (octagon/coffers/tower-X gone; every room
  outline, corridor, doorway narrowing, pillar, stair and the pool octagon kept; e1m1 start room
  reads cleanly, `r20_start_room_ba.png`, `r20_before_after_e1m1.png` before/after);
  `/tmp/opencode/bq_automap2_zoom_{e1m1,e1m2}.png` (zoomed views). Closed path pixel-identical to
  554908e: baseline built in a worktree (`/tmp/opencode/r20-base`), md5 equal for e1m1 idle
  (3bf25acb…), e1m1 walk (5d76c3c8…), e1m2 idle (43afdcb1…), and `--no-automap` the same. XTest on
  :98 (`/tmp/opencode/r20_live.sh`, Tab/hold W/`=`×3/Tab/Esc/Tab/Esc/Tab/grave): `toggles=4
  open_frames=382 zoom=3.0`, F3 overlay, pause menu and console still draw above/no map, shots
  `/tmp/opencode/bq_automap2_live_*.png`. Changelevel (`--automap-at 5 --changelevel-to e1m2
  --changelevel-after 100`): 2223 → `automap: on (segments=2221, liquids=10)`, closed after the
  change (open_frames=95). `--no-automap`: `automap: off`, segments=0. glGetError 0 everywhere.
- CAVEATS: this is a floor plan at the floor level — raised balconies/upper-storey walls over open
  space are dropped with the ceiling structures (their floor-standing walls / ledges stay), as are
  doorway lintels (door gaps open up, which is what you want) and 8-16-unit trims that float
  (e1m1's pool rim lip). 1.5-step tolerance (24) keeps walls that sit on a step/ledge or start at a
  water surface; a wall whose base floats more than ~22 units above the ground is treated as
  ceiling structure. README: front-end bullet, Automap limits row, refreshed docs/screenshots/
  automap{,-zoom}.png.

## Scars (blood 0.0.30, R20: Options -> Enhanced page — live persisted toggles for every beyond-parity feature)

- FILES: `settings.blood` (`Settings` + `shader_liquid`/`alias_light`/`ao`/`dlight_occl`/`flashblend`/`aniso`/`smooth`/`crosshair`/`automap`, `DIRTY_*` bits, `parse_aniso_token`/`normalize_aniso`/`aniso_label`/`aniso_cfg_text`/`cycle_aniso`, `bool_setting_value`/`set_bool_setting`/`bool_setting_dirty`, `ENH_ROW_*`, `enhanced_adjust`, pub `persist_settings(s, cfg, dirty)`, cfg keys `shaderliquid= aliaslight= ao= dlightoccl= flashblend= aniso=0|2|4|8 smooth= crosshair= automap=`, `settings_line` carries them; tests `enhanced_settings_parse_format`, `enhanced_menu_adjust_and_persist`); `menu.blood` (`MENU_ENHANCED=4`, `OPT_ROW_ENHANCED=5`, `OPT_ROW_BACK=6`, `EnhancedView`, `OptionsView.enh`, `enhanced_view`, `enhanced_value`, `menu_row_scale/step/y0` + `ENH_ITEM_SCALE=2.5`/`ENH_ITEM_STEP=30`/`ENH_ITEMS_Y0F=0.30`, `menu_item_hit_kind`, Options 7 rows / Enhanced 10 rows: Shader Liquids, Per-Pixel Models, Ambient Occlusion, Dlight Shadows, Dlight Halos, Anisotropic Filtering, Smooth Animation, Crosshair, Automap, Back); `window.blood` (`Options` tri-state `shader_liquid/alias_light/ao/dlight_occl/flashblend/automap: Option<bool>`, `aniso: Option<u8>`, `smooth`/`crosshair: Option<bool>`, `--no-aniso`/`--aniso off|2|4|8`/`--no-smooth`/`--no-interp`/`--smooth`/`--no-crosshair`/`--crosshair`/`--ao`/`--automap` tri-state, `effective_settings` applies all, `run_3d_loop(..., disp_settings)` uses cfg `ao`/`shader_liquid`/`alias_light` and `aniso_apply_ids` on the world tex ids; free-fly has no menu/console); `render.blood` (`aniso_ext_present`, `aniso_max_level`, `aniso_setting_level` (pure), `aniso_effective`, `aniso_setting_text`, `aniso_apply_one`, `aniso_apply_ids`; `aniso_level`/`aniso_text`/`apply_aniso` retained as max-preset wrappers); `lightmap.blood` (`LightmapSet.ao_on`, `lm_eval_face(..., ao_on, buf)`, `LightmapSet.refresh_lit(dls, now, occ)` = fill_lit + glTexImage2D of every atlas in place + `dl_version` + `rebuilds`); `ao.blood` (`ao_faces_of_lms` projects LmFace back to q1fs.FaceLightmap layout, `ao_apply_lms(mut lms, bsp, map_file, enabled)` — checksum identical to the original pre-R20 cache so existing `.ao` files hit in ~1 ms); `hud.blood` (`draw_hud(..., crosshair: bool)` skips only the 4-arm cross); `play.blood` (`SCREEN_GAME=5`, `ACT_OPEN_ENHANCED=17`..`ACT_ENH_BACK=21`, `menu_enter(MENU_OPTIONS,5)=ACT_OPEN_ENHANCED`/`6=ACT_OPT_BACK`, `menu_enter(MENU_ENHANCED,0..8)=ACT_ENH_TOGGLE`/`9=ACT_ENH_BACK`, `CmdFlags.dirty: u32` replaces the two dirty bools, console commands `shaderliquid/aliaslight/ao/dlightoccl/flashblend/smooth/crosshair/automap [on|off]` (no arg toggles, bad token usage) + `aniso [off|2|4|8]`, help lines (57/59 chars), `run_play` preloads cfg/settings before map load (cfg `ao=` picks AO bake, `automap=` whether the map is built), `world_tex_count` (first `wstats.textures` scene ids) for aniso re-apply, `PlayRender.aniso_setting`/`aniso_ids`, live sync block after pending resolution, changelevel re-applies aniso/settings, summary uses `settings.flashblend`).
- LIVE SYNC: one idempotent block in `run_play` after pending resolution compares `settings.*` against `app_*` trackers (initialised before autoexec so autoexec/console changes apply on frame 0) and applies in the same frame:
  - shaderliquid: free old program, `liquid_shader_init()` (off -> `liquid_shader_off("setting off")`), log `liquid:`; init failure reverts the setting to Off, marks dirty, saves (`liquid: fixed-function (fallback: ...)`).
  - aliaslight: clears `pr.alias_mesh` + `pr.vm_mesh` (fixed vs shader mesh layouts differ; the shader builder also fills normals), re-init/free alias shader, same honest revert on init failure. `entity_shadows = settings.alias_light && settings.dlight_occl` is computed per frame (legacy alias off = no boxes/alias/viewmodel occlusion, same as `--no-alias-shader`).
  - dlightoccl / aliaslight occlusion change: `occ.reset()` + every `pr.bsp_occ[k].reset()`; if now off (or entity shadows off) `refresh_lit` world + each pickup (strips masks = distance falloff only), then set `dl_version = 0xFFFFFFFFFFFFFFFF` on world + pickups so update_lit refills with whatever masks rebuild next frame. `occ_update*` calls gated by `settings.dlight_occl`.
  - ao: `ao_apply_lms(mut scene.lightmaps, bsp, bqgame.map_file_for(level), true)` + `ao_on=true` + `scene.ao` update + `refresh_lit`; off: `ao_on=false`, `scene.ao.enabled=false`, `refresh_lit`. (`ao_summary: off` when off.) Works from a `--no-ao` start (re-attaches from cache/compute).
  - aniso: `pr.aniso_setting` update + `aniso_apply_ids(scene.texture_ids[0..world_tex_count], v)` + `aniso_apply_ids(pr.aniso_ids, v)`; new alias/pickup uploads call `aniso_apply_one(tex, pr.aniso_setting)` (alias_tex, bsp_model_batches: only when the model texture has mips) and push to `pr.aniso_ids` (cleared in `clear_play_textures`). Lightmap atlases/sprites/sky/HUD untouched.
  - smooth: off resets `anim`/`vm_anim`/`interp` and the frame skips anim+vm_anim advance (draws current frames only), resets interp before advancing each frame (snapshot origins/angles for drawing + eboxes), and `rview = snap.view` instead of `view_render(...)`; on resumes.
  - automap: off closes the map (Tab / `--automap-at` / draw check `settings.automap`), on builds the map lazily if `!amap_built` (`amap_built` tracks build state across changelevel).
  - flashblend/crosshair: read live at the draw site (`draw_dlight_halos` + `draw_flash_blend`, `draw_hud(..., settings.crosshair)`), no sync needed.
- PERSISTENCE / PRECEDENCE: cfg values load first; CLI flags are session-only overrides in `effective_settings`. `persist_settings(s, cfg, dirty)` writes the live value only for dirty keys and the cfg value otherwise (bits: `DIRTY_DISPLAY`, `DIRTY_VSYNC`, `DIRTY_SHADERLIQUID` .. `DIRTY_AUTOMAP`); every menu/console change marks its bit and calls `settings_changed` (saves immediately + logs `settings:`). Verified: cfg with `ao=1` + `--no-ao --aniso 2 --no-crosshair` runs off/2x/off and leaves cfg byte-identical; menu toggles rewrite cfg immediately and restart restores values + logs.
- LAYOUT: Enhanced page uses its own y0/pitch/scale so 10 rows + hint fit at 768 and 1080: rows at `sh*0.30 + i*30`, glyph 20 px (scale 2.5); last row bottom 520.4 < hint 688 at 768, 614 < 1000 at 1080; Options 7 rows at the old 42 px pitch: bottom 567.8 < 688, 686 < 1000. Hit-testing uses `menu_item_hit_kind(kind, ...)` with the same per-kind layout (hover + click verified at both resolutions; row centres hit their own row at 1024x768 and 1920x1080 in `menu_math`).
- VERIFICATION (Xvfb :99/:98, llvmpipe, `--fixed-dt 16.6667 --freeze-styles --mute`, all glGetError 0):
  - Baseline 554908e worktree A/B: default e1m1 walk f60/f100, e1m1 idle f100, e1m2 idle f100 = BYTE-IDENTICAL md5s; existing `--no-ao`, `--no-shader-liquid`, `--no-alias-shader`, `--no-dlight-occl`, `--no-flashblend`, `--no-automap` (and e1m2 `--debug-dlight 330`) still byte-identical to baseline; free-fly slime pit default identical too.
  - Live console toggle vs startup flag: `ao off` == `--no-ao`, `aliaslight off` == `--no-alias-shader`, `dlightoccl off` == `--no-dlight-occl`, `flashblend off` == `--no-flashblend`, `shaderliquid off` == `--no-shader-liquid`, `automap off` == `--no-automap`, and (new-binary both sides) `aniso off/2/4` == `--aniso`, `crosshair off` == `--no-crosshair`, `smooth off` == `--no-smooth`: all md5-identical. Every toggle off-then-on roundtrip returns to the default md5 (aliases/anim/interp/AO/shaders re-init cleanly). `--no-ao` + live `ao on` == default (cache hit 1 ms, log `ao: baked (... cached 1 ms)`).
  - Screenshots `/tmp/opencode/bq_enh_{ao,alias,liquid,halos,aniso,crosshair}_{on,off}.png` (+ `_pair` crops, `bq_enh_smooth_{on,off}_f100/f101.png`): AO 574,948 px differ (corner/contact darkening; `ao_on` == default), alias 3,495 px (e1m2 grunts), liquid 8,369 px (e1m2 water band), halos 50,400 px (debug dlight disc), aniso 115,400 px (receding floor/walls), crosshair 56 px (16x16 centre). Smooth: `anim: blends=0 blend_frames=0` + `entity interp: blends=0 ...` with `smooth: off` vs blends=334/blend_frames=1919 on e1m2 walk=120; f100 on-vs-off differ in the moving-entity bbox (472,395)-(572,526) only.
  - Menu: `/tmp/opencode/bq_enh_options_1024.png`, `bq_enh_page_1024.png`, `bq_enh_page_1024_toggled.png`, `bq_enh_hover_row4.png`, `bq_enh_options_back_click.png`, `bq_enh_options_1080.png`, `bq_enh_page_1080.png`, `bq_enh_page_1080_hover.png`; XTest keyboard navigation/toggles (cfg written live with 7 keys changed), mouse hover row highlight + click toggle + Back row click + Options Back click + Resume click all hit the right rows at both resolutions. Automap interactive: `/tmp/opencode/bq_enh_automap_on_tab.png` (map), `bq_enh_automap_off_tab.png` (plain game after console `automap off` + Tab), `bq_enh_automap_reenabled_tab.png` (map after `automap on` + Tab), summary `automap: ... toggles=2 open_frames=131`.
  - Console: `--console-cmd "ao off,aniso 4,crosshair off,shaderliquid maybe,aniso 16,help,ao"` -> `ao = off`, `aniso = 4x`, `crosshair = off`, usage lines for bad tokens, `ao` toggles back on, cfg keys updated; help lines 57/59 chars.
  - Gates: workspace `blood check` ok, `blood lint` 0 findings, `blood test --engine native` 267/267, `(cd engine && blood build)` ok, `gl_loader_win.c` untouched (aniso uses existing glTexParameterf/glGetFloatv/glGetString).
- CAVEATS: AO live toggle covers world lightmaps (pickup BSP atlases have no AO, as before); aniso live re-apply covers world textures + alias skins + pickup model textures (sprites/sky/lightmap atlases/sky are untouched; without `GL_EXT_texture_filter_anisotropic` it is a no-op and the menu value still stores the preset); shader init failure on toggle reverts the setting to Off (menu shows Off, cfg saved Off — note the initial startup automatic fallback keeps the cfg value as loaded and logs fallback); smooth off still samples dlights/lightmaps normally and its interp counters count actual snapshot origin jumps; free-fly ignores the live toggles (no menu/console there) but honours cfg + CLI; menu hover on page entry selects whichever row the pointer rests on (X cursor at centre hovers the aniso row).

## Scars (blood 0.0.30, R21: key-binding layer + Options -> Controls menu)

- FILES: `engine/keybind.blood` new (pure except `load_bindings`/`save_settings_binds`):
  `BIND_COUNT=17`, `ACTION_FORWARD`..`ACTION_WEAPON8` (0..16), `CTRL_ROW_RESET=17`/`CTRL_ROW_BACK=18`/
  `CTRL_ROW_COUNT=19`, `KEY_NONE=0`, `KEY_MOUSE_BASE=600`, `KEY_MOUSE1..3=601..603`, `DEFAULT_KEYS`
  `[u16; 17]` = `[27,23,5,8,226,45,601,44,54,31,32,33,34,35,36,37,38]`, `@derive(Copy) Bindings { keys:
  [u16; 17] = DEFAULT_KEYS }` (34 bytes, Copy OK), `default_bindings`, `code_of_sc`/`sc_of_code`
  (code = sc+1, 1..512), `code_of_mouse`/`mouse_of_code`/`is_mouse_code`, `action_for_code/sc/mouse`
  (i64, -1 none), `bind_action(b, action, code) -> (Bindings, i64 swapped)` (code 0 = unbind, conflict
  SWAPS the two actions' bindings, other action may become unbound), `unbind_action`, `key_token`,
  `key_label`, `parse_key_token`, `scancode_reserved`, `code_bindable`, `parse_action_name`,
  `action_name`, `action_label`, `bind_cfg_key`, `binding_label`, `bindings_cfg_text`,
  `parse_bindings`, `bindings_line`, `load_bindings`, `save_settings_binds(s, b)` (writes
  settings_text + bind lines), `CapAction { Ignore, Cancel, Unbind, Bind(u16) }`, `capture_key_event(sc,
  repeat)`, `capture_mouse_event(btn)`, `scancode_char`; tests `keybind_tokens_roundtrip`,
  `bindings_defaults_table`, `bindings_bind_swap_reset`, `bindings_cfg_roundtrip`,
  `bindings_capture_events` (5 new -> 273 total).
- CODE SCHEME / TOKENS: binding = u16: 0 unbound, 1..512 keyboard (code = SDL scancode + 1), 601..603
  mouse. **Mouse naming is Left/Right/Middle**: SDL button 1 (left) = `KEY_MOUSE1` "Mouse1"/"Mouse 1";
  SDL button 3 (right, XTest button 3) = `KEY_MOUSE2` "Mouse2"/"Mouse 2"; SDL button 2 (middle) =
  `KEY_MOUSE3` "Mouse3"/"Mouse 3". `code_of_mouse(btn)` maps SDL btn -> code (1->601, 3->602, 2->603)
  and `key_token`/`key_label` switch on the CODE, not `mouse_of_code` (doing otherwise printed
  Mouse 3 for Mouse 2). Tokens: letters `A`..`Z`, digits `1`..`9`,`0`, `F1`..`F24`, arrows
  `Up`/`Down`/`Left`/`Right`, `Space`, `LShift`/`RShift`/`LCtrl`/`RCtrl`/`LAlt`/`RAlt` (labels
  `Shift`/`Ctrl`/`Alt`), `Tab`, `Enter`, `KPEnter`, `Esc`, `Backspace`, `Delete`, `Grave` (label
  `` ` ``), `Minus`/`Equals`/`LBracket`/`RBracket`/`Backslash`/`Semicolon`/`Apostrophe`/`Comma`/
  `Period`/`Slash` (labels `- = [ ] \ ; ' , . /`), `CapsLock`, `PrintScreen`, `ScrollLock`, `Pause`,
  `Insert`/`Home`/`PageUp`/`End`/`PageDown`, `NumLock`, `KPDivide`/`KPMultiply`/`KPMinus`/`KPPlus`/
  `KPEnter`/`KP1`..`KP9`/`KP0`/`KPPeriod`/`KPEquals`, `Mouse1..3`, `none`/`Unbound`; anything else ->
  `Key <sc>` (label `Key <n>`, parses back via `key<n>`). `parse_key_token` lowercases and strips
  spaces/underscores only (`-` is the Minus label; "Mouse 1" -> "mouse1", "Key 300" -> "key300", plus
  aliases like `lmb`/`rmb`/`mmb`, `return`, `del`, `pgup`). Tests assert token AND label round-trip
  for ~60 codes and mouse 1..3.
- ACTIONS: names/labels `forward`/Forward, `back`/Back, `left`/Move Left, `right`/Move Right,
  `run`/Run, `jump`/Jump, `fire`/Fire / Use, `automap`/Automap, `console`/Console, `weapon1..8`/
  Weapon 1..8. `parse_action_name` strips space/_/-/` so `move_left`, `Fire / Use`, `fire/use`,
  `use`, `fireuse`, `strafe left`, `w3`, `weapon 8` all parse. Defaults = the old hardcoded layout
  (W/S/A/D, LShift, Space, Mouse 1, Tab, grave, digits 1..8).
- RESERVED (fixed system keys, rejected by `bind` and ignored by capture): scancodes 41 Esc, 42
  Backspace, 76 Delete, 60 F3, 62 F5, 66 F9, 68 F11, 69 F12, 70 PrintScreen (`scancode_reserved`).
  F1/F2/F4/F6/F7/F8/F10 and arrows/Enter ARE bindable as gameplay actions — menus still use
  arrows/Enter/click hardcoded. `bind` error lines: `bind: Esc is reserved (system key)`,
  `bind: unknown action (try: bind)`, `usage: bind <action> <key>   (bind lists all)`,
  `usage: unbind <action>`, `bind: unknown key '<tok>'`.
- CFG: one line per action `bind_<action>=<token>` (`bind_forward=W`, `bind_fire=Mouse2`,
  `bind_console=Grave`, `none` unbound), appended after the settings lines by `save_settings_binds`.
  `settings_text`/`parse_settings` are UNCHANGED (existing exact-string tests hold); `parse_bindings`
  scans the whole file for `bind_` keys (case-insensitive key). Tolerant: starts from defaults;
  garbage value or reserved/non-bindable code -> that action's default; unknown action ignored;
  duplicate lines last-wins; after parsing, duplicate keys across actions resolve lower-index keeps
  the key, higher action gets its default if free else unbound (`bind_forward=S` + `bind_back=S`
  -> forward=S, back=none). `load_bindings()` reads SETTINGS_PATH (defaults if missing). Startup log
  adds `binds: <bindings_line> (defaults|bloodquake.cfg)` after `settings:`; every change logs
  `binds: ... (saved=true)` plus `bind: forward = Up` / `bind: swapped automap = W`; exit adds
  `binds end: ...`. `settings_changed(s, cfg, dirty, binds, out)` and `apply_vsync(..., binds, out)`
  now take Bindings; `run_text`/`execute_command` take `mut binds: Bindings` (mutations by console
  `bind`/`unbind`/`resetbinds`, autoexec, aliases, exec propagate in place). Exit uses
  `save_settings_binds(to_save, binds)`.
- PLAY INPUT (play.blood event loop): SCREEN_GAME keydown/keyup: `act = action_for_sc(binds, sc)`;
  Esc fixed pause; `act == ACTION_CONSOLE` down/!repeat opens console (sets
  `console_swallow_char = scancode_char(sc)`); `act == ACTION_AUTOMAP` toggles under
  `settings.automap`; `-`/`=`/KP zoom stay hardcoded; held actions forward/back/left/right/run/jump/
  fireuse set `keys.* = down`; weapons fire `pending_impulse` on down/!repeat; F5/F9 fixed
  save/load. Mouse buttons 1..3 in SCREEN_GAME map via `action_for_mouse` (held or edge; mouse 1
  default Fire/Use = `keys.attack`), while console is open a bound Console mouse button closes it.
  Console keydown branch closes on `action_for_sc(binds, sc) == ACTION_CONSOLE` or Esc; the console
  TEXTINPUT swallow is now `console_swallow_char` (grave swallows '`' or '~', letters/digits swallow
  their own lowercase char, 0 = nothing). Free-fly keeps its hardcoded keys (no Controls page).
  `--play-input` script phases untouched (they bypass bindings). `open_console_from_play` helper
  centralises the open (start text input, banner, log `console: [open]`).
- CONTROLS PAGE: `menu.blood` adds `MENU_CONTROLS=5` (**SCREEN_GAME moved 5 -> 6**),
  `OPT_ROW_ENHANCED=5`/`OPT_ROW_CONTROLS=6`/`OPT_ROW_BACK=7`, Options is now 8 rows
  (0 sens, 1 invert, 2 mode, 3 res, 4 vsync, 5 Enhanced, 6 Controls, 7 Back), `menu_count` options 8 /
  controls 19. `OptionsView` gained `binds: Bindings` (default defaults) and `cap: i64 = -1` and LOST
  `@derive(Copy)` (72 bytes > 64 `large_copy_struct` lint; params borrow so no fallout).
  `menu_row_label(MENU_CONTROLS, i, ov)`: i < 17 -> `"<Action>: <binding_label>"` or
  `"<Action>: Press a key..."` when `ov.cap == i`; 17 `Reset Defaults`; 18 `Back`. Layout
  `CTRL_ITEM_SCALE=2.0`, `CTRL_ITEM_STEP=24.0`, `CTRL_ITEMS_Y0F=0.28` via `menu_row_scale/step/y0`
  (hit-testing shares it; slot = top-8..top+16 tiles exactly): at 768 rows 215.04..663.04 with
  title/subtitle ending 186.9 and hint at 688; at 1080 rows 302.4..750.4, hint 1000. `draw_menu`
  hint switches to `"Press a key...   Esc cancel   Backspace/Delete unbind"` while `ov.cap >= 0`.
  New play.blood actions `ACT_OPEN_CONTROLS=22`, `ACT_BIND_START=23`, `ACT_BIND_RESET=24`,
  `ACT_CTRL_BACK=25`; `menu_enter`: Options 6 -> OPEN_CONTROLS, 7 -> OPT_BACK; Controls 0..16 ->
  BIND_START, 17 -> BIND_RESET, 18 -> CTRL_BACK. Pending resolution: OPEN_CONTROLS sets screen
  MENU_CONTROLS + menu_sel 0 + cap_row -1; BIND_START sets `cap_row = menu_sel` (AFTER the event
  batch, so the click that opened capture can never bind itself); CTRL_BACK returns to Options with
  `menu_sel = OPT_ROW_CONTROLS`; BIND_RESET restores defaults + saves. Esc in Controls -> CTRL_BACK.
  `menu_open_text` gained `"controls"`.
- CAPTURE (run_play event loop): `cap_row >= 0 && screen == MENU_CONTROLS && !console.open` branch
  sits right after the F3 system-key check and BEFORE the console/SCREEN_GAME/menu branches, so
  everything (keyups, mouse motion, clicks, wheel) is swallowed. KEYDOWN -> match
  `capture_key_event(sc, repeat)`: Cancel (Esc) -> cap_row=-1 + `bind: capture cancelled`; Unbind
  (Backspace/Delete) -> `bind_set_save(..., 0)`; Bind(code) -> `bind_set_save` (swap + save + logs);
  Ignore (repeat, reserved, sc 0/>511) -> stay. MOUSEBUTTONDOWN -> `capture_mouse_event(btn)` binds
  Mouse 1/2/3; other buttons ignored. MOUSEMOTION hover is additionally guarded by `cap_row < 0`
  (so the highlight does not move under the prompt). F11/Alt+Enter, F12, F3 stay live during
  capture (fixed system keys). `bind_set_save(b, action, code, settings, cfg, dirty, out)` is the
  single path used by capture, console `bind`/`unbind` and `binds_reset_save` for resetbinds.
  Console `bind` list is 3 actions per line (6 lines) so all 17 fit the console's 8 visible
  scrollback rows; help adds two lines (`keys: bind (list), bind <action> <key>, unbind <action>` /
  `      bindlist (same as bind), resetbinds`).
- LAYOUT / HIT: row-centre clicks at 1024x768 and 1920x1080 hit their own rows (Controls rows
  0..18 verified by XTest clicks: row 6 = Fire / Use opened capture, row 18 = Back returned to
  Options, row 0/1 click-open + LMB bind). `menu_math` asserts 19 rows fit at both sizes,
  title/subtitle bottom < row 0, each row centre hits itself, row 19 misses, far-left misses.
- VERIFICATION (Xvfb :99 1920x1080 screen; scratch cwds `/tmp/opencode/r21-run*`; all glGetError 0):
  - Deterministic default captures vs 42aea91 baseline worktree (`/tmp/opencode/bqkc-base`,
    `--mute --fixed-dt 16.6667 --freeze-styles --screenshot-at 80 --frames 86`): e1m1 idle
    `3bf25acb…`, e1m1 `--play-input "walk=60,jump=8,fire=20"` `580bd998…`, e1m2 idle `fad6b3ad…`,
    e1m2 `--play-input walk=120` `c3064c41…`, e1m1 `strafe=40` `4cbc2870…` — ALL BYTE-IDENTICAL to
    baseline (md5 equal); `--play-input "walk=120,jump=8,fire=20" --frames 400` frame-380 PNG
    `dcb30dba…` identical and `play view end/play end/automap` summary lines identical.
  - Interactive 1024x768: pause (mouse click) -> Options -> Controls screenshot
    `r21_controls_1024.png`; Enter on Forward -> row `FORWARD: PRESS A KEY...` + hint
    `PRESS A KEY... ESC CANCEL BACKSPACE/DELETE UNBIND` (`r21_capture.png`); Tab during capture ->
    `bind: forward = Tab` + `bind: swapped automap = W` (`r21_after_swap.png`; no map toggle, menu
    unchanged); Esc cancel on Jump -> cfg byte-identical (`r21_cfg1 == r21_cfg2`); Delete on Run ->
    `bind: run = Unbound` (`r21_after_unbind.png`); right mouse button on Fire / Use ->
    `bind: fire = Mouse 2` (`r21_after_mouse.png`); forward=I, automap=M, console=F1, weapon2=Q,
    jump=J (`r21_custom.png`, `r21_custom.cfg`); Reset Defaults (`r21_reset.png`,
    `r21_cfg_reset.cfg` = defaults); click on Forward row -> capture prompt with cfg unchanged
    (`r21_click_open.png`, md5 == reset cfg); next LMB -> `bind: back = Mouse 1` + `bind: swapped
    fire = S` (`r21_click_bind_mouse1.png`). cfg written immediately after each change.
  - Restart with the custom cfg: startup `binds: forward=I ... (bloodquake.cfg)`; with
    `--debug-overlay` POS screenshots: start 480.0 -352.0 110.0 -> hold W 0.7 s -> still 480.0
    -352.0 110.0 SPD 0.0 (old key dead) -> hold I 0.7 s -> 480.0 -178.9 90.8 SPD 35.0 (moves) ->
    hold Up 0.5 s -> unchanged 480.0 -173.4 89.4 (`r21_pos_{start,after_w,after_i,after_up}.png`).
  - Live binds run: tap Q with weapon2=Q -> axe selected (`play end weapon=4096.0 ammo=0.0`,
    `r21_w_axe.png` vs `r21_w_shotgun.png`); XTest button 3 (right) with fire=Mouse 2 -> ammo
    25 -> 24, button 1 (left, unbound) -> no change; M opened the automap (`r21_live_automap_m.png`),
    Tab while open did nothing (`r21_live_tab_nothing.png`, same map), M closed it; grave (unbound)
    did nothing (`r21_live_grave_nothing.png`), F1 opened the console (`r21_live_console_f1.png`);
    typed `bind` (6-line listing, `r21_live_console_bind.png`), `bind forward up`, `unbind jump`,
    `resetbinds`, `bind forward esc` (reserved), `bind jump F11` (reserved), `bind bogus q`, `bind
    forward` (usage) all logged; grave closed the console after reset; Tab toggled the map and W
    walked after resetbinds (`play view end y=-207.26`, `automap toggles=4 open_frames=284`,
    `console: commands=8`). `--console-cmd "bind,unbind jump,bind forward up,bind,resetbinds,..."`
    scripted run matches.
  - Garbage cfg: `bind_forward=garbage`->W, `bind_jump=F12` (reserved)->Space,
    `bind_console=Backspace`->Grave, `bind_bogus=Q` ignored, `bind_back=Up`, `bind_run=none`,
    `bind_fire=Mouse 2`, `bind_weapon1=Key 300` all kept; startup `binds:` line reflects it and
    the cfg is rewritten canonically at exit.
  - 1920x1080 interactive: Options 8 rows `r21_options8_1080.png`, Controls
    `r21_controls_1080.png`, hover `r21_controls_1080_hover12.png`, capture
    `r21_capture_1080.png`, click row 6 -> `bind: fire = Mouse 2` (`r21_rebind_1080.png`), Back row
    18 -> Options (`r21_options_after_back_1080.png`), Enter on Controls -> row 0 capture -> I
    (`r21_controls_1080_after_i.png`); 1024x768 Options 8 rows `r21_options8_sel6.png`,
    `r21_options8_1024.png`; keyboard-only Options Down x6 Enter -> Controls, Esc -> Options
    with Controls selected, Esc -> pause (`r21_controls_kb.png`, `r21_options_back_from_controls.png`,
    `r21_pause_after_back.png`, `r21_resumed.png`).
  - Gates: workspace `blood check` ok, `blood lint` 0 findings, `blood test --engine native`
    273/273, `(cd engine && blood build)` ok; `gl_loader_win.c` untouched (no new GL entry points).
- FRICTION / CAVEATS: (1) Mouse numbering: task wording "mouse buttons 1..3 (Left/Right/Middle)"
  + "Fire/Use to Mouse 2 (fire via XTest button 3)" means Mouse 2 = SDL right button (SDL 3) and
  Mouse 3 = middle (SDL 2) — `code_of_mouse` maps SDL btn 1->601, 3->602, 2->603; labels must switch
  on the code. (2) `OptionsView` hit the 64-byte Copy lint once `Bindings` (34 B) was added -> drop
  `@derive(Copy)` (affine local `ov.binds = binds` assignment still works). (3) `capture_event(is_mouse,
  code, repeat)` tripped `bool_param_flag` -> split into `capture_key_event(sc, repeat)` +
  `capture_mouse_event(btn)`. (4) Console `bind` listing 17 lines scrolled out of the 8 visible
  scrollback rows -> list 3 per line (6 lines). (5) XTest/menu gotchas: SDL warps the pointer to the
  window centre at creation, hovering a main-menu row and overwriting menu_sel; parking before launch
  is undone, so park AFTER the loop runs and either navigate from clicks on row centres (root =
  window abs origin + drawable coords) or reset selection with explicit key presses. Taps sent in the
  first ~1 s all queue into the engine's first event poll and collapse (pending only keeps the last
  action) -> wait ~2.4 s after the window appears before driving. (6) The automap hint (`TAB close`)
  and the pause-menu hint line stay static default-key text after a rebind; a Console key that is
  also a typing character (e.g. M) closes the console when typed there (the bound key is the
  toggle); free-fly keeps its hardcoded keys; no CLI overrides for bindings.

## Scars (blood 0.0.30, R22: lighting quality — NULL-sample faces were fullbright, AO speckle)

- SYMPTOM (user, 1920x1080 play e1m2 exit chamber, 3 shots): "Bright yellow faces, Lighting
  looks flat/blocky, also one step is extremely bright on its front face". Shot 1: a horizontal
  bright yellow band on a staircase riser below the arch while the rest of the room was nearly
  black. Shot 2: nose against the arch's left pillar — the pillar's side was saturated yellow/
  orange, flat and blocky. Shot 3: a vertical bright strip on the right pillar's return face.
  Raw shots mean luminance ~12-17/255; x3-brightened copies saturate the bad faces to yellow.
- ROOT CAUSE 1 (parity bug, the bright faces): id1 has 586 normal world faces in e1m1 and 672 in
  e1m2 with `lightofs == -1` and `styles[0] == 255` — no lightmap samples. GLQuake's
  `GL_CreateSurfaceLightmap` (gl_rsurf.c:1572) allocates a lightmap block for EVERY non-sky/turb
  surface and `R_BuildLightMap` (gl_rsurf.c:138-230) starts with `blocklights = 0`, runs the style
  loop only `if (lightmap)` (NULL samples -> skipped), then stores `dest = 255 - t` (t = 0) and
  blends with GL_ZERO/GL_ONE_MINUS_SRC_COLOR -> texel * 0 = black (intensity 0) (dlights still
  add: `surf->dlightframe` path runs regardless). Our `q1fs/world.blood` skipped those faces when
  picking a lightmap index, leaving `lm = 0xFFFFFFFF` -> vertices sampled the atlas's reserved
  WHITE texel -> the face rendered at full texture brightness. Those faces are the bright step
  riser and both arch pillars' side faces:
  - bright step = face 4692 `wiz1_4` x=-352 y[-588,-420] z[392,408] (lightofs -1), a 3x12 grid
    whose neighbours 4694/4696 have raw style-264 values 0..14 (black). 672/4463 = 15% of e1m2's
    lit faces and 586/4563 = 13% of e1m1's were fullbright this way; e1m1 spawn had a tiny
    distant `wswamp2_2` sliver (face 3757) glowing (72 px).
  - arch pillar side (shot 2) = face 4861 `exit02_2` y=-660 x[-640,-608] z[456,584]; the same
    face on the other pillar (4842, y=-328) is the shot-3 bright strip. Both lightofs -1. The
    arch curve itself (wenter01 faces 289-298) is genuinely raw-bright in id1 (face 291 raw
    124..233 -> 29/70 texels clamp at 255 with style 264) — reference formula, not a bug.
  Evidence: raycast of every shot pixel against the BSP gave the face ids; evaluated grids from
  the BSP lighting lump match the engine formula `(raw * 264) >> 7`; the engine's old
  `--no-ao` A/B vs f415371 proves the changed pixels are exactly those faces.
- FIX 1 (`q1fs/world.blood` world_build_face_batches): every kind-0 face gets a `FaceLightmap`.
  With data: as before. Without (`lightofs < 0` / `styles[0] == 255` / out-of-range): grid
  width/height + frame are still computed and a `FaceLightmap { num_styles: 0, samples: [] }` is
  pushed, so vertices get a REAL lm index and texel-centre lu/lv; `lm_eval_face` -> `lm_texel_at`
  with num_styles 0 returns 0 = BLACK; `lm_face_uses_style` never matches it, so style rebuilds
  leave it alone; dlights still add on the black base (R_AddDynamicLights parity). The reserved
  white texel stays for `lm == 0xFFFFFFFF` (sky/turb/synthetic demo batch). Face counts now
  e1m1 5149 faces / 149110 texels (was 4563 / 138380), e1m2 5135 / 188813 (was 4463 / 172209);
  still one 1024^2 atlas. `q1fs/world_tests.blood`: 7 tests updated to the new contract (face 1 of
  the fixture now gets black grid index 1 with lu/lv 0.5/1.5; the "lightofs -1 gives lm MAX and
  legacy white" test is now "lightofs -1 gives a black grid, not lm MAX"; sky/turb worlds have
  lightmaps.len() == 1 for the non-special face). New engine test `lm_nodata_face_black_and_dlight`
  (fill -> 0, style change stays 0, dlight adds (120,100,50) on the black base).
- ROOT CAUSE 2 (AO blockiness): `ao_compute_face` rotated the 12-sample cosine hemisphere by a
  per-texel hash phase (`ao_phase(fi,x,y)`). On 16-unit texels the sample threshold noise became
  salt-and-pepper dither: e.g. riser 4698 had factors 115/255 next to 255/255 in the same row;
  faces 4361/4694/4696/4638/4637 row 1 alternated 255,147,165,201,183... Under GL_LINEAR that
  reads as blocky dark blobs on exactly the steps and pillar bases the user was looking at.
  Metric over e1m2 (all factors): mean |adjacent-texel diff| 0.0699 -> 0.0340 (-51%), adjacent
  jumps >= 30/255: 32998 -> 12507 (-62%), mean factor 0.885 -> 0.884 (contact darkening kept).
- FIX 2 (`engine/ao.blood`): `AO_VERSION` 1 -> 2. One hemisphere rotation per face (`ao_phase(fi,
  0, 0)`, rotated once, world-space dirs precomputed once per face) instead of per texel; raw
  factors go through new pure `ao_blur3x3(raw, w, h)` ([1 2 1]/4 binomial per axis, borders
  clamped to the edge texel so edges do not darken further; uniform grids unchanged) and are then
  quantised. `ao_compute` skips faces with `num_styles == 0` (black faces get no AO bytes and no
  traces: ao faces still 4563 e1m1 / 4463 e1m2, same luxel counts); `ao_cache_decode` computes its
  expected payload over faces with `num_styles > 0` and returns an EMPTY vec for skipped faces
  (payload size is unchanged, 172209 bytes e1m2). Old `.ao` caches are rejected by the version
  field (verified: v1 file copied into a scratch cache dir -> "computed 256 ms" + rewritten; new
  binary's e1m2 v2 cache payload 172209 bytes, md5 differs). `ao_layout_checksum` also changes
  (face count 4463 -> 5135) so layout mismatches are caught as well. New test `ao_blur3x3_math`
  (uniform preserved, spike 4/16 / 2/16 / 1/16, corner clamp 9/16 / 3/16 / 1/16, 3x1 strip
  [1,0,0] -> [0.75,0.25,0], degenerate inputs). `ao_room_corner_vs_open_floor` unchanged and
  passing (corner still < 230, edge between corner and open, mean 0.7..1).
- PARITY: `--no-ao` vs f415371 (baseline worktree + hooks, same poses, 1920x1080, --fixed-dt
  16.6667 --freeze-styles) differs ONLY on NULL-sample faces and only DARKER (no brighter px):
  e1m1 spawn 72 px >10 (the distant wswamp2_2 sliver), e1m2 spawn 1 px, exit step view 104159 px
  (the band), pillar view 554350 px (the side face). That is the parity fix itself, not an AO
  change. AO-on vs AO-off delta: e1m1 spawn mean 31.75 -> 31.88 (before -> after, AO smoothing),
  e1m2 spawn 27.15 -> 27.16, exit arch closeup (p4 pose) 100 px >6 (AO only touched by smoothing).
- VERIFICATION (Xvfb :98 1920x1080, llvmpipe, --mute --fixed-dt 16.6667 --freeze-styles, all
  glGetError 0; before = f415371 + temp --debug-pos hooks, after = clean HEAD):
  - poses (temp hooks, removed): p1 = `--debug-pos "-250,-505,382,-4,180"` (matches user shot 1:
    band was the 4692 riser), p2 = `"-620,-700,510,-10,80"` (matches shot 2: bright column = 4861),
    p3 = `"-560,-290,470,-2,204"` (shot-3 style: bright strip = 4842), p4 = `"-450,-505,478,-4,180"`
    (arch over steps control view, only 100 px changed).
  - screenshots: `/tmp/opencode/light2/before/p{1,2,3,4}_e1m2.png` + `_b.png`, `e1m1_spawn`,
    `e1m1_walk`, `e1m2_spawn`; `/tmp/opencode/light2/after/...` same names; diff heatmaps
    `/tmp/opencode/light2/diff_{p1,p2,p3,p4,e1m1_spawn,e1m1_walk,e1m2_spawn}.png`;
    `--no-ao` pair `/tmp/opencode/light2/noao_{before,after}/` + `diff_noao_e1m1_spawn.png`.
    after p1: the bright band is gone (step front is black like its neighbours), no new seams,
    arch/steps read coherently; p2: pillar side is black (GLQuake-accurate), lit arch + room
    unchanged; p4 control: unchanged. e1m1 spawn/walk and e1m2 spawn look unchanged apart from
    slightly smoother AO.
  - dlights on black faces: p1 pose + `--debug-dlight 100 --no-flashblend` lights the 4692 riser
    band (band region mean rgb (1.9,1.4,0) -> (30.6,27.7,0), dl_faces=139, glGetError 0).
  - live styles: e1m2 200 frames, no --freeze-styles: style_changes=21 rebuilds=3 style_faces=20
    style1 264<->288, glGetError 0 (black faces are not in any style's face set).
  - AO live toggle from `--no-ao` start: `--console-cmd "ao on"` -> `ao: baked (... cached 1 ms)`,
    ao summary cache=hit, glGetError 0.
  - clean build reproduces the hooked-binary captures byte-identically for e1m1 spawn / walk /
    e1m2 spawn (md5 equal), so the temp hooks changed nothing about rendering.
  - GPU sanity (DP-3 `--window-pos 3840,0`, RTX 4060, e1m2 300 frames walk+fire, no screenshot):
    `lightmaps: faces=5135 ... rebuilds=36 style_changes=26`, 121 fps vsync, glGetError 0.
  - gates: workspace `blood check` ok, `blood lint` 0 findings, `blood test --engine native`
    275/275, `(cd engine && blood build)` ok, `clang --target=x86_64-pc-windows-msvc
    -fsyntax-only -Wall -Wextra -Werror engine/gl_loader_win.c` clean (untouched, no new GL calls).
- WHAT IS STILL RAW DATA (not bugs): the arch front faces (wenter01 289-298) saturate at 255
  because id1's lightmap samples are 124..233 there (29/70 texels of face 291 clamp) — the
  reference formula does the same. Broad 16-unit lightmap gradients up close are smooth (GL_LINEAR)
  but low-frequency; close-up faces with 64x64 textures magnified (exit02_2) look soft — texture
  resolution, not lighting. Beyond-parity ideas NOT implemented: bicubic lightmap upsampling,
  gamma/brightness, higher-res lightmap bake.
- FRICTION: (1) `--debug-teleport` onto the exit trigger with bq_link_edict right after load or
  after a step fires touch functions while self is not set up -> `qc error in touch:
  VmError.AssignmentToWorld` and the doors never open; the pillar/steps shots don't need the
  doors open (black interior), so use `--debug-pos` only and move the player edict to the camera
  each tick so it never stands in the trigger. (2) The freefly "Trigger"/"EXIT" walls inside the
  arch are trigger brush submodels; use play mode for the user's views. (3) Camera pitch in
  freefly/`--debug-pos` is Quake (negative = up); a raycast helper must pass +pitch as "up" or it
  will identify the wrong step face (the first pass hit face 4694 and looked like a texture bug
  because the ray was 8 deg low). (4) When adding faces to `lightmaps`, any cache/count consumer
  that assumes every face has samples breaks (`ao_cache_decode`'s expected payload) — check
  face-count assumptions in tests and cache code. (5) e1m1/e1m2 `.ao` caches from older builds
  must be invalidated; AO_VERSION 2 does it, and the layout checksum change covers layout edits.
## Scars (blood 0.0.30, R23: HUD sbar.c completion — icons, powerup faces, drop text labels)

- FILES: `hud.blood` (all gfx.wad HUD pictures + pure selection helpers + tests), `play.blood`
  (`HudState` built from the snapshot and passed to `draw_hud`; `hud:` load line now
  `faces=15 armor=3 ammo=4 slot=10`; `count_nonzero3/4/15`; `--debug-powerups` comment only),
  `tint.blood` (`status_label_names`/`status_label_rgb`/`draw_status_labels` now GOD-only,
  test updated), `window.blood` (USAGE wording for `--debug-powerups`), `README.md` (front-end
  HUD paragraph, tests count 276, refreshed `docs/screenshots/hud.png` + `tint-biosuit.jpg`).
  `draw_hud` signature is now `draw_hud(hud: Hud, st: HudState, screen_w, screen_h, crosshair)`.
  `Hud` gained `face_tex: [u32; 15]`, `armor_tex: [u32; 3]`, `ammo_tex: [u32; 4]`,
  `slot_tex: [u32; 10]`; all are pushed by `hud_texture_ids` and freed at loop exit.
- LOADED PICTURES (all QPIC via the existing `hud_upload_qpic`, missing lump -> texture 0):
  faces (indices in `face_tex`): 0..4 `face1..5`, 5..9 `face_p1..5`, 10 `face_invis`,
  11 `face_invul1`, 12 `face_invul2`, 13 `face_inv2`, 14 `face_quad`; `sb_armor1..3`;
  `sb_shells`, `sb_nails`, `sb_rocket`, `sb_cells`; slot (`slot_tex`): 0 `sb_quad`,
  1 `sb_invuln`, 2 `sb_suit`, 3 `sb_invis`, 4 `sb_key1` (silver, greyish lump), 5 `sb_key2`
  (gold), 6..9 `sb_sigil1..4` (8x16, mission pack; present in id1 gfx.wad but never selected
  because id1 progs never set the rogue IT_SIGIL bits). id1 load counts: sbar ok, nums 10,
  anums 10, faces 15, armor 3, ammo 4, slot 10. `hud_qpic_dims(bytes)` is the pure header
  validator (`hud_qpic_header` test: short/zero/no-payload -> None, valid -> Some(w,h)).
- LAYOUT (native 320x24, scale = sw/320, bar_y = sh - 24*scale): armor icon (0,0) 24x24;
  armor digits x=24; face x=112; health digits x=136 (red <= 25); 16x16 slot x=208, y=4
  (8x16 sigils centred at x=212); ammo icon (224,0) 24x24; ammo digits x=248 (red <= 10).
  Constants `HUD_*_X` in hud.blood. Crosshair, sbar background and digits unchanged from R5.
- ITEM BITS (id1 `defs.qc`, QC float bitmask in `snapshot.items`; `solids` none):
  weapons 1 shotgun, 2 super shotgun, 4 nailgun, 8 super nailgun, 16 grenade launcher,
  32 rocket launcher, 64 lightning, 128 super lightning, 4096 axe. Armor class
  8192/16384/32768 (IT_ARMOR1/2/3 = green/yellow/red). Keys 131072 (IT_KEY1 silver) /
  262144 (IT_KEY2 gold). Powerups 524288 invis, 1048576 invuln, 2097152 suit, 4194304 quad.
  Superhealth 65536; ammo-type bits 256/512/1024/2048 exist in progs but are not needed
  (the ammo icon keys off the current weapon). Sigils (rogue) 8388608..67108864.
  e1m1 boot items 4353 = axe|shells|shotgun confirms the layout.
- SELECTION LOGIC (all pure, tested in `hud_icons` / `hud_faces`):
  - armor: `hud_armor_icon(items, armor)` -> Some(0|1|2) only when armor > 0 AND the matching
    IT_ARMOR* bit is set (highest class wins if several); armor digits still show for armor > 0
    without a class bit (console `give armor` extension sets armorvalue only, so digits with
    no icon is expected).
  - ammo: `hud_ammo_icon(weapon)` -> 0 shells (1,2), 1 nails (4,8), 2 rockets (16,32),
    3 cells (64,128); axe 4096 and unknown -> None (empty icon box, digits still drawn).
  - face: `hud_face_kind(health, flags, damage_flash, time)` / `hud_face_index` /
    `hud_face_pick`: health <= 0 -> `Dead` = `face_p5` (max pain face; gfx.wad has no
    separate dead lump); else invis+invuln -> `face_inv2`; invis -> `face_invis`; quad ->
    `face_quad`; invuln -> `face_invul1`/`face_invul2` alternating on `hud_invuln_blink(time)`
    = `(int)(time*10) & 1` (10 Hz on snapshot time, deterministic); else pain ->
    `face_p<health tier>` while `damage_flash > 0` (the cshift decays 150%/s so the pain face
    lasts the hurt flash; `--debug-flashes "damage=0.6"` holds it on for screenshots), else
    health tier `face1..5`. Powerups outrank pain. No idle look-around (WinQuake sbar.c has
    none and gfx.wad has no look frames). Priority invis > quad > invuln is our documented
    reconstruction (face_inv2 is the dedicated invis+invuln lump).
  - slot (single 16x16 at 208,4): active powerup icons take the slot over keys; one active
    holds it, several cycle at 2 Hz (`hud_slot_phase(time)` = `int(time*2)`) in
    V_CalcPowerupCshift priority order quad -> suit -> invis -> invuln; else key (gold
    IT_KEY2 beats silver IT_KEY1 when both held — only one 16px slot exists so both cannot
    show at once), else sigils (same 2 Hz cycle). Picked by `hud_slot_index(flags, items, time)`.
    All phases use snapshot time, so deterministic under `--fixed-dt` and frozen in menus/pause.
- LABELS DROPPED: `status_label_names` returns only `GOD` (engine cheat addition, no original
  icon). BIOSUIT/QUAD/INVULN/INVIS conchars text labels are gone; `draw_status_labels` is
  still called with `snapshot_powerups(snap)` (now effectively a GOD-only check). Powerup
  feedback: tint + sbar face/icon. `--debug-powerups "god,biosuit,quad,invuln,invis"` still
  forces the snapshot flags and drives tint + faces + icons + GOD.
- VERIFICATION (Xvfb :99, scratch cwds under `/tmp/opencode/bq_hud2_run`, all glGetError 0):
  - default e1m1 spawn 1024x768 + 1920x1080: shells icon + 100/25, face1, no armor icon,
    empty slot; hud load line ok.
  - `--debug-powerups "god,biosuit,quad,invuln,invis"`: only GOD text above bar; face_inv2;
    slot cycles quad (frame 60) -> suit (90) -> invis (120) -> invuln (150) with
    `--fixed-dt 16.6667` (snapshot time 2.10/2.60/3.10/3.60; 2 Hz phase 4/5/6/7 mod 4).
  - `--debug-flashes "damage=0.6"`: face_p1 at health 100; `give health 15` + damage ->
    face_p5; health 15 alone -> face5.
  - individual `--debug-powerups quad|invuln|invis|biosuit` show face_quad / face_invul1 vs
    face_invul2 (frame 80 vs 86) / face_invis / suit icon (normal face).
  - ammo icons via `--console-cmd`: `give 4,give nails 50,impulse 4` -> nails icon, 50;
    `give 7,give rockets 10,impulse 7` -> rocket icon, red 10; `give 8,give cells 30,impulse 8`
    -> cells icon, 30; `give 3,give shells 30,impulse 3` -> shells icon, 30; `impulse 1` ->
    axe, no icon, red 0.
  - armor class / keys / sigils were captured with a TEMPORARY `--debug-powerups` token
    extension (armor1/2/3 set IT_ARMOR* + armor 50/75/100; key1/key2 set IT_KEY*; sigil1 set
    IT_SIGIL1), removed before commit and verified by `hud_icons` tests instead:
    armor1 green/50, armor2 yellow/75, armor3 red/100, key1 blue-silver key, key2 gold key,
    both -> gold, sigil1 small rune centred in the slot, armor3+key1 together.
  - features intact: `--no-crosshair` differs only at the centre (sbar strip byte-identical);
    `--automap-at 30` still covers the HUD; `--say-test "HELLO HUD"` centerprint + sprint lines
    draw above the sbar; `--menu-at 30` pause menu over dimmed HUD; console `god` -> GOD label
    + god tint. Two identical `--fixed-dt 16.6667 --screenshot-at 80` runs byte-identical
    (`95eae1fa…`). Screenshots: `/tmp/opencode/bq_hud2_*.png` (default_1024, default_1080,
    powerups_all_*, damage, ammo_*, armor*, key1/key2/keys_both, sigil1, p_*, lowhealth,
    painlow, nocross, automap, saytest, pausemenu, godlabel; composites `bq_hud2_compare.png`,
    `bq_hud2_armor_states.png`, `bq_hud2_face_slot_states.png`, `bq_hud2_ammo.png`,
    `bq_hud2_features.png`).
  - gates: `blood check` ok, `blood lint` 0, `blood test --engine native` 276/276 (273 + 3 new
    tests: `hud_icons`, `hud_faces`, `hud_qpic_header`), `(cd engine && blood build)` ok;
    `gl_loader_win.c` untouched (no new GL entry points).
- CAVEATS: dead face = face_p5 is our choice (no dead lump in gfx.wad); pain window is the
  damage cshift lifetime rather than a separate timer; powerup face priority invis > quad >
  invuln and the slot's 2 Hz powerup cycling / gold-key precedence are documented conventions
  (WinQuake sbar.c source was not available to confirm the exact multi-item ordering).
  `README.md` tests count line may conflict with the lighting lane's R22 count (275 there;
  combined tree = 278).
