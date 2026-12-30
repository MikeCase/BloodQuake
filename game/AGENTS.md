This is a Blood package (`package.blood` + `.blood` files). Run `blood check`, `blood test`
and `blood lint` in `game/` or the workspace root after edits.

# bqgame — server boot, HostOps, entity spawn, snapshot

Library package `bqgame` (no entry point), depends on `q1fs` (pilot) + `q1qc` (VM).
Wave 1 slice: load `progs.dat` + `maps/<map>.bsp` from a Quake id1 dir or single
PAK, run `SV_SpawnServer` + `ED_LoadFromFile` + the connect/spawn sequence headless,
expose the `HostOps` implementation, fill a `Snapshot`. No GL, no physics, no frame loop yet.

| File | What |
|---|---|
| `fields.blood` | `Fields` (77 entvars field word offsets), `G` (global word offsets incl. `parm1..16`), `Funcs` (indices for `main`, `StartFrame`, `ClientConnect`, `PutClientInServer`, ...), `FieldsError`, typed offset accessors, `bq_vec`/`bq_arr`/`bq_parse_f32` |
| `server.blood` | `Cvars`, `ServerState`, `Stats`, `PendingModel`/`PendingSetModel`, `Server`, `impl q1qc.HostOps for Server`, `Server.model_for_modelindex`, `flush_models`/`flush_pending`, `open_fs`/`load_packs_into`/`is_pak_path` |
| `spawn.blood` | `Game { vm, srv }`, `EntLexer` (COM_Parse), `bq_ed_new_string`, `bq_parse_vec3`, `load_entities` (ED_LoadFromFile/ED_ParseEdict), `spawn_player`, `load_game`, `fill_snapshot` / `Game.fill_snapshot` |
| `snapshot.blood` | frozen contracts: `RenderEntity`, `ViewState`, `Cmd`, `Snapshot` |
| `boot_tests.blood` | cvars + lexer/parser unit tests; real-data e1m1 boot (dir target, single-pak target, snapshot/trace/pointcontents) |

Gates: `blood test` (131 pass in workspace), `blood check`, `blood lint` (0 findings).

## API in one screen

```blood
let game = load_game(id1_or_pak_path, "e1m1")?   // needs { std.sys.Fs, std.sys.Stdio }
game.vm                                           // q1qc.Vm (owned)
game.srv                                          // Server (owned; fs, models, phys, ...)
let snap = Snapshot.empty()
game.fill_snapshot(mut snap)                      // or fill_snapshot(game.vm, game.srv, mut snap)

// next lane (run_frame / physics): always drain queued host work after execute
let fi = game.srv.funcs.start_frame
let _ = game.vm.execute(mut game.srv, fi, 0, 0, [])?
flush_pending(mut game.vm, mut game.srv)          // loads queued models + writes setmodel mins/maxs/size
```

- `Server.models: q1fs.ModelStore` is owned by `Server`; engine reads `game.srv.models`
  and `game.srv.model_for_modelindex(edict.modelindex)`.
- `Server.fs: q1fs.Fs`, `Server.phys: q1fs.PhysWorld` (BSP + brush list; `brushes` is
  empty until the physics lane links `SOLID_BSP` entities), `Server.cvars`, `Server.fields`,
  `Server.g`, `Server.funcs`, `Server.model_precache`/`model_ids`, `Server.sound_precache`,
  `Server.map_name`/`map_path`, `Server.time` (1.0), `Server.state`, `Server.faulted`,
  `Server.world_ok`, `Server.stats`, `Server.log` (prints, trailing `\n` stripped),
  `Server.fx` (sound/ambient/particle/lightstyle/stuffcmd/localcmd/makestring/write lines),
  `Server.missing_ops` (one entry per unimplemented callback, e.g. `"droptofloor"`),
  `Server.spawn_parms`, `Server.pending_changelevel`, `Server.solid_list` (placeholder).
- `Cvars`: skill 1, deathmatch 0, coop 0, teamplay 0, nomonsters 0, sv_gravity 800,
  sv_friction 4, sv_stopspeed 100, sv_accelerate 10, sv_maxspeed 320, sv_waterfriction 1,
  sv_wateraccelerate 10, sv_idealpitchscale 0.8, sv_nostep 0. `get(name) -> Option<f32>`,
  `set(name, v) -> bool` (if-chains; str literal patterns are not used).
- `load_game` fails `{ q1fs.FsError, q1fs.HunkError, q1fs.BspError, q1qc.ProgsError,
  q1qc.VmError, std.sys.IoError, FieldsError, LoadError }` and needs `{ std.sys.Fs,
  std.sys.Stdio }` (ModelStore.load_named uses Stdio). `LoadError`: `NoPacks`,
  `MissingProgs`, `WorldSpawnFailed`.

## HostOps status (boot e1m1 requests shown)

