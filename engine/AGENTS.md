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
