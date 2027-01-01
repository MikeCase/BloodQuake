This is a Blood package (`package.blood` + `.blood` files). Run `blood check`, `blood test`
and `blood lint` in `game/` or the workspace root after edits.

# bqgame — server boot, HostOps, entity spawn, physics, snapshot

Library package `bqgame` (no entry point), depends on `q1fs` + `q1qc` (VM).
Wave 1: boot `progs.dat` + `maps/<map>.bsp` from an id1 dir or single PAK, SV_SpawnServer +
ED_LoadFromFile + connect/spawn, HostOps, snapshot. Wave 2: link/touch/impact, SV_Physics /
SV_ClientThink frame loop (`Game.step`), movers, monster step physics, step-aware HostOps.
Wave 3: entity-vs-entity box clipping (SV_HullForBox / SV_ClipToLinks in pilot) so hitscan,
monster attacks, sight/aim checks and solid blocking involve monsters/player/crates/rockets.
Wave 4: engine support — SoundEvent queue + raw WAV sound_data, snapshot HUD fields, palette
-> kind-4 BspModel pickups, load_game_skill, normalized changelevel + take helper.
Wave 5: temp-entity decode from Write* (TempEnt/TempEffect), PF_particle events (Particle),
snapshot speed/onground, VM state save/restore (q1qc.VmState) + Game.save_bytes /
load_game_saved.
Wave 6: engine console gameplay commands (`Game.console_command`): god/notarget/noclip/kill/
give/impulse (WinQuake host_cmd.c).
Wave 7: engine view support — `Server.lightstyles` (64 style strings from `HostOps.lightstyle`)
and `Snapshot.velocity` (player velocity vector for V_CalcRoll).
Wave 8: player status indicators on Snapshot (`godmode`, `biosuit`, `quad`, `invuln`, `invis`)
for engine screen tints; four powerup timer fields added to `Fields`.
Wave 9: `ScreenMessage` queue (`Server.messages` from `HostOps.print`: bprint/sprint/
centerprint text for the HUD) and changelevel parms (`Game.changelevel_parms` +
`load_game_skill_parms`: SV_SaveSpawnparms -> SV_SpawnServer -> Host_Spawn_f so inventory
carries across maps).
Wave 10: screen-flash signals on Snapshot (`damage_flash`, `bonus_flash`, C client
cshifts damage/bonus percent / 255, mirrored server-side from dmg_take/dmg_save and
stuffcmd("bf")) plus `waterlevel`/`watertype` for the engine's contents tint.
Wave 11: `Snapshot.view_effects` (player edict `effects` bits: EF_MUZZLEFLASH etc.) for
the engine's dlights.
Wave 12: `RenderEntity.id` (edict number) so the engine can key per-entity interpolation /
animation state across snapshots instead of by Vec position.
Wave 13: `bq_cleanup_ents` (SV_CleanupEnts mirror) clears EF_MUZZLEFLASH from every edict
at the start of `Game.step`, so muzzle flashes pulse for one frame instead of latching.

| File | What |
|---|---|
| `fields.blood` | `Fields` (81 entvars offsets incl. the 4 powerup timers), `G` (globals incl. `force_retouch`, `parm1..16`), `Funcs`, `FieldsError`, typed offset accessors, `bq_vec`/`bq_parse_f32` |
| `entity.blood` | tolerant edict/global accessors, `bq_exec` (catch VmError), `bq_cleanup_ents` + `EF_MUZZLEFLASH` (Wave 13), `refresh_brush_entities` (rebuilds brushes + entity boxes), `bq_sync_brush`/`bq_sync_box`, `bq_link_edict`/`bq_unlink_edict`, `bq_sv_move` (= `q1fs.sv_move_with_boxes` over world + brushes + `Server.entity_boxes`), `bq_point_contents`, `bq_test_entity_position`, `bq_touch_links`, `bq_impact`, `bq_emit_sound`, `bq_anglemod` |
| `phys.blood` | `bq_movevars`, PlayerState read/write, velocity/water/stuck checks, `bq_push_entity`, `bq_fly_move`, `bq_walk_move`, CheckBottom/DropToFloor, `bq_movestep`/`bq_step_direction`/`bq_changeyaw`/`bq_new_chase_dir`/`bq_movetogoal`, `bq_aim` (exact PF_aim now that boxes are hit), `bq_checkclient`, `bq_run_think`, `bq_physics_*`, `bq_sv_physics`, `bq_apply_cmd`, `bq_client_think`, `bq_push_try`/`bq_push_move`/`bq_push_touch_escape` (pusher float-drift tolerance, see Scars) |
| `frame.blood` | **`Game.step(mut g: Game, dt: f32, cmd: Cmd)`** — frozen engine entry point; clears sounds/unresolved/tempents/particles/messages + write buffers at step start; calls `bq_cleanup_ents` (EF_MUZZLEFLASH) before think/physics and `bq_update_flashes` after physics |
| `server.blood` | `Cvars`, `Stats`, `Server` (+ `entity_boxes`, `sounds`, `sound_data`, `unresolved_sounds`, `tempents`, `particles`, `messages`, `msg_bufs`/`msg_pos`, `lightstyles`), `impl q1qc.HostOps for Server`, `find_sound_slot`/`flush_sounds`/`resolve_sound_origins`, `take_pending_changelevel`, `flush_models`/`flush_pending`, `bq_msg_append`/`Server.decode_msgs`/`bq_clear_msgs`, `bq_empty_lightstyles`, `Server.lightstyle_value`, `bq_stuffcmd_is_bf`, `bq_flash_track_reset`, `bq_update_flashes`, `Server.trace`/`pointcontents`, `open_fs`/pack probing (Server + `damage_percent`/`bonus_percent`/`prev_health`/`prev_dmg_take`/`prev_dmg_save`) |
| `spawn.blood` | `Game`, `EntLexer`, ED_LoadFromFile/ParseEdict `load_entities`, `spawn_player`/`spawn_player_parms`/`spawn_player_finish`, `load_game`, `load_game_skill`, `load_game_skill_parms`, `Game.changelevel_parms`, `fill_snapshot`/`Game.fill_snapshot` |
| `save.blood` | `SaveError`, `SaveData`, `parse_save`, `Game.save_bytes`, `load_game_saved` |
| `console.blood` | **`Game.console_command(mut g: Game, cmd: str) -> str`** — god/notarget/noclip/kill/give/impulse |
| `snapshot.blood` | `RenderEntity` (+ Wave 12 `id`), `ViewState`, `Cmd`, `Snapshot` (+ Wave 4 `armor`/`items`/`weaponframe`, Wave 5 `speed`/`onground`, Wave 7 `velocity`, Wave 8 `godmode`/`biosuit`/`quad`/`invuln`/`invis`, Wave 10 `damage_flash`/`bonus_flash`/`waterlevel`/`watertype`, Wave 11 `view_effects`), `SoundEvent`, `TempEffect`, `TempEnt`, `Particle`, `ScreenMessage` |
| `boot_tests.blood` | cvars + lexer/parser; real e1m1 boot (dir + single-PAK + snapshot/trace) |
| `ui_tests.blood` | sounds/sound_data/fire events, HUD fields, BspModel pickups + logs, skill, changelevel, pickup touch, monster/weapon frames, lightstyles, status flags, screen messages, changelevel parms, damage/bonus flashes, water contents |
| `fx_tests.blood` | particles (QC SpawnBlood + hitscan blood), tempent decoder (all TE_* shapes, other SVC_*, per-step clear), real TE_GUNSHOT + spawn_tfog TE_TELEPORT, snapshot speed/onground, save/load roundtrip + resume determinism + error cases |
| `console_tests.blood` | god/notarget flag toggles, give (set/add/items/armor), kill (ClientKill + already-dead), impulse (range/dead/QC consume), noclip (wall pass-through, upmove, toggle-off collision), unknown/engine commands |
| `phys_tests.blood` | real e1m1: walk, jump, fire, trigger/door walk, brush trace + drop, hitscan-vs-monster, monster-hurts-player, traceline boxes, solid monster blocking, under-bridge lift ride at 1/60..1/1000 s (no crush) + embedded-in-lift crush still fires |
| `q1fs/phys.blood` (additive) | `EntityBox`, `trace_box` (SV_HullForBox 6-plane hull + DIST_EPSILON), `clip_move_to_box`, `sv_move_with_boxes(world, boxes, ...)`; `sv_move` is now `sv_move_with_boxes` with an empty box list |
| `q1fs/phys_box_tests.blood` (new) | trace_box faces/edges/corners/startsolid/expansion; sv_move_with_boxes nearest/passent/NOMONSTERS/MISSILE/owner/size filters |