| Callback | Behaviour |
|---|---|
| `print` | append stripped text to `log`, `stats.prints` (e1m1 boot: 2 lines, from `ClientConnect` bprint) |
| `cvar` / `cvar_set` | Cvars; unknown name logged to `fx`, `cvar` returns 0.0 (boot: 1 `cvar_set`, 0 `cvar`) |
| `precache` | MODEL: push name to `model_precache`/`model_ids` (0) + queue `pending_models`; SOUND: push `sound_precache` (boot: 42 models, 103 sounds) |
| `setmodel` | exact-name slot match in `model_precache`; queue `pending_setmodels`; flush writes mins/maxs/size from `ModelStore.info` (boot: 105) |
| `trace` | real world-only `q1fs.sv_move` point hull (MOVE_NOMONSTERS/MOVE_NORMAL, passent `Some(ent)`), converts `Trace -> TraceResult` (boot: 0) |
| `pointcontents` | real `q1fs.point_contents` (boot: 0) |
| `sound`/`ambientsound`/`particle`/`lightstyle` | fx lines + counters (boot: 0 sound, 0 particle, 14 ambient, 22 lightstyle) |
| `stuffcmd`/`localcmd`/`write_message`/`makestatic`/`on_break`/`changelevel` | fx line + counter; `changelevel` sets `pending_changelevel` (boot: 0 calls) |
| `link_edict`/`unlink_edict` | counters only (boot: 102/181) |
| `droptofloor`, `checkbottom`, `walkmove`, `movetogoal`, `aim` | logged as unimplemented (`missing_ops`, `stats.unimplemented`, one fx line), safe defaults (boot: 1 `droptofloor` only) |
| `checkclient` | 0; logged as unimplemented only while Active |

## Scars (blood 0.0.23)

- **HostOps methods cannot declare `needs`.** A trait impl method that calls anything
  needing `std.sys.Fs`/`Stdio` is refused (`service_wiring`). `ModelStore.load_named`
  needs both, so `precache`/`setmodel` only queue; `flush_pending` (a plain `pub fn`
  with `needs`) drains after each `vm.execute`. Call it after every execute that may
  precache/setmodel — not just at boot.
- **No Vm handle inside HostOps.** `SetMinMaxSize`/`modelindex` writes happen in
  `flush_pending`; the VM itself already wrote `modelindex` in `PF_setmodel`.
- **Modelindex convention differs from C's 1-based `sv.model_precache`.** `model_precache`
  / `model_ids` mirror `vm.precache_models` index for index: slot 0 = world map
  (`maps/e1m1.bsp`), slots 1..57 = `*1..*57`, then precached models (player.mdl = 58).
  The VM writes that index into `edict.modelindex`; `model_for_modelindex(idx)` is the
  only mapping the engine needs. World edict has `modelindex = 0`. `0` also means
  "no model" for snapshot filtering; a non-world entity with the world map as its model
  cannot happen in practice.
- **Player view angles are 0 at boot**: `PutClientInServer` sets `angles` (0,90,0) and
  `fixangle`; `v_angle` is only set from the first `Cmd` (next lane).
- **Entities that free themselves**: e1m1 has 190 `light` entities; 181 inert ones call
  `remove(self)` during spawn (unlink count 181), leaving 9 targeted lights. 33 entities
  are inhibited by `spawnflags & SPAWNFLAG_NOT_MEDIUM` (skill 1). 369 parsed -> 336
  spawned -> 162 live edicts -> 78 snapshot entities (29 brush submodel entities,
  29 alias, 20 `maps/b_*.bsp` pickups left as ModelStore kind-0 placeholders with ±16
  bounds because ModelStore has no standalone-BSP loader; engine next lane should know).
- **QC never precaches `progs/s_light.spr`**; `light_fluoro`/`light_fluorospark` are
  non-displayed lights (their engine-side sprite mapping in R4b was a classname hack).
  Snapshot has 0 sprites on e1m1.
- **`ED_ParseEdict` details mirrored**: `angle` -> `angles` as `"0 <v> 0"`; `light` ->
  `light_lev`; trailing spaces trimmed; `_`-prefixed keys dropped; `ED_NewString`
  unescapes `\n` and turns `\x` into `\` (dropping x); vectors split on single spaces;
  `EV_ENTITY` numbers -> `set_edict_edict`; `EV_FUNCTION` -> `function_index` (missing
  logged + faulted); other types logged. Spawn-time `VmError` is logged, sets
  `faulted`, increments `stats.spawn_failed`, and the load continues; only worldspawn
  failing fails the load (`LoadError.WorldSpawnFailed`).
- **`PutClientInServer` uses `modelindex_*` globals** read right after `setmodel`; the
  VM's own 0-based index is consistent because the host does not rewrite `modelindex`.
- `Stats` is 240 bytes -> keep it non-Copy. `Cvars` and `LoadError` are Copy
  (`LoadError` holds no str; `FieldsError` does, so Show only).
- blood str: `let mut` banned; `fails` after `needs`; `str.push`/`push_u64` build
  strings; `s.slice.clone()` owns a view; `"${f32}"` formats floats in fx lines;
  `std.num.parse_f64` returns f64 (`?? 0.0`, `.to_f32()`).
- `ModelStore.load_brush_world(bsp)` borrows the BSP; `PhysWorld.new(move bsp)` takes
  it, so grab `bsp.entities`, submodel mins/maxs/count and the submodel ids first.
- `open_fs` probes both `pakN.pak` and `PAKN.PAK` (retail Linux has uppercase);
  `Fs.add_game_dir` alone loads 0 packs there.
- Other lanes editing `pilot/`/`qc/` can transiently break whole-workspace check/test;
  scoped `blood check` / `blood test -k "bq " game/boot_tests.blood` still works.
