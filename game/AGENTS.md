This is a Blood package (`package.blood` + `.blood` files). Run `blood check`, `blood test`
and `blood lint` in `game/` or the workspace root after edits.

# bqgame — server boot, HostOps, entity spawn, physics, snapshot

Library package `bqgame` (no entry point), depends on `q1fs` (pilot) + `q1qc` (VM).
Wave 1: boot `progs.dat` + `maps/<map>.bsp` from an id1 dir or single PAK, SV_SpawnServer +
ED_LoadFromFile + connect/spawn, HostOps, snapshot. Wave 2: link/touch/impact, SV_Physics /
SV_ClientThink frame loop (`Game.step`), movers, monster step physics, step-aware HostOps.
Wave 3: entity-vs-entity box clipping (SV_HullForBox / SV_ClipToLinks in pilot) so hitscan,
monster attacks, sight/aim checks and solid blocking involve monsters/player/crates/rockets.

| File | What |
|---|---|
| `fields.blood` | `Fields` (77 entvars offsets), `G` (globals incl. `force_retouch`, `parm1..16`), `Funcs`, `FieldsError`, typed offset accessors, `bq_vec`/`bq_parse_f32` |
| `entity.blood` | tolerant edict/global accessors, `bq_exec` (catch VmError), `refresh_brush_entities` (rebuilds brushes + entity boxes), `bq_sync_brush`/`bq_sync_box`, `bq_link_edict`/`bq_unlink_edict`, `bq_sv_move` (= `q1fs.sv_move_with_boxes` over world + brushes + `Server.entity_boxes`), `bq_point_contents`, `bq_test_entity_position`, `bq_touch_links`, `bq_impact`, `bq_emit_sound`, `bq_anglemod` |
| `phys.blood` | `bq_movevars`, PlayerState read/write, velocity/water/stuck checks, `bq_push_entity`, `bq_fly_move`, `bq_walk_move`, CheckBottom/DropToFloor, `bq_movestep`/`bq_step_direction`/`bq_changeyaw`/`bq_new_chase_dir`/`bq_movetogoal`, `bq_aim` (exact PF_aim now that boxes are hit), `bq_checkclient`, `bq_run_think`, `bq_physics_*`, `bq_sv_physics`, `bq_apply_cmd`, `bq_client_think` |
| `frame.blood` | **`Game.step(mut g: Game, dt: f32, cmd: Cmd)`** — frozen engine entry point |
| `server.blood` | `Cvars`, `Stats`, `Server` (+ `entity_boxes`), `impl q1qc.HostOps for Server`, `flush_models`/`flush_pending`, `Server.trace`/`pointcontents`, `open_fs`/pack probing |
| `spawn.blood` | `Game`, `EntLexer`, ED_LoadFromFile/ParseEdict `load_entities`, `spawn_player`, `load_game`, `fill_snapshot`/`Game.fill_snapshot` |
| `snapshot.blood` | frozen contracts: `RenderEntity`, `ViewState`, `Cmd`, `Snapshot` (unchanged) |
| `boot_tests.blood` | cvars + lexer/parser; real e1m1 boot (dir + single-PAK + snapshot/trace) |
| `phys_tests.blood` | real e1m1: walk, jump, fire, trigger/door walk, brush trace + drop, hitscan-vs-monster, monster-hurts-player, traceline boxes, solid monster blocking |
| `pilot/phys.blood` (additive) | `EntityBox`, `trace_box` (SV_HullForBox 6-plane hull + DIST_EPSILON), `clip_move_to_box`, `sv_move_with_boxes(world, boxes, ...)`; `sv_move` is now `sv_move_with_boxes` with an empty box list |
| `pilot/phys_box_tests.blood` (new) | trace_box faces/edges/corners/startsolid/expansion; sv_move_with_boxes nearest/passent/NOMONSTERS/MISSILE/owner/size filters |

Gates: `blood test` (game + pilot suites pass; engine lane's own `viewmodel_attach` test was
mid-edit and failed transiently, unrelated), `blood check`, `blood lint` (0 findings).

## API in one screen

```blood
let game = load_game(id1_or_pak_path, "e1m1")?    // needs { std.sys.Fs, std.sys.Stdio }
let snap = Snapshot.empty()
game.fill_snapshot(mut snap)                       // initial view angles = spawn angles (0,90,0)
game.step(dt, cmd)                                 // no needs; clamp dt to 0.001..0.1; every frame
game.fill_snapshot(mut snap)                       // after step
```