Gates: `blood test` (game + pilot suites pass; engine lane's own `viewmodel_attach` test was
mid-edit and failed transiently, unrelated), `blood check`, `blood lint` (0 findings).

## API in one screen

```blood
let game = load_game(id1_or_pak_path, "e1m1")?    // needs { std.sys.Fs, std.sys.Stdio }
let snap = Snapshot.empty()
game.fill_snapshot(mut snap)                       // initial view angles = spawn angles (0,90,0)
game.step(dt, cmd)                                 // no needs; clamp dt to 0.001..0.1; every frame
game.fill_snapshot(mut snap)                       // after step
game.srv.sounds                                    // per-step SoundEvents (cleared at step start)
game.srv.sound_data[i]                             // WAV bytes for sound_precache[i]
game.srv.tempents                                  // per-step TempEnts (SVC_TEMPENTITY decode)
game.srv.particles                                 // per-step Particles (PF_particle)
snap.speed / snap.onground                         // player horizontal speed + FL_ONGROUND
snap.velocity                                      // [f32;3] player velocity (V_CalcRoll)
snap.godmode / biosuit / quad / invuln / invis     // Wave 8 status flags + powerup timers
game.srv.lightstyles[i]                            // 64 light style strings ("" = unset)
game.srv.lightstyle_value(i)                       // same, cloned ("" past end)
game.srv.take_pending_changelevel()                // Option<str> map name, clears

let g0 = load_game_skill(target, "e1m1", 0)?       // explicit skill 0..3 (clamped)
let bytes = game.save_bytes()                      // Vec<u8>, no deps
let g2 = load_game_saved(target, "e1m1", 1, bytes.view_of())?   // re-boots + restores VM/server

let msg = game.console_command("give shells 50")   // no needs; "" = silent, else print
game.srv.messages                                  // per-step ScreenMessage { kind, text } print queue
let p = game.changelevel_parms()                   // [f32;16] SV_SaveSpawnparms / SetChangeParms
let g2 = load_game_skill_parms(target, "e1m2", 1, p)?  // boot e1m2 with that inventory
snap.damage_flash / snap.bonus_flash               // cshift percent/255 (0..0.588 / 0.196)
snap.waterlevel / snap.watertype                   // 0..3 + -3 water / -4 slime / -5 lava / 0
snap.view_effects                                  // player effects bits (EF_MUZZLEFLASH 2 ...)
ent.id                                             // stable edict number (viewmodel id = 1)
```

`Game { pub vm, pub srv }`; `Server` owns `fs`, `models`, `phys`, `entity_boxes` (Vec<q1fs.
EntityBox>), cvars, precache tables, logs, stats and physics scratch. Boot flushes pending
models; `Game.step` needs nothing.

`Cmd`: forward/side/up units/s; buttons bit0=attack→`button0`, bit1=jump→`button2`; nonzero
impulse→`v.impulse`; view_angles→`v_angle` unless `fixangle` (snaps to `edict.angles` and
clears). `spawn_player` copies PutClientInServer angles into `v_angle` and clears fixangle.

## Engine support (Wave 4)

- **SoundEvent** (`snapshot.blood`): `{ sound: u32, origin: [f32;3], volume: f32,
  attenuation: f32, ambient: bool, channel: u32, ent: u32 }`. `Server.sounds: Vec<SoundEvent>`
  is cleared at the START of `Game.step` (engine reads after step); `Server.sound_data:
  Vec<Vec<u8>>` is parallel to `sound_precache` (raw WAV bytes of `sound/<name>`, empty when
  missing). Boot ambient events (14) stay in `srv.sounds` until the first `Game.step` clears
  them, so an engine that wants world ambience reads `srv.sounds` once after `load_game`
  too. `HostOps.sound` resolves sample name -> index in `sound_precache` (miss -> log once
  `sound: no precache: <name>` + skip), volume = C volume/255 (0..1), channel 0..7, ent =
  edict; origin = edict origin, filled by `resolve_sound_origins` after the execute because
  HostOps.sound has no Vm handle. `HostOps.ambientsound` records `ambient=true`,
  `origin=pos`, `channel=0`, `ent=0`, volume/attenuation as passed (QC typically vol 0.5,
  ATTN_STATIC 3; PF_ambientsound scales to signon bytes vol*255/attn*64). Server-side C
  sounds (`bq_emit_sound`: h2ohit1 splash, dland2 landing) also push SoundEvents.
  `flush_sounds` (from `flush_models`/`flush_pending`) reads `sound/<name>` via
  `Fs.open_file`; boot e1m1: **103 precached, 103 with bytes, 0 missing**.
- **Snapshot HUD fields**: `armor` (player `armorvalue`), `items` (player `items` bitmask),
  `weaponframe` (player `weaponframe`), alongside existing `health`/`currentammo`/`weapon`.
  `Snapshot.empty()` zeros them. Boot e1m1 player: health 100, ammo 25, weapon 1, armor 0,
  items 4353, weaponframe 0.
- **Pickup BspModels**: `load_game*` loads `gfx/palette.lmp` via `fs.open_file` +
  `q1fs.Palette.parse` and calls `models.set_palette(palette)` before any model load, so
  `maps/b_*.bsp` become kind-4 `BspModel` with real bounds. e1m1 boot: snapshot 78 entities =
  29 brush + 29 alias + **20 BspModel + 0 placeholder** (was 20 placeholders); 7 unique
  `maps/b_*.bsp` models loaded (b_bh10 bounds (1,1,1)-(31,31,15), b_bh25 same, b_nail0/shell0
  (1,1,1)-(23,23,23), b_bh100 (1,1,1)-(31,31,31), b_nail1 (1,1,1)-(31,31,23), b_explob
  (1,1,1)-(31,31,63)). With the pending-setmodel fix below, PlaceItem droptofloor logs 0
  "Bonus item fell out of level" (was 2-3) and 0 idle "walkmonster in wall" dprints.
- **Skill**: `load_game_skill(target, map_name, skill)` (same needs/fails as `load_game`);
  `load_game` delegates with 1. `current_skill = clamp(int(skill + 0.5), 0, 3)` and cvar
  `skill` is set to it before worldspawn; ED_LoadFromFile spawnflag filter uses it.
  e1m1: skill 0 -> 46 inhibited / 323 spawned; skill 1 (default) -> 33 / 336; skill >= 2 ->
  18 / 351; skill 9 clamps to 3, skill -2 clamps to 0.
- **changelevel**: `HostOps.changelevel` normalizes with `level_name_for` (`maps/e1m2.bsp` /
  `e1m2.bsp` -> `e1m2`, `start` stays `start`; maps/start.bsp exists) and stores it in
  `Server.pending_changelevel`; `Server.take_pending_changelevel() -> Option<str>` returns
  and clears it. The VM's once-only guard (`changelevel_issued`) still applies to QC calls.
- **Animations**: monster `frame` is live: e1m1 grounded monster_army over 45 idle frames
  shows the 8-frame stand loop `3 3 4 4 4 5 5 5 6 6 6 7 7 7 0 0 0 1 1 1 2 2 2 3` (frames
  advance at the QC 10 Hz think rate; snapshot copies the live frame). Player `weaponframe`
  over 30 attack frames takes 6 distinct values (first 1) and `snapshot.viewmodel.frame`
  tracks it. `RenderEntity.frame` = float -> `to_i32_sat` clamped >= 0 -> u32; QC frames are
  integers. So "no animations" was not a dead-frame-field bug: frames are produced and sent.
