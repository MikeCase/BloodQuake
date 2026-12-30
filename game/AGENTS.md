This is a Blood package (`package.blood` + `.blood` files). Run `blood check`, `blood test`
and `blood lint` in `game/` or the workspace root after edits.

# bqgame — server boot, HostOps, entity spawn, physics, snapshot

Library package `bqgame` (no entry point), depends on `q1fs` (pilot) + `q1qc` (VM).
Wave 1: boot `progs.dat` + `maps/<map>.bsp` from an id1 dir or single PAK, SV_SpawnServer +
ED_LoadFromFile + connect/spawn, HostOps, snapshot. Wave 2: brush-entity collision, link/touch/
impact, SV_Physics/SV_ClientThink frame loop (`Game.step`), movers, monster step physics,
step-aware HostOps builtins. No GL, no networking, no save/load.

| File | What |
|---|---|
| `fields.blood` | `Fields` (77 entvars offsets), `G` (globals incl. `force_retouch`, `parm1..16`), `Funcs`, `FieldsError`, typed offset accessors, `bq_vec`/`bq_parse_f32` |
| `entity.blood` | tolerant edict/global accessors (`bq_ef`, `bq_esv`, ...), `bq_exec` (catch VmError -> log+faulted), `Server.submodel_for_modelindex`, `refresh_brush_entities`, `bq_sync_brush`/`bq_link_edict`/`bq_unlink_edict`, `bq_sv_move`, `bq_point_contents`, `bq_test_entity_position`, `bq_touch_links`, `bq_impact`, `bq_emit_sound`, `bq_anglemod` |
| `phys.blood` | `bq_movevars`, `bq_read_ps`/`bq_write_ps`, `bq_check_velocity`, `bq_add_gravity`, `bq_check_water`, `bq_check_water_transition`, `bq_check_stuck`, `bq_push_entity`, `bq_fly_move`, `bq_walk_move`, `bq_check_bottom`, `bq_drop_to_floor`, `bq_movestep`, `bq_step_direction`, `bq_changeyaw`, `bq_new_chase_dir`, `bq_close_enough`, `bq_movetogoal`, `bq_aim`, `bq_checkclient`, `bq_run_think`, `bq_physics_client`/`pusher`/`push_move`/`toss`/`step`/`noclip`, `bq_sv_physics`, `bq_apply_cmd`, `bq_client_think` |
| `frame.blood` | **`Game.step(mut g: Game, dt: f32, cmd: Cmd)`** — frozen engine entry point |
| `server.blood` | `Cvars`, `Stats`, `Server`, `impl q1qc.HostOps for Server`, `flush_models`/`flush_pending`, `Server.trace`/`pointcontents` inherent, `open_fs`/pack probing |
| `spawn.blood` | `Game`, `EntLexer`, ED_LoadFromFile/ParseEdict `load_entities`, `spawn_player`, `load_game`, `fill_snapshot`/`Game.fill_snapshot` |
| `snapshot.blood` | frozen contracts: `RenderEntity`, `ViewState`, `Cmd`, `Snapshot` (unchanged in Wave 2) |
| `boot_tests.blood` | cvars + lexer/parser; real e1m1 boot (dir + single-PAK + snapshot/trace) |
| `phys_tests.blood` | real e1m1 frames: walk, jump, fire, trigger/door walk, brush trace + drop |

Gates: `blood test` (138 pass in workspace), `blood check`, `blood lint` (0 findings).

## API in one screen

```blood
let game = load_game(id1_or_pak_path, "e1m1")?    // needs { std.sys.Fs, std.sys.Stdio }
let snap = Snapshot.empty()
game.fill_snapshot(mut snap)                       // initial view angles = spawn angles (0,90,0)
game.step(dt, cmd)                                 // no needs; clamp dt to 0.001..0.1; every frame
game.fill_snapshot(mut snap)                       // after step
```

`Game { pub vm, pub srv }` stays a pair of owned values; `Server` keeps the `fs`, `models`,
`phys`, cvars, precache tables, logs, stats and physics scratch (`nav_rand`, `check_edict`,
`check_lasttime`, `cmd_fixangle`). Boot uses `flush_pending` (needs Fs+Stdio) after each
execute; `Game.step` has **no** `needs` because everything runtime is pure state work.