`Game { pub vm, pub srv }`; `Server` owns `fs`, `models`, `phys`, `entity_boxes` (Vec<q1fs.
EntityBox>), cvars, precache tables, logs, stats and physics scratch. Boot flushes pending
models; `Game.step` needs nothing.

`Cmd`: forward/side/up units/s; buttons bit0=attack→`button0`, bit1=jump→`button2`; nonzero
impulse→`v.impulse`; view_angles→`v_angle` unless `fixangle` (snaps to `edict.angles` and
clears). `spawn_player` copies PutClientInServer angles into `v_angle` and clears fixangle.

## HostOps (all implemented; `mut v: Vm` where q1qc passes it)

| Callback | Behaviour |
|---|---|
| `print` | append stripped text to `log`, `stats.prints` |
| `cvar`/`cvar_set` | `Cvars` (unknown -> fx / 0.0) |
| `precache` | MODEL: `model_precache`/`model_ids` + queue `pending_models`; SOUND: `sound_precache` |
| `setmodel` | bounds from `models.info` (`SV_SetMinMaxSize`), links; queues `pending_setmodels` only while the model is still pending load |
| `link_edict`/`unlink_edict` | `SV_LinkEdict(ed,false)` / brush + box removal |
| `trace` | PF_traceline body: point hull, `nomonsters`→MOVE_NOMONSTERS, passent=`Some(ent)`; world + brushes + entity boxes; `TraceResult` (ent 0 = world) |
| `pointcontents` | WinQuake world-hull-only `SV_PointContents` |
| `walkmove` | `PF_walkmove`: flag gate + `SV_movestep(..., relink=true)` (now blocked by solid entities) |
| `droptofloor` | 256 down with the edict box (MOVE_NORMAL, boxes clip), writes origin/flags/ground + links |
| `checkbottom` | `SV_CheckBottom` (world contents corners + MOVE_NOMONSTERS traces, boxes skipped like C) |
| `aim` | exact `PF_aim`: 2048 trace (`tr.ent` can now be a monster); candidates `takedamage==DAMAGE_AIM` + teamplay; trace-to-center `tr.ent == check` |
| `checkclient` | cycles client slot every 0.1s; edict 1 if alive else 0 (no PVS) |
| `movetogoal` | `SV_MoveToGoal` + StepDirection/NewChaseDir (C OFS_RETURN not mirrored; VM ignores ret) |
| `sound`/`ambientsound`/`particle`/`lightstyle`/`stuffcmd`/`localcmd`/`write_message`/`makestatic`/`changelevel`/`on_break` | fx line + counter; `changelevel` sets `pending_changelevel`; `makestatic` logs only |

## Collision / entity boxes (Wave 3)

- `EntityBox { id, solid, flags, owner, origin, mins, maxs }` (local v.mins/maxs + origin).
  `bq_sync_box` maintains `Server.entity_boxes` for `solid == SOLID_BBOX || SOLID_SLIDEBOX`
  (SOLID_NOT/SOLID_TRIGGER/SOLID_BSP are excluded; BSP entities are `PhysWorld.brushes`);
  updated on every `bq_link_edict`/`bq_unlink_edict` and rebuilt from live edicts by
  `refresh_brush_entities` at frame start and after load.
- `q1fs.trace_box(start, mins, maxs, end, box_mins, box_maxs)` = SV_ClipMoveToEntity's non-BSP
  branch: `hullmins = box_mins - maxs`, `hullmaxs = box_maxs - mins`, 6-plane SV_HullForBox
  clipnode walk with C's DIST_EPSILON, allsolid/startsolid/inopen/inwater, backup loop, plane
  normal axis ±1 and plane_dist in the box's local coords. `clip_move_to_box` subtracts/adds
  the entity origin (endpos + origin only when fraction != 1) and sets `ent = box.id` when
  `fraction < 1 || startsolid`.