- (Wave 5 replaced the "not decoded" limitation: Write* now feeds a per-dest byte stream and
  SVC_TEMPENTITY becomes `Server.tempents`. Generic `write: ...` fx lines are kept.)

## Temp entities, particles, save/load (Wave 5)

- **Types** (`snapshot.blood`):
  - `@derive(Copy, Eq) enum TempEffect { Spike, SuperSpike, Explosion, Tarexplosion,
    Lightning, WizSpike, KnightSpike, LavaSplash, Teleport, Blood, Gunshot }`.
  - `@derive(Copy) struct TempEnt { effect: TempEffect, origin: [f32;3], origin2: [f32;3],
    count: u8, frame: u8 }`.
  - `@derive(Copy) struct Particle { origin: [f32;3], dir: [f32;3], color: u8, count: u8 }`.
  - `Snapshot` adds `speed: f32` = `sqrt(vel.x^2 + vel.y^2)` and `onground: bool` =
    `(flags & FL_ONGROUND) != 0`; `Snapshot.empty()` zeros/false them; no-player reads
    0/false.
- **Server fields**: `tempents: Vec<TempEnt>`, `particles: Vec<Particle>`,
  `msg_bufs: Vec<Vec<u8>>` (4 per-dest streams, index = MSG_BROADCAST 0 / MSG_ONE 1 /
  MSG_ALL 2 / MSG_INIT 3), `msg_pos: Vec<u64>`, `unknown_svc_logged`/`unknown_te_logged`.
  `Game.step` clears `tempents`, `particles` and the write buffers at the START (same as
  `sounds`); the engine reads them after step. Boot emits no tempents/particles/writes
  (e1m1: 0/0/0), so an engine reading right after `load_game` sees empty vectors.
- **Write* buffering**: `HostOps.write_message(dest, kind, num, text)` still pushes the
  generic `write: dest=.. kind=.. num=.. text=..` fx line and stats.write_requests, then
  `bq_msg_append` encodes the wire bytes exactly like common.c `MSG_Write*`:
  BYTE/CHAR 1 byte; SHORT/ENTITY 2 LE; LONG 4 LE; COORD `(int)(f*8)` LE short; ANGLE
  `((int)f*256/360)&255`; STRING bytes + NUL. `Server.decode_msgs` then walks each dest
  stream from `msg_pos` and pushes `TempEnt`s as soon as a complete record is present.
  Message shapes decoded (from `cl_tent.c` CL_ParseTEnt / CL_ParseBeam):
  - TE 0 SPIKE, 1 SUPERSPIKE, 2 GUNSHOT, 3 EXPLOSION, 4 TAREXPLOSION, 7 WIZSPIKE,
    8 KNIGHTSPIKE, 10 LAVASPLASH, 11 TELEPORT: 3 coords. `origin2` zero.
  - TE 5/6/9 LIGHTNING1/2/3: entity short (discarded — `TempEnt` has no entity field) +
    start coords (`origin`) + end coords (`origin2`) -> `TempEffect.Lightning`.
  - TE 12 BLOOD: count byte + 3 coords (QW `CL_ParseTEnt` shape; the shipped id1 progs.dat
    has no TE_BLOOD — `SpawnBlood` uses `particle()` instead) -> count = byte.
  - TE 13 LIGHTNINGBLOOD: 3 coords consumed, no enum value -> ignored, fx log once
    `write: te 13 ignored`.
  - `count`: Gunshot defaults 1 (shipped progs writes no count byte; a 20*count consumer
    still gets 20 particles), Blood = wire count byte, all others 0. `frame` always 0.
  - Unknown TE id (>13): fx log once `write: te <id> ignored`, the dest stream is dropped
    for the rest of the step (sentinel `msg_pos`; reset next step).
  - Other `SVC_*` records: consumed by known arg shapes (KILLEDMONSTER 27 / FOUNDSECRET 28 /
    INTERMISSION 30 / SELLSCREEN 33: 0 args; FINALE 31 / PRINT 8 / STUFFTEXT 9 / CENTERPRINT
    26: string; CDTRACK 32 / STOPSOUND 16 / UPDATEVEC 17 / DAMAGE 19: 2 bytes; SETVIEW 5: 2;
    UPDATESTAT 3: 5; VERSION 4 / TIME 7: 4; SETANGLE 10 / UPDATEFRAGS 14: 3; SETPAUSE 24 /
    SIGNONNUM 25: 1; BAD/NOP/DISCONNECT: 0), log once per type `write: svc <id> ignored`, and
    decoding resynchronises. Unknown SVC byte: fx log once `write: svc <id> ignored`, drop
    that dest stream for the step. Real gameplay writes SVC_KILLEDMONSTER (27) to MSG_ALL
    when a monster dies.
- **Particles**: `HostOps.particle(origin, dir, color, count)` keeps its `particle: ...` fx
  line and stats.particle_requests, and pushes `Particle { origin, dir, color, count }`
  where color/count are the QC floats truncated to bytes (`& 0xff`). `particle()` is what
  the shipped progs uses for blood/chunks: `SpawnBlood` -> `particle(org, dir, 73, ..)`,
  `barrel_explode`/`SpawnChunk` -> color 75 count 255.
- **Save/load**:
  - `qc/vm.blood` (additive): `VmError.BadState`; `VmState { globals, edicts, strings,
    num_edicts, free, freetime, time, state_active, rng }`; `Vm.save_state(v) -> VmState`;
    `Vm.restore_state(mut v, state) fails { VmError }` (BadState on length mismatch;
    validates num_edicts in maxclients+1..max_edicts; clones strings; clears frames /
    localstack). `strings` is included so temporary strings appended during play keep
    edict string offsets valid across save/load.
  - `game/save.blood`: `SaveError { BadMagic, BadVersion(u32), Truncated, MapMismatch,
    SkillMismatch, ProgsMismatch, PrecacheMismatch, VmState }`; `Game.save_bytes(g) ->
    Vec<u8>` (no deps); `parse_save(data: [u8]) -> SaveData fails { SaveError }`;
    `load_game_saved(target, map_name, skill, data: [u8]) -> Game needs { std.sys.Fs,
    std.sys.Stdio } fails { load_game_skill's set, SaveError }`.
  - `load_game_saved` parses+validates the blob first (magic/version/lengths/map ==
    `level_name_for(map_name)`/effective skill == saved `current_skill`), calls
    `load_game_skill(target, map_name, skill)`, checks progs crc + model/sound precache
    counts, restores VM state + cvars + srv.time/current_skill/nav_rand/check_edict/
    check_lasttime, sets srv Active + vm active, `refresh_brush_entities`, `bq_clear_msgs`.
    Format (LE): `"BQSV"`, u32 version=1, map_len+map, i32 current_skill, f32 srv.time,
    14 f32 cvars, u32 progs crc, u32 model_count, u32 sound_count, u32 num_edicts,
    bytes(globals), bytes(edicts), bytes(strings), u32 free_len + bytes, u32 freetime_len +
    f32s, u8 vm_active, f32 vm_time, u64 rng, u64 nav_rand, u32 check_edict, f32
    check_lasttime. e1m1 bytes = 609791 (165 edicts at 2.17 s). Not saved: stats, logs/fx,
    pending queues, per-step events, call stack.

## Console commands (Wave 6)

`pub fn Game.console_command(mut g: Game, cmd: str) -> str` in `console.blood`. `cmd` is a
trimmed line; tokens split on whitespace (byte <= 32). Returns the text to print: `""` =
handled silently; non-empty = message. No `needs` (pure player-edict edits + `bq_exec` for
`kill`, so a VmError goes to `srv.log`/`faulted`/`qc_errors` like any other QC call).
Command names match case-insensitively (C `Cmd_ExecuteString`); `give`'s item letter is
case-sensitive like C (`t[0]`). Ported from WinQuake `host_cmd.c`; single-player means
`cvars.deathmatch == 0` so C's `deathmatch && !privileged` gate never trips (when
`deathmatch != 0`, god/notarget/noclip/give return `""` and change nothing; there is no
privileged client here).