`Cmd`: `forwardmove/sidemove/upmove` units/s; `buttons` bit 0 = attack -> `button0`, bit 1 =
jump -> `button2` (button1 untouched); nonzero `impulse` -> `v.impulse`; `view_angles`
(pitch, yaw, roll degrees, pitch negative up) -> `v.v_angle` each frame **unless** `fixangle`
is set: then `v_angle = v.angles` for that frame and fixangle is cleared (see deviations).
`spawn_player` copies PutClientInServer's `angles` into `v_angle` and clears `fixangle` so
the initial snapshot faces the spawn yaw and the engine can seed its camera from it.

## HostOps (all implemented; all take `mut v: Vm` where q1qc passes it)

| Callback | Behaviour |
|---|---|
| `print` | append stripped text to `log`, `stats.prints` |
| `cvar`/`cvar_set` | `Cvars` (unknown -> fx line / 0.0) |
| `precache` | MODEL: append to `model_precache`/`model_ids` + queue `pending_models` (flushed in boot); SOUND: `sound_precache` |
| `setmodel` | finds slot; writes mins/maxs/size from `models.info` (`SV_SetMinMaxSize`, rotate=false), links; if the model is still queued (same-execute precache) also queues `pending_setmodels` so `flush_pending` re-applies real bounds |
| `link_edict`/`unlink_edict` | `SV_LinkEdict(ed, false)` / brush-list removal |
| `trace` | point hull over world + `PhysWorld.brushes` (MOVE_NOMONSTERS iff nomonsters, passent = ent) -> `TraceResult` (ent 0 = world) |
| `pointcontents` | WinQuake `SV_PointContents`: world hull 0 only |
| `walkmove` | `PF_walkmove`: FL_ONGROUND/FLY/SWIM gate, `SV_movestep(..., relink=true)` |
| `droptofloor` | `PF_droptofloor`: 256 down with box (MOVE_NORMAL), writes origin/flags/groundentity + links, returns `DropResult` |
| `checkbottom` | `SV_CheckBottom` (world point contents corners + down traces MOVE_NOMONSTERS) |
| `aim` | `PF_aim`: straight 2048 trace; candidate loop `DAMAGE_AIM` + teamplay; sees only BSP hits (bbox gap) |
| `checkclient` | cycles client slot every 0.1s; returns edict 1 if alive else 0 (no PVS) |
| `movetogoal` | `SV_MoveToGoal` + `SV_StepDirection`/`SV_NewChaseDir`; OFS_RETURN write not mirrored (VM ignores ret) |
| `sound`/`ambientsound`/`particle`/`lightstyle`/`stuffcmd`/`localcmd`/`write_message`/`makestatic`/`changelevel`/`on_break` | fx line + counter; `changelevel` sets `pending_changelevel`; `makestatic` logs only |

## Frame order (WinQuake non-QUAKE2, `Game.step`)