- `q1fs.sv_move_with_boxes` = world first (allsolid returns before links), then brushes, then
  boxes, merging via SV_ClipToLinks' rule (allsolid||startsolid||fraction<cur). Boxes:
  skip SOLID_NOT/TRIGGER/BSP; skip passent id; sized passent (size[0]=maxs.x-mins.x from its
  box; world=0) skips zero-size boxes ("points never interact"); skip `b.owner == passent` and
  `passent.owner == b.id`; **MOVE_NOMONSTERS skips all boxes** (PF_traceline's nomonsters);
  **MOVE_MISSILE** uses ±15 trace box for FL_MONSTER boxes only; passent None == C NULL
  passedict (no skip/owner/size rules); passent world (`Some(0)`) reproduces the C quirk that
  owner-0 boxes are skipped (PROG_TO_EDICT(0) == world == passedict).
- C references matched: world.c:99-118/121-167 SV_HullForBox/SV_HullForEntity, world.c:
  722-790 SV_ClipMoveToEntity, world.c:814-885 SV_ClipToLinks (solid 825, NOMONSTERS 832,
  points 844, owner 851-854, FL_MONSTER ±15 857), world.c:923-960 SV_Move; PF_traceline
  pr_cmds.c:609-634 (`SV_Move(v1, zero, zero, v2, nomonsters, ent)`; writes trace_* globals,
  trace_ent = world if 0); SV_PushEntity sv_phys.c:408-429 (MOVETYPE_FLYMISSILE→MOVE_MISSILE,
  NOT/TRIGGER→MOVE_NOMONSTERS); SV_CheckBottom/UserFriction/movestep use MOVE_NOMONSTERS or
  MOVE_NORMAL as in the C.

## Frame order (WinQuake non-QUAKE2, `Game.step`)

1. clamp dt; `refresh_brush_entities` (brushes + boxes); `G.frametime = dt`.
2. `bq_apply_cmd` (fixangle/v_angle, buttons, impulse).
3. `SV_ClientThink`: DropPunchAngle; dead check; roll/pitch/yaw angles; waterjump; water/air move.
4. `SV_Physics`: StartFrame; per edict (re-read num_edicts): force_retouch link; client ->
   PlayerPreThink, CheckVelocity, RunThink/CheckWater/AddGravity/CheckStuck/WalkMove (WALK),
   Toss, FlyMove, Noclip, LinkEdict(true), PlayerPostThink; PUSH -> Pusher/PushMove (pushes
   solids incl. boxes, blocked restores); NONE -> RunThink; STEP -> freefall FlyMove +
   RunThink + CheckWaterTransition; TOSS/BOUNCE/FLY/FLYMISSILE -> Toss. force_retouch--;
   `srv.time += dt`; `vm.set_time(srv.time)`.
5. Every QC call through `bq_exec` (VmError -> log + `faulted` + qc_errors; frame continues).

## Real e1m1 numbers

- Boot: 369 parsed / 336 spawned / 33 inhibited; edicts 163; models 100 / sounds 103; drops 1;
  unimplemented 0; fx 36; snapshot 78, view (480,-352,111) (0,90,0).
- Walk 120 frames: (480,-352,89)->(480,434.55,24.03), not stuck, snapshot 72 (touch pickups).
- Jump: 88.03125 -> max 127.96875, airborne 16, lands 88.03125, flags 4616.
- Fire (30 attack): ammo 25->23, weapon 1, weaponframe 0->5, 6 sounds, qc_errors 0.
- Walk 300 frames: end (480,687.97,24.03); doors 14/15 (*5/*6) open 94/92 then auto-close;
  touches 432, impacts 2287, thinks 2393, pushers 9000, pushmoved 30, walkmove 23,
  movesteps 515, movetogoals 593, checkclients 2259, hp 100; logs +27 (3x walkmonster in
  wall, bonus items fell out): 16/18 monster_army grounded after 10 idle frames (boxes
  change spawn settling vs 17/18 before boxes).
- Brush trace: door 8 hit ent 8 frac 0.1996; passent skip 1.0. Drop box 40 above floor beside
  player: air checkbottom false, droptofloor lands z 88.03125 = player z, ground 0, bottom true.
- **Hitscan vs monster** (player 104 in front of grounded monster 88, 45 frames attack):
  monster hp 30 -> -18; first hit frame 1; ammo 25 -> 22 (3 shotgun shots); qc_errors 0.
- **Monster hurts player** (128 in front of monster 88, idle 240 frames): player hp 100 ->
  min 36, first hurt frame 48 (~1.6 s); qc_errors 0.
- **Traceline vs monster**: trace eye->monster origin: ent=88, frac 0.8459, end (16.03,576,
  27.42), normal (1,0,0). passent=monster from a point outside the player box: ent 0 frac 1;
  passent=monster straight from the eye hits the player's own box (ent 1) — use passent=self
  like QC does. nomonsters: ent 0 frac 1 (boxes skipped).
- **Solid blocking**: player starts 96 from frozen monster, holds forward 60 frames; ends
  32.03125 away (16+16+DIST_EPSILON), min distance 32.03125, never crosses to the far side.
- Pilot box tests: 8 tests cover all six faces, min/max edge asymmetry, diagonal corner,
  misses, startsolid both/inside-out, zero length, Minkowski expansion (`PLAYER_MINS/MAXS`
  floor hit z 24+eps), two-box nearest, passent, NOMONSTERS (boxes skipped, brushes still
  clip), MISSILE monster ±15 vs non-monster/point, owner and point-size filters.

## Deviations / known gaps

- **EntityBox fields are a snapshot** (solid/flags/owner/origin/mins/maxs) refreshed on
  link/unlink and each frame. C's SV_ClipToLinks reads the live edict fields, so a QC
  assignment like `self.solid = SOLID_NOT` takes effect next frame here (until refresh) unless
  a link follows. No area-node broadphase or SV_MoveBounds cull (flat scans).
- `fixangle`: our `apply_cmd` snaps `v_angle = edict.angles` on a fixangle frame and clears it
  (snapshot reads v_angle+punchangle; C only freezes edict.angles). spawn consumes
  PutClientInServer's fixangle.
- `PF_traceline`'s `nomonsters` arg arrives as a bool from q1qc (0/1); a mod passing 2 would
  be MOVE_MISSILE in C but MOVE_NOMONSTERS here. Retail QC uses FALSE/TRUE only.
- `trace_plane_dist` in entity-box hits stays in the entity's local hull coordinates (C does
  not add the entity origin to plane.dist); world/brush hits are world coordinates.
- Point-size boxes: a point trace (mins=maxs=0) misses a zero-size box; a finite trace box
  hits it (hull expansion). C's "points never interact" filter still skips zero-size touches
  for sized passents.
- `pointcontents` stays world-hull only (WinQuake); no brush/box contents sampling.
- `makestatic` logs only; `changelevel` records `pending_changelevel` only; `checkclient`
  omits PVS; `movetogoal` ignores the C OFS_RETURN write.
- Not exercised end-to-end: MOVE_MISSILE in-game rockets/grenades (unit tested only),
  explosions/T_RadiusDamage (uses `CanDamage` with nomonsters, i.e. world/BSP sight like C,
  then findradius + T_Damage, which now works through boxes), monster-vs-monster pushing
  during door push moves, WaterMove/waterjump, force_retouch.
- e1m1 physics logs QC dprints: `walkmonster in wall at` for monsters placed in/at walls
  (at least one monster_army), and `Bonus item fell out of level at` for an item whose
  PlaceItem droptofloor misses (item model box/placement; a world point trace hits floor
  there). Neither faults the server.
- Collision/broadphase is flat scans (no area nodes/SV_MoveBounds); ~45 boxes/frame is fine.
- Cvars keep 14 fields; sv_maxvelocity/edgefriction/sv_aim/cl_roll* are constants in
  `bq_movevars`/`bq_aim`.

## Scars (blood 0.0.23)

- `move` is a keyword (`mv` local name); no `let mut`; annotate numeric locals before `+=`/`|=`.
- HostOps with `mut v: Vm` can call `vm.execute(mut h, ...)` re-entrantly; helpers taking
  `(mut vm: Vm, mut srv: Server)` work from callbacks and frame code; write `mut` at calls.
- `vm.execute` restores self/other but not global `time`: set it at callback sites, and
  `bq_sv_physics` ends with `vm.set_time(srv.time)`.
- q1fs world hits are `ent == 0`; "hit" is `fraction < 1 || startsolid`.
- Box hull quirks (C-mirrored): SV_HullForBox orients +axis planes at max on even nodes and
  min on odd; grazing a *min* edge counts solid while a *max* edge grazes empty. plane_dist
  is local ±hull extent (negated for -axis normals). Startsolid keeps fraction 1 and records
  no plane; inside->outside clears allsolid/inopen but stays startsolid.
- `sv_move_with_boxes` passent world (0) skips owner-0 boxes (C owner filter against world);
  passent None has no filters. Missile ±15 applies only to FL_MONSTER boxes; world/brushes
  always use the real trace box.
- `bq_link_edict` also removes a non-SOLID_BSP edict from the brush list and vice versa via
  `bq_sync_brush`/`bq_sync_box`; temporary pusher SOLID_NOT toggle must call `bq_sync_brush`
  to leave/return the clip list (pilot clips every brush entry regardless of solid).
- `for ... else { false }` for searched loops (lint); `Vec.truncate(n)` trims; `??` needs a
  fallback; `"${f32}"` formats; `t_bq_*` test helpers, keep names unique in package.
- Scoped checks while other lanes edit engine/pilot: `blood test -k "bq " game/...`,
  `blood test pilot/phys_tests.blood pilot/phys_box_tests.blood`, `blood lint`.