| Command | Behaviour | Returns |
|---|---|---|
| `god` (Host_God_f) | player `flags ^= FL_GODMODE` (64) | `godmode ON` / `godmode OFF` |
| `notarget` (Host_Notarget_f) | player `flags ^= FL_NOTARGET` (128) | `notarget ON` / `notarget OFF` |
| `noclip` (Host_Noclip_f) | `movetype` != NOCLIP -> `MOVETYPE_NOCLIP` (8), else `MOVETYPE_WALK` (3) | `noclip ON` / `noclip OFF` |
| `kill` (Host_Kill_f) | health <= 0 -> message, no QC call; else `time=sv.time`, self=player, `bq_exec(ClientKill)` | `""` or `Can't suicide -- allready dead!` |
| `give <item> [value]` (Host_Give_f) | see below | `""` |
| `impulse <n>` | n = atoi; 0..255 and `deadflag == 0` -> `v.impulse = n`; else no-op | `""` |
| anything else | nothing | `unknown command: <first token>` |

- **noclip**: only `movetype` changes, exactly like this WinQuake's `Host_Noclip_f` (no
  flag/solid edits; `noclip_anglehack` there is client-view only). No new physics was
  needed: `bq_client_think` skips watermove and `q1fs.air_move` sets `velocity = wishvel`
  (no friction/gravity, `upmove` allowed) when `movetype == MOVETYPE_NOCLIP`, and
  `bq_physics_client`'s NOCLIP branch does `origin += dt*velocity` with no collision, then
  `LinkEdict(true)` + `PlayerPostThink` (same as C `SV_Physics_Client`). Toggling off sets
  `MOVETYPE_WALK` unconditionally (C).
- **give** (Host_Give_f, first letter of arg 1, `atoi(arg 2)`):
  - digit `'2'..'9'`: `items |= IT_SHOTGUN << (digit - '2')` (2 shotgun 1, 3 super shotgun 2,
    4 nailgun 4, 5 super nailgun 8, 6 grenade launcher 16, 7 rocket launcher 32,
    8 lightning 64, 9 bit 128); `'0'`/`'1'` are hipnotic-only -> nothing.
  - `s` `ammo_shells`, `n` `ammo_nails`, `r` `ammo_rockets`, `c` `ammo_cells`, `h` `health`
    (C's rogue-only `l`/`m`/`p` have no fields -> ignored; C has no armor case, `a` ->
    `armorvalue` is an extension).
  - With a value: C set semantics (`field = atoi(value)`; `"7abc"` -> 7, non-numeric -> 0).
  - Value omitted: **extension** — C's `atoi("")` = 0 would zero the field, so `give shells`
    instead ADDS a pickup-sized amount: shells +20, nails +25, rockets +5, cells +6,
    health +25, armor +25.
- **impulse**: `0` is allowed and clears a pending impulse (C's client only sends non-zero
  cmd impulses, so `if (i)` there; here the console may set 0). A console-set impulse
  survives `bq_apply_cmd` (it only overwrites when `cmd.impulse != 0`) and QC's
  `PlayerPreThink` consumes it on the next `Game.step` (field returns to 0).
- **Engine commands** (`map`, `restart`, `quit`, `fullscreen`, `save`, `load`, `help`,
  `sensitivity`, `invertmouse`, `changelevel`, ...) are NOT handled here: the engine must
  strip/handle them before calling; `console_command` answers `unknown command: <token>`
  for them. Empty/whitespace-only input returns `""`.
- **kill in the shipped progs**: `ClientKill` = `bprint "<name> suicides"`, `set_suicide_frame`
  (deadflag -> 2), then `respawn()` (`PutClientInServer` -> health back to 100 at the spawn
  point). So right after `kill`: deadflag 2, hp 100, log has `player` + ` suicides`;
  after ~20 idle frames deadflag settles to 3 (DEAD_RESPAWNABLE). C's "already dead" check
  is `health <= 0`.

## Engine support (Wave 7)

- **Light styles**: `Server.lightstyles: Vec<str>` — exactly 64 entries (style 0..63),
  initialized to `""` in `load_game_skill` (`bq_empty_lightstyles`). `HostOps.lightstyle`
  stores `value.clone()` at `lightstyles[style]` when `style < 64` (out-of-range still
  counts/logs in fx), alongside the existing `lightstyle: style=.. value=..` fx line and
  `stats.lightstyle_requests`. NOT cleared per step (persists across frames; later calls
  overwrite the same slot). `Server.lightstyle_value(style) -> str` returns a clone or `""`
  when unset/out of range. The strings are the raw QC values (e.g. `"m"`, `"mmnmmommomm
  nonmmonqnmmo"`, `"abcdefghijklmnopqrstuvwxyzyxwvutsrqponmlkjihgfedcba"`, `"aaaaaaaazzzzzzzz"`);
  the engine animates them (`R_AnimateLight` / `R_BuildLightMap`, 10 Hz) itself.
- **Snapshot velocity**: `Snapshot.velocity: [f32; 3]` = the player edict's `velocity`
  (zeroed in `Snapshot.empty()`, zeros when the player fields are missing). `fill_snapshot`
  copies it next to `speed` (`speed` is still `sqrt(vel.x^2 + vel.y^2)`). Engine V_CalcRoll:
  `velocity . view_right * cl_rollangle` etc.

## Status indicators (Wave 8)

- `Fields` gains `invincible_finished`, `invisible_finished`, `super_damage_finished`,
  `radsuit_finished` (resolved from the retail progs.dat fielddefs; offsets 126..129 in
  id1 progs.dat; `Fields.resolve` fails MissingField if a progs lacks them).
- `Snapshot` gains `godmode: bool` (`player.flags & FL_GODMODE != 0`), `biosuit` (
  `radsuit_finished > srv.time`), `quad` (`super_damage_finished > srv.time`), `invuln` (
  `invincible_finished > srv.time`), `invis` (`invisible_finished > srv.time`).
  `Snapshot.empty()` sets all five false; `fill_snapshot` reads the player edict fields
  (missing fields -> 0.0 -> false). No player -> all false. `srv.time` is the server time
  at the end of the last `Game.step` (1.0 at boot).

## Screen messages + changelevel parms (Wave 9)

- **ScreenMessage** (`snapshot.blood`): `{ kind: u8, text: str }` (not Copy; str owns).
  `kind` is the qc PRINT_* value (`HostOps.print(kind, ...)`): 0 BPRINT, 1 SPRINT,
  2 CENTERPRINT, 3 DPRINT, 4 EPRINT, 5 COREDUMP, 6 ERROR, 7 WARNING. `text` is the RAW QC
  string (trailing `\n` kept; log still gets the stripped copy). `Server.messages:
  Vec<ScreenMessage>` is cleared at the START of `Game.step` (with sounds/tempents); every
  `HostOps.print` call pushes one entry. Boot prints exist until the first step clears
  them: e1m1 boot -> 2 messages, both kind 0: `"player"`, `" entered the game\n"`.
  Item pickup (`item_touch` -> 3 `sprint`s) -> kind 1 `"You got the "`, `"shells"`, `"\n"`.
  DPRINT messages (e.g. `"Bonus item fell out of level at "`) also land in the queue
  (kind 3); the engine can filter by kind. `load_game_saved` leaves messages as booted.