1. clamp dt; `refresh_brush_entities`; `G.frametime = dt`.
2. `bq_apply_cmd`: fixangle/v_angle, button0/button2, impulse.
3. `SV_ClientThink`: DropPunchAngle; dead check; `angles[ROLL]=V_CalcRoll*4`, if not fixangle
   `angles[PITCH]=-va[PITCH]/3, [YAW]=va[YAW]`; FL_WATERJUMP -> SV_WaterJump; waterlevel>=2 ->
   SV_WaterMove (pilot `water_move`); else SV_AirMove (pilot `air_move`, last frame's ONGROUND).
4. `SV_Physics`: StartFrame (self=other=0, time=sv.time); for i in 0..num_edicts (re-read each
   iteration): free skip; force_retouch -> LinkEdict(i,true); client (1..maxclients) ->
   `SV_Physics_Client` (PlayerPreThink, CheckVelocity, WALK: RunThink/CheckWater/AddGravity
   unless FL_WATERJUMP/CheckStuck/WalkMove; TOSS|BOUNCE: Physics_Toss; FLY: RunThink+FlyMove;
   NOCLIP; then LinkEdict(true), PlayerPostThink); PUSH -> Physics_Pusher; NONE -> RunThink;
   NOCLIP; STEP -> Physics_Step (freefall FlyMove if not ONGROUND|FLY|SWIM, RunThink,
   CheckWaterTransition); TOSS/BOUNCE/FLY/FLYMISSILE -> Physics_Toss. force_retouch--.
   `srv.time += dt`; `vm.set_time(srv.time)`.
5. Every QC call goes through `bq_exec`: VmError -> `qc error in <tag>: <e>` in `log`,
   `srv.faulted = true`, `stats.qc_errors++`; frame continues.

Pusher: ltime/nextthink movetime; `SV_PushMove` moves brush, pushes overlapping non-PUSH/NONE/
NOCLIP edicts (temporarily removing pusher from the clip list), blocked -> restore check +
pusher + moved set, ltime -= movetime, `blocked` callback; think when thinktime <= ltime.
Touch: `SV_LinkEdict(...,true)` -> flat `SV_TouchLinks` over all live SOLID_TRIGGER edicts with
`touch` and overlapping abs bounds; `SV_Impact` runs e1.touch then e2.touch. All callbacks are
re-read/re-checked for freed edicts; flat lists instead of area nodes.

## Real e1m1 numbers (tests)

- Boot: 369 parsed / 336 spawned / 33 inhibited; edicts 163; models 100 / sounds 103; drops 1;
  unimplemented 0; fx 36 (22 lightstyle + 14 ambient); initial snapshot 78 entities, view
  origin (480,-352,111), angles (0,90,0).
- Walk 120 frames (dt 1/30, forward 200, yaw 90): (480,-352,89) -> (480,434.55,24.03),
  not stuck, snapshot 72 entities (6 items removed by touch pickups), `(0,90,0)` view.
- Jump: ground z 88.03125 -> max z 127.96875 (+39.94), airborne 16 frames, lands 88.03125,
  flags 4616 (FL_CLIENT|FL_ONGROUND|FL_JUMPRELEASED); jump itself is QC PlayerPreThink.
- Fire (5 idle + 30 attack): ammo 25 -> 23 (2 shotgun shots), weapon 1, weaponframe 0 -> 5,
  guncock sounds; qc_errors 0.
- Walk 300 frames: end (480,687.97,24.03); doors 14/15 (models *5/*6) open 94/92 units and
  auto-close (final origin restored); touches 436, impacts 2288, thinks 2393, pushers 9000,
  pushmoved 30, pushblocked 0, walkmove 23, movesteps 614, movetogoals 593, checkclients 2259,
  hp 100; dprint logs: 2x walkmonster in wall, 2x bonus item fell out of level.
- Brush trace: point trace through door 8 (abs 208,512,0..256,616,128 at y=516) hits ent 8,
  frac 0.1996; passent Some(8) -> ent 0, frac 1.0. Grounded monster (10 frames): 17/18
  monster_army FL_ONGROUND (one is placed in wall per QC), flags 544, checkbottom true.
  Test box 40 above player: air checkbottom false, droptofloor hit at z 88.03125 (= player),
  ground 0 (world), checkbottom true.

## Deviations / known gaps

- **No SOLID_BBOX/SOLID_SLIDEBOX clipping.** `q1fs.sv_move` clips world + `PhysWorld.brushes`
  (SOLID_BSP `*N` only); pilot has no arbitrary box-hull trace. Consequences: player and
  monsters pass through each other, `traceline`/weapons only hit world/brush (hitscan cannot
  damage monsters or the player), `aim` approximates targets with a clear-line-to-center test
  instead of a bbox hit. Triggers/items still touch via flat abs boxes.
- **Modelindex convention** (from Wave 1): `model_precache`/`model_ids` are 0-based parallel to
  `vm.precache_models` (slot 0 = world map); `model_for_modelindex` maps it.
- **fixangle**: WinQuake stores cmd angles into v_angle every frame and uses fixangle only to
  freeze edict.angles. Our snapshot reads v_angle+punchangle, so `bq_apply_cmd` snaps v_angle
  to edict.angles on a fixangle frame and clears it; spawn_player consumes PutClientInServer's
  fixangle by copying angles -> v_angle.
- **CheckWaterTransition** in air writes `waterlevel = contents` (WinQuake quirk mirrored).
- **makestatic** only logs (no static record in the snapshot; e1m1 has no static-producing
  entities). **changelevel** only records `pending_changelevel` (no reload).
- **checkclient** omits the PVS check (no PVS in pilot). **movetogoal** does not write the C
  OFS_RETURN 0 on its early exit (VM builtin ignores the return word).
- **Not exercised by tests**: swimming/WaterMove, waterjump, push-blocked callback path,
  force_retouch, non-player TOSS/BOUNCE (grenades/corpses) beyond items' PlaceItem, fly
  movetype, `aim` returns, `checkclient` visibility.
- **Two e1m1 items fail PlaceItem droptofloor** ("Bonus item fell out of level at"): their
  `maps/b_*.bsp` models are ModelStore kind-0 placeholders with ±16 bounds (pilot has no
  standalone BSP loader); the box bottom starts inside the floor (allsolid). World point trace
  hits the floor at both spots, so it is placeholder-bounds, not physics.
- **One e1m1 monster_army is placed in wall** per QC's own `walkmonster in wall at` dprint;
  the other 17 ground correctly.
- `Cvars` keeps its Wave 1 14 fields (Copy <= 64 B). `sv_maxvelocity` (2000), `edgefriction`
  (2), `sv_aim` (0.93), `cl_rollangle` (2), `cl_rollspeed` (200) are constants in
  `bq_movevars`/`bq_aim`, not cvars in the table; QC `cvar("sv_maxvelocity")` would log
  unknown and return 0.0.

## Scars (blood 0.0.23)

- **`move` is a keyword** (`use r#move`); `mv` is the local name of choice. Watch `move pack`
  and `let mut` refusals (locals are mutable by default).
- HostOps methods with the `mut v: Vm` handle can call `vm.execute(mut h, ...)` re-entrantly
  (q1qc saves/restores frames, self/other); our callbacks do it from `bq_exec`. Helpers that
  take `(mut vm: Vm, mut srv: Server)` are calleable from both host callbacks and frame code;
  write `mut` at call sites (`bq_apply_cmd(mut g.vm, mut g.srv, cmd)`).
- `v.execute(...)` restores self/other but NOT the `time` global; every callback site sets
  `G.time = sv.time` (or the thinktime) explicitly, and `bq_sv_physics` ends with
  `vm.set_time(srv.time)` so `vm.time` (ED_Alloc reuse/freetime) tracks sv.time.
- `q1fs.sv_move` reports a world hit as `ent == 0`; "did it hit" is `fraction < 1 ||
  startsolid`, not `ent != 0` (world is a valid impact target, e.g. missiles hitting floor).
- In `bq_fly_move`/`bq_walk_move` edict fields are read/written directly (not through a
  PlayerState copy) because touch/impact callbacks can run mid-move and must see current
  origin/velocity; pilot's `air_move`/`water_move`/`check_stuck`/`check_water` are pure and
  still reused via `bq_read_ps`.
- `bq_sync_brush` temporary removal: while testing a pushed entity the pusher's solid is set
  SOLID_NOT and it must leave `PhysWorld.brushes` (pilot clips every list entry regardless of
  solid), then be re-added at its moved origin. `refresh_brush_entities` also runs once per
  frame as a safety net.
- `bq_link_edict` applies the FL_ITEM ±15 x/y expansion and the 1-unit pad; trigger overlap
  relies on those boxes, and item pickup range comes from them.
- Blood: `for ... else { false }` for searched loops (lint manual_for_else); annotate numeric
  locals when `+=`/`|=` would leave the type open; `"${f32}"` for fx lines; `??` needs a
  fallback; `Vec.truncate(n)` trims; `s[a..b].clone()` owns a slice.
- `phys_tests` helpers must stay out of `boot_tests` names (`t_bq_*` only, `bq_` free fns).
  `phys_tests` loads e1m1 five times (~2 s total).
- Other lanes editing `pilot/`/`engine/`/`qc/` can transiently break whole-workspace check;
  scoped `blood check`, `blood test -k "bq " game/boot_tests.blood game/phys_tests.blood`,
  `blood lint` still work.
