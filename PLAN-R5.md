# R5 plan — minimal playable Quake 1 (single-player, e1m1)

Based on @oracle's architecture pass over the landed code (q1fs, engine R3) and the WinQuake source.
Goal: walk around e1m1, pick up items, open doors, use weapons, monsters live. No networking, no
save/load, no HUD (stdout log instead), no prediction/interpolation/dlights, variable dt ≤ 0.1.

## Packages

| Package | Role | Owns |
|---|---|---|
| `pilot/` (`q1fs`) | Data + pure geometry, no VM, no GL | BSP (incl. nodes/leafs/clipnodes/submodels), WAD/MDL/SPR, PAK/FS, palette, world batches, hull trace / collision primitives, player move primitives, `ModelStore` |
| `qc/` (`q1qc`) | QuakeC VM only, no Quake semantics | `progs.dat` tables, edict/global word arenas, interpreter (`enter` / `resume` yield on builtin), temp string |
| `game/` (`bqgame`) | Server + builtins, no GL | `Server` (vm + server state), entity spawn, builtin dispatch, `SV_Move`/link/touch, physics (`SV_Physics`, client think, walk/fly/push/toss), frame step, snapshot |
| `engine/` (`bqengine`) | SDL + GL + input | window/loop, world/entity/viewmodel draw, `--play` |

Dependency rule: `game` holds `Vm` + `Server` side by side so builtin→QC callbacks (`spawn`, `touch`,
`use`, `think`, `blocked`, `PlayerPreThink/PostThink`) can recurse; `pilot` stays VM-free.

## Contracts

- **C1 `q1qc.Vm`**: `Progs` as landed; `Vm.new(progs)`; `enter(func) -> bool`; `resume() -> Step {
  Done | Builtin { id } | Fault }`; `fault_msg()`, `clear_fault()`; `g_f32/g_i32/set_g_*`, `g_vec3/
  set_g_vec3` by word offset; `e_*`/`set_e_*` by `(edict, ofs)`; `string_of(t) -> str`,
  `string_eq(a,b)`, `intern_str(s) -> u32`, single fixed temp slot; `edict_of_word`/`word_of_edict`;
  `OFS_RETURN`, `OFS_PARM0..7`, `MAX_EDICTS = 600`.
  - Words are `u32`; f32 via `f32.from_bits/to_bits`; `EDICT_TO_PROG(e) = e * stride`.
  - `globals` starts as the `progs.globals` image (constants included, not zeroed).
  - `frames` stack + `localstack`; `MAX_STACK_DEPTH 32`, runaway 100000.
  - Fault instead of `longjmp`: unwind, log once, skip QC until next frame.
- **C2 snapshot (`game/snapshot.blood`)**: `RenderEntity { model: u32, origin, angles, frame, skin,
  effects }`; `ViewState { origin, angles }`; `Snapshot { entities, view, viewmodel: Option<RenderEntity>,
  time, health, currentammo, weapon }`.
- **C3 `q1fs.ModelStore`**: `ModelId = u32` (0 none), `ModelHandle { None | Brush{submodel} | Alias{index}
  | Sprite{index} }`, `ModelInfo { kind, mins, maxs, radius, flags, numframes, synctype }`,
  `new`, `load_brush_world(bsp) -> (world_id, submodel_ids)`, `load_named(fs, name) -> ModelId`,
  `info`, `handle`, `alias`, `sprite`, `version()`. Load files via `Fs.open_file` + `Bytes.from_vec`,
  NOT `load_mdl_file`/`load_spr_file` (those allocate from the 4 MB hunk forever).
- **C4 collision / phys primitives**: `HullRef`, `box_hull`, `hull_point_contents`, `trace_hull`
  (depth guard 64 on the recursive hull check), `point_contents`; `SV_HullForEntity` offset convention
  `clip_mins − mins + origin`; player move constants from `sv_user.c` (gravity 800, friction 4,
  stopspeed 100, accelerate 10, airaccelerate 10, maxspeed 320, stepsize 18, eye height 22).