- **Changelevel parms**:
  - `Game.changelevel_parms(mut g: Game) -> [f32; 16]` = SV_SaveSpawnparms: sets QC
    `time = srv.time`, executes `SetChangeParms` with self = player (edict 1), other = 0
    via `bq_exec` (resolves sound origins; VmError -> log/faulted), reads `parm1..parm16`
    globals. Missing function logs `changelevel_parms: SetChangeParms missing`; missing
    function or VmError -> all zeros. NOTE: `svs.serverflags` is not carried (no slot in
    the 16-parm contract; C's `DecodeLevelParms` resets parms only when serverflags != 0
    and the map is maps/start.bsp, so with serverflags = 0 the parms survive a changelevel
    to any map). No `flush_pending` (needs Fs/Stdio; SetChangeParms only touches fields/
    globals).
  - `load_game_skill_parms(target, map_name, skill, parms: [f32; 16]) -> Game` (same
    needs/fails as `load_game_skill`): all-zero parms -> `load_game_skill` (fresh spawn);
    otherwise `bq_load_game_impl(..., use_saved=true, parms)`: after `load_entities` and
    `vm.set_active(true)`, `spawn_player_parms` seeds `srv.spawn_parms` + `vm.spawn_parms`
    (PF_setspawnparms) + `parm1..16` globals and runs the same `spawn_player_finish`
    (Host_Spawn_f: colormap/team/netname, ClientConnect, PutClientInServer). Skips
    `SetNewParms`. QC `PutClientInServer` calls `DecodeLevelParms` which reads parm1..9:
    items, health, armorvalue, ammo_shells, ammo_nails, ammo_rockets, ammo_cells, weapon,
    armortype = parm9 * 0.01.
  - `SetChangeParms` itself strips IT_KEY1|IT_KEY2|IT_INVISIBILITY|IT_INVULNERABILITY|
    IT_SUIT|IT_QUAD from items, caps health to 50..100, floors shells at 25, and for a dead
    player (health <= 0) calls `SetNewParms` -> fresh defaults parm1..9
    (items 4097, health 100, armor 0, shells 25, weapon 1, armortype 0).
  - `load_game_skill`/`load_game` fresh spawn unchanged (SetNewParms). `load_game_saved`
    untouched (its own state restore).

## Screen flashes + contents (Wave 10)

Mirrors the WinQuake client's colour-shift state (client.h `cshift_t { destcolor[3],
percent }`, percent in 0..255 units; view.c):
- `Snapshot.damage_flash = srv.damage_percent / 255.0`: cshifts[CSHIFT_DAMAGE].percent
  (C view.c:337-341) clamped 0..150, so max 150/255 = 0.588. `Snapshot.bonus_flash =
  srv.bonus_percent / 255.0`: cshifts[CSHIFT_BONUS].percent (view.c:408) = 50, max 50/255 =
  0.196. This is the alpha `V_CalcBlend` would use (`a2 = percent/255`, view.c:497).
- Damage trigger (V_ParseDamage, view.c:315-341; server side sv_main.c:589-599 sends
  `svc_damage` [byte dmg_save][byte dmg_take] and resets those fields): our QC never
  resets dmg_take/dmg_save, so per-step deltas of the player's `dmg_take` (blood) and
  `dmg_save` (armor) are exactly the bytes C sends: `count = blood*0.5 + armor*0.5; if
  count < 10 count = 10; percent += 3*count; clamp 0..150`. Fallback when neither field
  moved but `prev_health - health = D > 0` (direct health edits / non-QC damage): blood =
  D. Health increase (heal/respawn) adds nothing.
- Bonus trigger: `stuffcmd("bf")`. C binds console command `bf` to `V_BonusFlash_f`
  (view.c:403-409, 1074) which sets CSHIFT_BONUS percent = 50; QC pickups call
  `stuffcmd(other, "bf\n")` (items.qc/weapon_touch, client.qc powerup pickups).
  `bq_stuffcmd_is_bf(cmd)` splits on bytes <= 32, case-insensitive token match `bf`;
  `HostOps.stuffcmd` then sets `bonus_percent = 50` (overwrite, like C). The retail
  PutClientInServer does NOT send `bf` (boot stuffcmd_requests 0), so bonus starts 0.
- Decay (V_UpdatePalette, view.c:557-564 / 643-650), run at the end of every `Game.step`
  after events (same-frame decay like C): damage `-= dt*150` (5 per 1/30 frame), bonus
  `-= dt*100` (3.333 per 1/30 frame), clamped at 0. So a 16-damage monster hit -> count
  max(10,8)=10 -> +30, snapshot after that step 25/255 = 0.098, zero 5 more frames later;
  a pickup -> 50 -> 46.667/255 = 0.183, zero after 15 frames (0.5 s).
- Trackers `prev_health/prev_dmg_take/prev_dmg_save` are synced by
  `bq_flash_track_reset` after boot spawn and after `load_game_saved` (no phantom damage);
  map load/changelevel = new Server => percents and trackers reset. `save_bytes` does not
  store damage/bonus percent (they decay out in <=0.5 s).
- `Snapshot.waterlevel` = player `waterlevel` clamped 0..3 (u8); `Snapshot.watertype` =
  player `watertype` when waterlevel > 0 else 0: CONTENTS_WATER -3, SLIME -4, LAVA -5
  (player field is CONTENTS_EMPTY -1 when dry). Engine builds the contents colour
  (V_SetContentsColor, view.c:418-434: water 130,80,50 @128; slime 0,25,5 @150; lava
  255,80,0 @150; empty @0). C picks the colour from r_viewleaf->contents (eye point); we
  expose the player's CheckWater value (feet/waist/eye contents of the body).

## View effects (Wave 11)

`Snapshot.view_effects: u32` = player edict `effects` field (`bq_u32_of(edict.effects)`,
0 when missing/no player; `Snapshot.empty()` 0). EF_* bits (WinQuake server.h):
EF_BRIGHTFIELD 1, EF_MUZZLEFLASH 2, EF_BRIGHTLIGHT 4, EF_DIMLIGHT 8 (+ mod/QC EF_BLUE /
EF_RED at higher bits). Non-player entities already expose `RenderEntity.effects`; the
player is excluded from `entities`, hence this field. The field is a raw copy of the
live QC edict — no clearing in the game server.

**EF_MUZZLEFLASH is now cleaned every step (Wave 13).** Retail QC weapon fire does
`self.effects = self.effects | EF_MUZZLEFLASH` and never clears it; WinQuake clears it for
every edict once per frame in `SV_CleanupEnts` (sv_main.c:557-566, called at the end of
`SV_SendClientMessages`). `bq_cleanup_ents(vm, srv)` mirrors that at the START of
`Game.step`: the snapshot filled after the previous step still saw the bit for exactly
the frame the edict fired, and a think that fires again during this step sets it again.
So the bit no longer latches: player/monsters show `effects & 2` only on firing frames
(engine dlights/halos can rely on the bit, and `view_effects` is 0 -> 2 -> 0 per shot).
Only EF_MUZZLEFLASH is cleared (C clears nothing else; EF_BRIGHTLIGHT/EF_DIMLIGHT/
EF_BRIGHTFIELD/EF_RED/EF_BLUE are QC-owned and left alone).

## Entity ids (Wave 12)

- `RenderEntity` gains `pub id: u32` as its first field. `fill_snapshot` sets it to the
  edict number for each snapshot entity (`1..vm.num_edicts`, the loop index `e`), so the
  `entities` Vec is sorted ascending by `id`; the viewmodel `RenderEntity` uses `id = 1`
  (`PLAYER_EDICT`, its owning edict; the viewmodel is not part of `entities`).
- The id is stable for as long as the edict lives. It is NOT a persistent identity:
  entity death / pickups free the slot, and `ED_Alloc` can reuse a freed slot later
  (after its freetime window), and a changelevel boots a new `Game` so edict numbers
  restart. The engine should drop per-id state (interpolation/animation) when an id
  vanishes from a snapshot (or when its origin jumps discontinuously) and key state by
  `id` rather than vector position; the Vec reorders when entities are removed.
- **Engine lane**: `engine/entity_models.blood` test literals construct `RenderEntity
  { ... }` and need the new required field (`id: 0` or whatever) added; not touched here.

## Muzzle flash cleanup (Wave 13)

- `entity.blood`: `pub const EF_MUZZLEFLASH: i32 = 2` and
  `pub fn bq_cleanup_ents(mut vm: q1qc.Vm, srv: Server)`: for e in 1..vm.num_edicts (world
  0 skipped, freed slots included like C's `NEXT_EDICT` walk) `effects &= ~EF_MUZZLEFLASH`
  when the bit is set (leaves all other effects bits untouched).
- `frame.blood`: `Game.step` calls `bq_cleanup_ents` right after the Loading/Active guard
  and before `refresh_brush_entities` / `bq_apply_cmd` / `bq_client_think` / physics.
  C runs it at the end of `SV_SendClientMessages` (after the entity state for that frame
  was sent); clearing at the next step start gives the same one-frame pulse in the
  snapshot the engine reads after `step`.
- Both `Snapshot.view_effects` (player) and `RenderEntity.effects` (all other edicts) are
  raw copies of `edict.effects`, so both pulse: player fire shotgun -> bit 2 on frames 1
  and 17 (one frame each), 0 on every other frame; a monster's attack sets it on the
  single frame it fires a shot.

## HostOps (all implemented; `mut v: Vm` where q1qc passes it)

| Callback | Behaviour |
|---|---|
| `print` | append stripped text to `log`, `stats.prints`, push raw `ScreenMessage { kind, text }` to `messages` (Wave 9) |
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
| `sound`/`ambientsound` | fx line + counter + `SoundEvent` (Wave 4) |
| `particle` | fx line + counter + `Particle` (Wave 5) |
| `write_message` | fx line + counter + append to per-dest byte stream, decodes `SVC_TEMPENTITY` into `TempEnt`s (Wave 5) |
| `lightstyle` | fx line + counter + `lightstyles[style] = value` when style < 64 (Wave 7) |
| `stuffcmd` | fx line + counter; a `bf` token sets `bonus_percent = 50` (Wave 10) |
| `localcmd`/`makestatic`/`on_break`/`changelevel` | fx line + counter; `changelevel` sets `pending_changelevel`; `makestatic` logs only |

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
- Walk 120 frames: (480,-352,89)->(480,434.55,24.03), not stuck, snapshot 78 (nothing falls
  out now; first pickup on the corridor is beyond y=576).
- Jump: 88.03125 -> max 127.96875, airborne 16, lands 88.03125, flags 4616.
- Fire (30 attack): ammo 25->23, weapon 1, weaponframe 0->5, 6 sounds, qc_errors 0.
- Walk 300 frames: end (480,687.97,24.03); doors 14/15 (*5/*6) open 94/92 then auto-close;
  touches 138, impacts 2290, thinks 2393, pushers 9000, pushmoved 30, walkmove 23,
  movesteps 616, movetogoals 593, checkclients 2259, hp 100; logs += 0; 18/18 monster_army
  grounded after 10 idle; 0 bonus items fell.
- Pickup touch: player box at a live item_shells (296,2136,-192), one LinkEdict(true):
  solid -> SOLID_NOT, ammo_shells 25 -> 45.
- Sounds: boot 14 ambient SoundEvents (all origins non-zero, e.g. ambience/buzz1.wav data
  36308 bytes); shotgun fire over 60 frames -> 8 events / 4 unique (guncock, doors/hydro1,
  misc/null, doors/hydro2); guncock data 14430 bytes, volume 1.0, attenuation 1.0, channel 1,
  ent 1, origin (480,-352,88.03).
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
- **Tempents/particles (Wave 5)**: boot 0 tempents / 0 particles / 0 writes; 10 idle steps
  emit none; shotgun held 40 frames at spawn: 18 tempents, all `Gunshot` (18 `TE_GUNSHOT`
  writes), first origin (450.875,763.875,95.0) count 1 frame 0, 0 others; QC `spawn_tfog`
  called with vec (112,224,336) -> 1 `Teleport` at (112,224,336); camera-space hitscan test:
  12 particles total (color 73, first at (20.03,574.05,37.75) count 8) from SpawnBlood.
  Decoder unit: 11 TE kinds decoded, Lightning origin (16,-32,48)/origin2 (64,80,96), Blood
  count 2; TE 13/99 and svc 27/31/250 logged once; step clears tempents/particles/buffers.
- **Snapshot motion**: idle speed 0.0 onground true; 30 frames forward: max speed 213.33 =
  `sqrt(vel.x^2+vel.y^2)` (grounded, 8/30 frames onground false on the spawn steps);
  jumping: 19 air frames, lands onground true, end speed 200.0 (jump command held).
- **Save/load**: e1m1 after 30 walk frames + 5 idle: save 609791 bytes, time 2.1666656,
  origin (480,-159.87,64.0), num_edicts 165, monster 34 at (248,2392,40.03) frame 3;
  load -> snapshot equal; continuing 30 frames after load matches the original's 30-frame
  continuation exactly (origin (480,44.11,24.03), t 3.1666646, 78 snapshot entities).
  Skill-0 save (609791 B) round-trips too; BadMagic/Truncated/SkillMismatch (skill 2 vs
  saved 0)/MapMismatch (e1m2 vs saved e1m1) rejected.
- **Console (Wave 6)**: e1m1 boot player: hp 100, shells 25, nails/rockets/cells/armor 0,
  items 4353 (AXE|SHELLS|SHOTGUN), flags 4616, movetype 3, deadflag 0. `god`: flags
  4616 -> 4680 -> 4616 (`godmode ON/OFF`); notarget 4616 -> 4744 -> 4616; `GOD` /
  `Notarget` case-insensitive. `give shells 50` -> 50, `give shells` -> 70; `give s 12` ->
  12; `give nails 10` 10 then +25 -> 35; rockets 5 -> 10; cells 3 -> 13; health 100 ->
  `give h 80` -> 80 -> `give health` -> 105; armor 0 -> 25 -> 100 -> 50;
  items 4353 -> 4355 (`give 3`) -> 4419 (`give 8`); `give 1`/`give 0`/`give zzz 99`/`give`
  no-ops. `kill`: deadflag 2.0, hp 100 (respawned), log `player`/` suicides`, qc_errors 0;
  +20 frames deadflag 3.0; hp 0 -> `Can't suicide -- allready dead!` with 0 QC calls.
  `impulse 2` -> 2, `impulse 255` -> 255, 256/-1/missing ignored, next step clears it to 0;
  deadflag 1 -> impulse ignored. Noclip at spawn facing yaw 180: plain walk blocked at
  x=424.03125; noclip walk 60 frames x=80.00026 (x=280 at frame 30, z held 88.03125);
  10 frames upmove z 88.03 -> 154.70; noclip on+off restores the stop at x=424.03125.
- **Light styles (Wave 7)**: e1m1 boot makes 22 `lightstyle` calls (host_requests log +
  `stats.lightstyle_requests == 22`), leaving **18 non-empty** slots: ids 0..11, 32..36, 63.
  Values: `[0]="m"`, `[1]="mmnmmommommnonmmonqnmmo"`,
  `[2]="abcdefghijklmnopqrstuvwxyzyxwvutsrqponmlkjihgfedcba"`,
  `[3]="mmmmmaaaaammmmmaaaaaabcdefgabcdefg"`, `[4]="mamamamamama"`,
  `[5]="jklmnopqrstuvwxyzyxwvutsrqponmlkj"`, `[6]="nmonqnmomnmomomno"`,
  `[7]="mmmaaaabcdefgmmmmaaaammmaamm"`, `[8]="mmmaaammmaaammmabcdefaaaammmmabcdefmmmaaaa"`,
  `[9]="aaaaaaaazzzzzzzz"`, `[10]="mmamammmmammamamaaamammma"`,
  `[11]="abcdefghijklmnopqrrqponmlkjihgfedcba"`, `[32]="m"`, `[33..36]="a"`, `[63]="a"`
  (the 4 extra calls rewrite slots 0/32..36/63). Slots 12..31 and 37..62 stay `""`.
  `lightstyle_value(0)="m"`, `lightstyle_value(12)=""`, `lightstyle_value(64)=""`.
- **Snapshot velocity (Wave 7)**: idle at spawn -> `(0,0,0)` speed 0; 30 walk frames
  (fwd 200, yaw 90) -> snapshot `(0,213.33333,-53.333485)` == edict velocity, speed
  213.33333 (z negative: stepping down the spawn corridor); release 30 frames on the ramp
  -> `(0,6.2745166,-1.5686531)` slow slide, still == edict; short walk (3 frames) on the
  flat spawn floor -> `(0,170.66669,0)` then 60 idle frames -> `(0,0,0)`, speed 0.