- **C5 builtin table**: WinQuake `pr_builtin[]` order, 79 ids (0–78). Holes (0, 5, 33, 39, 42, 50,
  60–66, 71) are `Fixme` — log + fault. 60–66 are `#ifdef QUAKE2` only; not math.
- **C6 `bqgame.Server`**: `load(fs, target, map, mut models)`, `run_frame(mut srv, mut models, dt, cmd)`,
  `fill_snapshot(srv, mut out)`, `Cmd { forwardmove, sidemove, upmove, buttons: u8, impulse: u8,
  view_angles: [f32;3] }`, `Server.state`, `Server.faulted`.

## Per-frame order (must match WinQuake)

1. `apply_cmd`: `fixangle`/`v_angle`, buttons (`bits&1 → button0`, `(bits&2)>>1 → button2` — jump is
   button2), impulse.
2. `SV_ClientThink` (uses last frame's `FL_ONGROUND`): angles from `v_angle + punchangle`,
   `DropPunchAngle`, waterjump, WaterMove or AirMove.
3. `G.frametime = dt; G.time = srv.time`; `SV_Physics`: `StartFrame`, per-edict client →
   `PlayerPreThink`, `CheckVelocity`, `RunThink`, movement by movetype, `LinkEdict` → `TouchLinks`
   → `touch` QC, `PlayerPostThink`; others by movetype; `srv.time += dt`.
4. `fill_snapshot`: entities 1..num_edicts with `modelindex != 0` (skip player), view from player
   origin + view_ofs + punchangle, viewmodel from `weaponmodel`/`weaponframe`.

## Cuts (do not transliterate)

`cl_parse.c`, `cl_main.c` net state machine, `cl_demo.c`, `cl_tent.c`, `net_*`, `MSG_*`/`SZ_*`,
signon/reliable, `screen.c`/`gl_screen.c`, `sbar.c`, `gl_draw.c` text, `menu.c`, `console.c`,
`keys.c`, `cmd.c`/`cvar.c` (→ `Cvars` struct), `host_cmd.c` connect sequence only, save/load, demos,
sound/CD (fx queue, log), `view.c` bob/roll (0), `SV_PushRotate`, `SV_Physics_Follow`, QUAKE2 blocks.
No area-node tree / PVS: linear `solid_list` / `trigger_list` scans. No snapshot compression; one
client (player edict 1, world 0).

## Waves

- **Wave 0 (done here):** this plan + `game/` member; contracts frozen after in-flight lanes report.
- **Wave 1:** collision + ModelStore (`pilot/`), VM + server boot/spawn (`game/`), render from
  snapshot (`engine/`).
- **Wave 2:** `SV_Move`/link/touch + physics/client think (`game/`), full builtins (`game/`),
  frame loop + input + `--play` (`game/` + `engine/`).
- **Wave 3:** monster movement (`sv_move`), automated e1m1 acceptance, polish (HUD/sound/interp).

## Top risks

1. VM/server boundary in `qc` instead of yield + game driver → rework. Keep C1.
2. Temp string / `string_t` mishandling → single fixed temp slot, return `""` for bad offsets.
3. QC fault kills session → `Step.Fault`, unwind, log once.
4. Hunk exhaustion via per-entity model loads → `ModelStore` uses `open_file`.
5. Movement-order drift (ClientThink vs StartFrame, jump button, pitch sign) → golden tests.
6. Brush submodel + hull offset math → one shared `entity_matrix`/offset helper for render + collision.
7. Callbacks mid-move (touch/blocked re-enter QC, QC removes mover) → re-read indices after every
   `exec`; never hold a view across a QC call.
8. `needs`/shared-namespace friction → per-file helper prefixes, unique test names.

## Sizing

Effective slice ≈ 5,700 C lines after cuts (`pr_exec`, `pr_cmds`, `pr_edict`, `world.c`, `sv_phys`,
`sv_user`, `sv_move`, `sv_main` minus net), ~6,300–7,500 new Blood lines + tests.