- **Status indicators (Wave 8)**: e1m1 boot: all five false; `console_command("god")` ->
  godmode true (only it), again -> false. Powerup timers (field = `srv.time + 30`) ->
  matching flag true, other three false, still true after 1 step; `srv.time + 0.5` -> true;
  after 20 idle steps (0.667 s) -> false (expiry via `Game.step`): biosuit at t=1.87, quad
  2.57, invuln 3.27, invis 3.97; qc_errors 0. Field offsets: invincible_finished 126,
  invisible_finished 127, super_damage_finished 128, radsuit_finished 129.
- **Messages (Wave 9)**: boot `messages` = 2 entries kind 0 (`"player"`, `" entered the game\n"`),
  cleared by the first step; item_shells pickup (player placed on the corridor item, 12 idle
  steps then origin = item origin + 24 z, one step) -> shells 25 -> 45, 3 kind-1 messages
  (`"You got the "`, `"shells"`, `"\n"`), cleared next step; direct
  `srv.print(PRINT_CENTERPRINT, 1, "hello")` -> 1 kind-2 message `"hello"` (+ log line),
  cleared next step.
- **Changelevel parms (Wave 9)**: fresh e1m2 = items 4353, hp 100, armor 0, shells 25,
  weapon 1. e1m1 with `give 3` + shells 50/nails 30/rockets 12/cells 7, health 75, armor
  100, armortype 0.8: items 4355, parms `4355 75 100 50 30 12 7 1 80 0 0 0 0 0 0 0`;
  `load_game_skill_parms(e1m2, 1, p)` -> items 4355, hp 75, armor 100, armortype 0.79999995,
  shells 50, nails 30, rockets 12, cells 7, weapon 1, currentammo 50, weaponmodel
  `progs/v_shot.mdl`, qc_errors 0. All-zero parms -> fresh (4353/100/25). Dead player
  (health 0) -> SetNewParms parms (`4097 100 0 25 0 0 0 1 0 ...`) -> fresh e1m2 spawn.
- **Flashes (Wave 10)**: boot `damage_flash=0 bonus_flash=0`; item_shells pickup ->
  `bonus_percent 50 - 3.333 = 46.666668`, `bonus_flash=0.18300654` (46.667/255), next
  frame 43.333336, 0 after 16 frames total; damage_flash 0. Monster hits player (128 in
  front, 16 dmg each): hp 100 -> 84 -> 68, first hit frame 53, `damage_percent=25.0`,
  `damage_flash=0.09803922` (25/255), next frame 20.0 (decay 5/frame), 0 before next hit
  at frame 107; after 120 frames percent 0, flash 0. Health-drop fallback (health 100 ->
  60, no dmg_take): D=40 -> count 20 -> +60, -5 -> 55, flash 0.21568628 (55/255); heal to
  100 adds nothing (55 -> 50).
- **Water (Wave 10)**: dry at spawn snapshot 0/0 (fields waterlevel 0, watertype -1);
  pool (-64,1152,-280) -> waterlevel 1, watertype -3; slime pit (0,2688,-152) ->
  waterlevel 2, watertype -4; lava -5 verified via direct field write (e1m1 has no lava
  in the scanned grid; waterlevel 7 clamps to 3).
- **View effects (Wave 11/13)**: boot `view_effects=0` (field 0), 5 idle frames 0; 30
  attack frames with the shotgun: `seq = 2 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 2 0 0 0 0 0 0 0 0
  0 0 0 0 0`, muzzle frames 1 and 17 (2/30), 2 edges, every frame `snap.view_effects ==
  edict.effects`; post-idle `0 0 0 0 0` (no latch).
- **Muzzle cleanup (Wave 13)**: boot 0 entities with bit 2 of 78; `effects = 2|8` then one
  step -> `view_effects = 8` (other bits kept); held fire 40 frames -> pulses at 1, 17, 33
  (3, never adjacent), after stop `0` immediately; monster 88 (128 in front, 240 frames):
  muzzle at 53, 107, 143, 203 (4 single-frame pulses, never adjacent), hp 100 -> 36; on
  frame 53 the snapshot entity id 88 `effects = 2`, frame 54 `effects = 0`.
- **Entity ids (Wave 12)**: e1m1 boot snapshot 78 entities, first 10 ids `8 9 11 12 13 14 15
  22 24 25`; all unique, >0, < num_edicts, ascending, live, != 1, origin == edict origin;
  viewmodel id 1; 4 more idle frames -> identical id sequence; item_shells pickup (edict
  108): count 78 -> 77, id 108 gone, every other id (incl. monster 34) unchanged and in
  the same order.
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
- Palette/BspModel: 7 unique `maps/b_*.bsp` -> 20 snapshot entities with real model bounds;
  0 placeholders; 0 item/model dprints now. If `gfx/palette.lmp` is missing the loader logs
  and leaves placeholders.
- Sound limits: no channel/voice management (engine mixes); ambient attenuation is passed
  through as QC's float (ATTN_STATIC = 3 in e1m1) rather than normalized 0..1; boot ambient
  events only exist until the first step clears `srv.sounds`; unknown samples log once and
  are skipped (no index 0 fallback).
- Animations: frames are QC-driven (10 Hz stand/walk loops, weaponframe per attack think);
  no interpolation between frames in the snapshot; map/trigger/player animations not
  separately asserted beyond monster stand + weaponframe.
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
- **Pending setmodel must not clobber setsize.** When `precache_model` and `setmodel` run in
  the same spawn, the model is not loaded yet (`model_ids[slot]==0`), so HostOps.setmodel
  writes the zero `ModelInfo(0)` box and queues `pending_setmodels`. `flush_pending` now
  re-applies real model bounds only if mins/maxs/size are still zero; a later QC `setsize`
  in the same spawn wins (C loads the model synchronously in precache, so setmodel is
  immediate). Before this fix items/monsters ended with model/placeholder bounds instead of
  their `setsize` hull -> items fell out of level and one monster was "in wall" (18/18
  grounded now).
- `HostOps.sound`/`ambientsound` get no `Vm` handle: SoundEvents record ent + zero origin and
  `unresolved_sounds`; `resolve_sound_origins(vm, srv)` runs after every `bq_exec`,
  `flush_pending` (boot), and at the end of `Game.step`. Clear sounds + unresolved list at
  the start of `Game.step`.
- **Wave 5 gaps**: no sound/teleport/hud SVC decoding beyond skip/consume; TE 12/13 map to
  QW Blood / ignored LightningBlood because the shipped progs.dat only ever emits TE 0..11
  (WinQuake cl_tent.c's TE_EXPLOSION2=12/TE_BEAM=13 shape is not implemented); TE_LIGHTNING*
  entity short is discarded; TempEnt.frame is always 0; tempent origins are the wire's
  1/8-unit quantized coords; unknown TE/SVC bytes drop that dest stream for the rest of the
  step; `multicast()` is not a q1qc builtin (the shipped progs writes to MSG_BROADCAST and
  never calls it; a mod calling builtin #82 would fail UnimplementedBuiltin, not here).
  Save: no container compression/checksum, no quicksave slot handling, stats not restored,
  load requires map+skill to match the save's boot; `pmove`/client-side state is a fresh
  `spawn_state` (engine calls `PutClientInServer`-equivalent only at boot).
- **Console gaps (Wave 6)**: no `fly`/`pause`/`say`/`name`/`status`/`kick`/`viewmodel`
  commands (multiplayer/engine-only); no hipnotic/rogue give branches (no such content);
  `give` with no value is a deliberate convenience extension (C would zero the field);
  `armor` give is an extension (not in C); engine commands return unknown; `sensitivity`/
  `invertmouse` are engine-side; messages omit C's trailing newline; C's `noclip`
  anglehack (view pitch behaviour) is client-side and not modelled.
- **Wave 7 notes**: `lightstyles` is a plain 64-slot `Vec<str>` created once at boot (no
  padding loop in `lightstyle` -> `while_push_grow` lint); style >= 64 is only counted/fx
  logged. Nothing else interprets the strings (engine's `R_AnimateLight`). `Snapshot.velocity`
  is the raw edict velocity (no interpolation, same values as edict `velocity` at frame end).
- **Wave 8 notes**: status flags are pure reads of the player edict + `srv.time` in
  `fill_snapshot` (no QC calls); `> srv.time` strict, so `finished == time` is already off.
  No engine-side tint here — the engine maps the five booleans to screen effects. Float
  literals inside string interpolations need a suffix/annotated binding (`${0.5}` fails
  untyped_literal).
- **Wave 9 notes / gaps**: `serverflags` does not survive a changelevel (`load_game_skill_parms`
  starts it at 0 as a fresh boot); `load_game_saved` does not restore messages (they are
  boot messages after load); messages are raw strings (engine must trim/print per kind;
  sprint is 3 writes of one line in the shipped progs, centerprint needs the accumulated
  text or a kind filter); `Print` during `bq_link_edict` outside `Game.step` (e.g. a direct
  touch call) lands in `messages` and is cleared at the next step start.
- Pickup test gotcha: `HostOps.droptofloor` clips entity boxes, so don't stand on an
  item's spawn spot before its `PlaceItem` think runs (t > 1.2 = 7 frames) or the item's
  droptofloor hits the player box and `Bonus item fell out of level` (dprint kind 3).
  Wait ~12 idle steps, then place the player at item origin + (0,0,24) and step: touch
  fires at LinkEdict.
- Calling failing helpers inside the refactored spawn path needs `?` on tail/return calls
  (`spawn_player_finish(...)?`, `return load_game_skill(...)?`, `bq_load_game_impl(...)?`).
- **Wave 10 gaps**: no destcolor output (engine knows the C colours; damage colour depends
  on armor>blood / armor>0 in C which we don't expose); damage trigger uses dmg_take/
  dmg_save deltas (C sends those bytes via svc_damage; there is no svc_damage message in
  this game) with a health-drop fallback, so an armor-only hit (dmg_save>0, health
  unchanged) still flashes via the dmg_save delta; bonus only triggers on `bf` stuffcmd
  (what QC sends — not on item touch directly); flash state not serialized in save_bytes;
  contents tint needs engine V_SetContentsColor (player watertype is body-based, C uses
  view-leaf contents).
- **Wave 11 notes**: `view_effects` is a raw copy (no SV_CleanupEnts equivalent in game/);
  making it "one frame" would require clearing the QC edict field at a point the engine
  can still see it (snapshot is filled after `Game.step` returns), so the edge/weaponframe
  fallback lives in the engine. Only the player's bits are new; `RenderEntity.effects`
  already existed for other edicts (also latched for monsters if QC sets them).
- **Wave 13 notes**: cleanup skips the world edict (0) like C (`e = 1..num_edicts-1`), so
  a worldspawn effects bit would not be cleared (QC never sets EF_MUZZLEFLASH on world).
  Freed slots are also masked, matching C's NEXT_EDICT walk. The old Wave 11 test that
  asserted the latch was updated to the pulse semantics.
- **Wave 12 notes**: `id` duplicates the edict index so it's equal to the edict number
  (0 never appears in `entities`; 0 is the world edict). Freed slots can be reused for a
  different entity later; changelevel/load restarts numbering. `Snapshot.viewmodel` uses
  id 1 (player) — there is no separate viewmodel id space.
- `for ... else { false }` for searched loops (lint); `Vec.truncate(n)` trims; `??` needs a
  fallback; `"${f32}"` formats; `t_bq_*` test helpers, keep names unique in package.
- Console scar: `i64` has no `.to_i32_sat()` (clamp by hand then `.to_i32()`); `u8` byte
  literals compare fine (`c >= '2' && c <= '9'`); `default_add` if-chain needs an explicit
  `: f32` annotation; a helper returning a read-borrow `str` parameter must `.clone()` it
  (`on_msg.clone()`), and nested field reads like `toks[1]` are cloned too.
- `blood test -k ... game/ui_tests.blood` from `game/` still loads the workspace when engine
  is mid-edit; a mirror workspace (`pilot`, `qc`, `game`) in /tmp works while engine breaks.
- Scoped checks while other lanes edit engine/pilot: `blood test -k "bq " game/...`,
  `blood test q1fs/phys_tests.blood q1fs/phys_box_tests.blood`, `blood lint`.
- Write* streams: decode eagerly in `write_message` with `msg_pos[d]`; incomplete records
  wait for more bytes; an unknown TE/SVC sets `msg_pos[d]` to the u64 max sentinel (any
  real buffer is shorter) so the rest of that dest is ignored until `bq_clear_msgs` resets
  it at the next step start. `msg_bufs`/`msg_pos` are created lazily on first write (len 0
  on a fresh boot; loop guards `d < msg_bufs.len() && d < 4`).
- q1qc `Vm.restore_state` takes the state by read-borrow, so it clones `strings` instead of
  moving it (`moved_read_param` check); globals/edicts/free/freetime are copied element-wise.
- Tests asserting a multi-fail function's error: a catch-all arm cannot print/inspect a
  union error (only `e => fail e` or silent) and silent catch triggers lint; match the
  expected `SaveError.Variant` arm and `e => fail e` for everything else.
- `parse_save` needs >= 8 bytes before the magic check (a 4-byte prefix is `Truncated`, not
  `BadMagic`); corrupt a real save's first u32 to test magic.
- `std.text.push_byte` requires a byte proven < 128: `d[pos + mi] & 127` satisfies the
  lint (`unsafe_text_push_byte`); `Vec<u8>` has `push_u32_le`/`put_u32_le`, floats via
  `std.f32.to_bits`/`from_bits`; no `let mut` (locales are mutable until borrowed); no
  `.to_i32_sat()` on `i64`/`u32` (use `std.u32.cast_signed` / `.to_f32()`).
- **Pusher float drift at high fps** (`bq_push_try` / `bq_push_touch_escape`): the pusher and the
  entity it carries each add `move` to their own f32 origin (lift origin ~-400..0, rider ~10), so
  a standing rider rounds differently from the pusher and drifts a few ulps per frame against its
  hull. WinQuake never runs a frame faster than 1/72 s, where the rider's gravity trace re-derives
  the contact every frame (fraction > 0, origin snapped back to the hull) and wipes the drift; at
  1000 fps the fall per frame (`g*dt*dt`) is far below DIST_EPSILON, the trace's fraction clamps
  to 0, the origin is left where the pusher's f32 addition put it, and the drift accumulates
  until the rider sits a few millionths *inside* the pusher. `bq_test_entity_position` then says
  startsolid -> `blocked` -> `plat_crush` (T_Damage + reverse) / `door_blocked` on an untouched
  lift. e1m1 *22 (under-bridge lift, the only `plat` with mins.x > 0, starts at origin z -400):
  at dt=1 ms it damaged the rider and bounced up/down near the top; 1/60, 1/200, 1/500 were fine
  (at 1/60 the 2.5-unit step is exact in f32, so the gap never leaves 0). Fix: after the blocked
  test is true only, a DIST_EPSILON nudge on one of six axes that frees the entity means
  "touching, not crushed" (`stats.pushes_touched`, and the entity stays at the nudged origin);
  anything deeper or pinned elsewhere still blocks. Do NOT "fix" this by clamping dt: `Game.step`
  runs every engine frame with no frame skipping, so a 1/72 s floor would slow time at high fps.
  Test: `bq phys lift ride no crush at high fps` (1/60, 1/200, 1/1000; hp 100, 0 blocked, plat
  reaches the top, rider still on it) + `bq phys lift crush still fires when deeply blocked`
  (player embedded in the slab: 9 crushes, `pushes_touched` 0). `absmax` is the 1-unit-expanded
  brush box (SV_LinkEdict) and is the hull-1 contact plane: a resting rider's `pz - absmax.z - 24`
  is ~0, not 1.
