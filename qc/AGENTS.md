This is a Blood package (`package.blood` + `.blood` files). Run `blood check`, `blood test`
and `blood lint` in `qc/` (or the workspace root) after edits.

# q1qc — Quake 1 QuakeC VM (`progs.dat`)

Library package `q1qc` (no entry point). Ported from WinQuake `pr_comp.h`, `progs.h`,
`pr_exec.c`, `pr_edict.c` (PR_LoadProgs / ED_Alloc / ED_Free) and `pr_cmds.c` (PF_*
builtins and `pr_builtin[]`).

| File | What |
|---|---|
| `progs.blood` | `Progs.parse(data)`, `Statement`/`Def`/`Function` tables, string table, name lookups |
| `vm.blood` | `Vm`: globals + edicts + call stack, `execute`, all 66 opcodes, typed field/global access |
| `builtins.blood` | `Host` callback table, builtin dispatch (`call_builtin`), pure builtins, safe defaults |
| `progs_tests.blood` | retail progs.dat counts/lookups via a minimal PACK reader; header error cases |
| `vm_tests.blood` | Mini progs.dat assembler + interpreter/builtin/error tests; real `main`/`SetNewParms`/`StartFrame`/`worldspawn` runs |

Gates: `blood test`, `blood check`, `blood lint` (zero findings).

## API in one screen

```blood
let p = Progs.parse(raw.view_of())?          // checks version 6, crc 5927, bounds, string ofs
p.function_index("worldspawn")               // Option<u64> index
p.global_index("self")                       // Option<u64> word offset (G_FLOAT offset)
p.field_offset("origin")                     // Option<u64> word offset inside the entity record
p.string_bytes(ofs) -> [u8]                  // raw bytes to NUL (Quake strings are bytes)
p.string_str(ofs) -> str                     // lossy UTF-8 copy (names/messages only)
p.num_builtins()                             // functions with first_statement < 0

let vm = Vm.new(p)                           // owns progs; copies globals; allocates 600 edicts
vm.set_host(Host { print: .Some(f), cvar: .Some(g) })   // all fields default .None
vm.set_time(10.0)                            // sv.time, mirrors the `time` global
vm.set_active(true)                          // ss_active: OP_ADDRESS to world now fails
vm.add_precached_model("maps/start.bsp")     // seed SV_SpawnServer's slot 0

let r = vm.execute(main_idx, 0, 0, [])?      // (func, self edict num, other edict num, args)
let v = vm.execute(f, 0, 0, [QcValue.Float(2.0), QcValue.Vector(vec3(1.0, 2.0, 3.0))])?
r.as_float() / r.as_vector() / r.as_edict() / r.as_string_ofs() / r.as_int()

let e = vm.spawn_edict()?                    // ED_Alloc (reuse rule below)
vm.free_edict(e)?                            // ED_Free
vm.edict_float(e, "health")?                 // typed access by field name
vm.set_edict_float(e, 10, 50.0)?             // ... or by field word offset
vm.edict_vector(e, "origin")?                // float/int/vector/string_ofs/edict/func variants
vm.global_float("time")? ; vm.set_global_edict("self", 0)? ; vm.global_vector("v_forward")?
vm.string_str(vm.fresh_string("hello"))      // append a temp string to the string table
```

`QcValue`: `.Float(f32)`, `.Vector(Vec3)`, `.String(string_t ofs)`, `.Edict(edict number)`,
`.Func(index)`, `.Raw(u32)`. `QcResult` is the 3 raw return words + `entity_size` with
`as_float/as_int/as_word/as_bool/as_vector/as_edict/as_string_ofs/as_func`.

`VmError` (Copy+Show): `BadFunction(u64)`, `BadBuiltin(u64)`, `BadOpcode(u16)`,
`BadStatement(i64)`, `BadGlobal(i64)`, `BadEdict(u64)`, `BadField(i64)`, `BadString(i64)`,
`BadAddress(i64)`, `NullFunction`, `StackOverflow`, `LocalsOverflow`, `RunawayLoop`,
`AssignmentToWorld`, `UnimplementedBuiltin(u64)`, `ScriptError`, `MissingGlobal`,
`MissingField`, `BadParm`, `TooManyArgs`, `TooManyEdicts`.

`ProgsError`: `Truncated`, `BadVersion(u32)`, `BadCrc(u32)`, `BadSection(u32)` (`SEC_*`
ids), `BadString(i64)`, `NoEntityFields`.

## Scars (blood 0.0.23 and WinQuake semantics)

- **Field operands are globals, not immediates.** `OP_LOAD_*`, `OP_ADDRESS` and
  `OP_STOREP_*` take `b` as a *global word offset*; the field offset is the runtime
  value of `globals[b]` (`b->_int` in `pr_exec.c`). QCC emits every `.field`
  reference as an `EV_FIELD` global holding the fielddef ofs (all 217 in retail
  `progs.dat` checked; e.g. global `health` = 48). Reading `st.b` directly as a field
  offset fails `worldspawn` at InitBodyQue with `BadField(201)`. `OP_STATE`'s `b` is
  the same: a global holding the `think` function value.
- **RETURN/DONE always copy 3 words** from `globals[st.a .. st.a+2]`. QCC's globals
  region has trailing slack; the Mini test assembler pads 2 zero words, and every
  mini progs must reserve words 0..27 (execute clears OFS_RETURN..27; word 0 is
  OFS_NULL). QCC always emits those; a bare synthetic progs with < 28 globals fails
  `execute` with `BadGlobal`.
- **Edict reference encoding** is `edict_number * entityfields * 4` (byte offset into
  our edict array). WinQuake's `EDICT_TO_PROG` additionally counts the C-only
  `edict_t` prefix (`pr_edict_size = entityfields*4 + sizeof(edict_t) - sizeof(entvars_t)`),
  so numeric offsets differ from C; QC only compares/stores them, and LOAD/STORE add
  the field word offset to the same base, so nothing observable depends on the value.
  `QcResult.as_edict()` divides by entity_size. World is 0.
- **`sv.edicts` model layout**: edict 0 world, slots 1..maxclients reserved clients
  (`maxclients` = 1 as in WinQuake single-player), `num_edicts` starts at
  `maxclients + 1`, all `free` flags start false (HunkAlloc zeroes them). ED_Alloc
  scans from `maxclients + 1`, reusing a freed slot only if `freetime < 2.0 ||
  time - freetime > 0.5`, else bumps `num_edicts` (MAX_EDICTS 600, `TooManyEdicts`).
  ED_Free clears model/takedamage/modelindex/colormap/skin/frame/origin/angles,
  nextthink = -1, solid = 0 and stamps `freetime = time`; health is not cleared.
- **`worldspawn` never calls `setmodel`**; the engine owns the world model. Our host
  boundary therefore leaves the world edict's model/modelindex as-is (0 in a fresh
  VM); `PF_setmodel` is exercised by mini tests and by `PutClientInServer`-style code.
- **Strings**: the table is raw bytes; comparisons (`EQ_S`/`NE_S`, `find`, precache
  lookups) are bytewise. `NE_S` returns 1.0/0.0 (C returns `strcmp`'s arbitrary
  non-zero int). Offsets are bounds-checked (`BadString`) where C would read a wild
  pointer. `PF_ftos`/`PF_vtos` append a fresh NUL-terminated string at the end of the
  string table and return its offset; C writes a global `pr_string_temp[128]` in .bss
  and returns `pr_string_temp - pr_strings` (negative, overwritten next call). Offsets
  from earlier calls stay valid here. `This` may therefore grow `progs.strings`.
- **Formatting** (`ftos`/`vtos`): `%d` when `v == (int)v`, else `%5.1f` with
  round-ties-even on the scaled value (`qc_fmt_f1`). `std.text.push_byte` needs a
  proven-ASCII byte, hence the `& 127`.
- **`error`/`objerror`**: emit `PRINT_ERROR` text (`======SERVER ERROR in <fn>:\n...`,
  `======OBJECT ERROR...`; objerror also frees self) and fail `ScriptError`.
  `PR_CheckEmptyString`/`no precache`/overflows also emit `PRINT_ERROR` then fail
  `ScriptError`; C's `Sys_Error` cases in `PF_sound`/`PF_lightstyle` become `BadParm`.
- **`random()`** uses an xorshift64 in the VM (deterministic, `(rng & 0x7fff)/32767.0`)
  instead of libc `rand()`. Tests rely on determinism only for range/difference.
- **OP_ADDRESS world guard** fires only while `state_active` (C: `sv.state ==
  ss_active`); VM starts in ss_loading so worldspawn-style writes to `self` work.
- **`changelevel`** is issued once (`changelevel_issued`), like `svs.changelevel_issued`.
  `setspawnparms` copies `spawn_parms[16]` (VM-owned Vec, embedder fills) into the
  `parm1..parm16` globals when the edict is a client (1..maxclients).
- **`movetogoal` (#67)** is WinQuake's `SV_MoveToGoal` slot: host callback receives
  (self, goal via `self.goalentity`, dist) and the VM does no physics.
- **Builtin table**: 79 slots (`pr_builtin[]` order in `pr_cmds.c`). Retail progs.dat
  uses 65 (ids 1..78 minus Fixme slots); builtin id = `-first_statement`, function
  index != builtin id (function 65 `setspawnparms` has id 78).
  Unimplemented on purpose (PF_Fixme in WinQuake): ids 5, 33, 39, 42, 50, 60..66
  (QUAKE2 only), 71 -> `UnimplementedBuiltin`; id >= 79 -> `BadBuiltin`.

## Host boundary

`Host` (builtins.blood) is 25 optional `fn(...) -> ...` fields, all default `.None`.
Not `Copy` (600 bytes; lint `large_copy_struct`). `Vm.host: Option<Host>`;
`vm.set_host(move host)` / `vm.clear_host()`. Every host-dependent builtin bumps
`vm.host_requests`; when the callback is absent it takes its safe default and bumps
`vm.host_missing`. `Host.print` kinds are `PRINT_*`; `Host.write_message` kinds are
`WRITE_*` with dest `MSG_*`; `Host.precache` kinds `PRECACHE_MODEL/SOUND`.

Pure builtins (no host, never counted): makevectors, setsize (math + fields),
spawn, remove, find, findradius, normalize, vlen, vectoyaw, vectoangles, random,
ftos, vtos, fabs, rint, floor, ceil, nextent, changeyaw, traceon/off,
precache_file(2), setspawnparms, `error`/`objerror`. `link_edict`/`unlink_edict` are
optional notifications (setorigin/setsize/remove/free_edict) and are NOT counted
when absent. Precache tables (`precache_models`/`precache_sounds`) live in the VM so
`setmodel`/`findradius`/`ambientsound` checks work without a host; a duplicate
precache returns before notifying the host.

Host-needed with safe default when absent: sound, ambientsound, particle, lightstyle,
stuffcmd, localcmd, cvar (0.0), cvar_set, setmodel (fields still updated),
precache_model/sound (tables still updated), traceline (fraction 1, endpos = v2,
normal (0,0,1), ent world), walkmove (0), droptofloor (miss), checkbottom (0),
pointcontents (0), aim (`v_forward`), checkclient (world 0), movetogoal, changelevel,
makestatic (edict still freed), Write* (dest validated first), break (no-op),
print family (bprint/sprint/centerprint/dprint/eprint/coredump; `vm.log_enabled`
captures text in `vm.log` even without a host).

## Retail progs.dat (PAK0.PAK, 413,116 bytes) — numbers tests assert

version 6, crc 5927; 20,940 statements; 2,091 functions; 4,287 global defs; 218 field
defs; 88,336 string bytes; 11,471 global words; entityfields 195 (780-byte record;
600 edicts = 468,000 bytes). 65 builtins. `main` 208, `worldspawn` 209, `StartFrame`
210, `SetChangeParms` 215, `SetNewParms` 216, `ClientKill` 226, `PutClientInServer`
229, `PlayerPreThink` 241, `PlayerPostThink` 243, `ClientConnect` 244. Globals:
self 28, other 29, world 30, time 31, v_forward 59, v_up 62, v_right 65,
trace_fraction 70, trace_endpos 71, trace_ent 78, msg_entity 81, parm1 43, parm7 49.
Fields: origin 10, angles 19, mins 33, maxs 36, size 39, solid 9, classname 28,
model 29, think 44, nextthink 46, frame 30, health 48, chain 60, flags 76, owner 95.

Actually executed (tests in `vm_tests.blood`):
- `main()`: dprint("main function\n"), 5 unique `precache_sound`, `precache_file*`
  no-ops; 6 host-dependent calls all missing; returns 0.
- `SetNewParms()`: parm1..parm9 = 4097, 100, 0, 25, 0, 0, 0, 1, 0 (BITOR on floats
  goes through integer conversion); no host needed.
- `StartFrame()` with `Host.cvar`: teamplay/skill globals get the callback's values,
  `framecount` increments each call; 2 host requests, 0 missing.
- `worldspawn()` with no host callbacks: completes (DONE at 5503), 63 sounds and 27
  models precached (slot 0 seeded as `maps/start.bsp`), InitBodyQue's 4 spawns
  build the owner ring (2.owner=3, 3.owner=4, 4.owner=5, 5.owner=2) via
  ADDRESS/STOREP_ENT/LOAD_ENT/STOREP_S, 13 lightstyles, 2 cvar_sets; 103 host
  requests / 103 missing; num_edicts 6.
- 100,000-statement runaway, 32-frame stack overflow, bad opcode, bad function,
  null call, bad edict/string/field/address, too-many-args, world assignment while
  active, ScriptError from `error`/`objerror`: all covered by mini progs tests.

## Blood 0.0.23 notes hit while writing this

- `let mut` is gone; locals are mutable. No `std.u16.cast_signed`; sign-extend via i32.
- `while true` has type `()` (cannot prove divergence) — the interpreter uses
  `loop (s: i64 = ..., runaway: i64 = ...) { ... continue(...) / break value }`, and
  `continue` works as a match-arm tail.
- In a `fails` fn a tail call still needs `?` (`v.gword(o)` as the last expression is
  `unhandled_failure`; write `v.gword(o)?`).
- `priv fn T.f` is file-local; cross-file Vm methods (e.g. `h_link`, `call_builtin`)
  must be `pub fn Vm.f`. Free `priv fn`s are package-visible (tests rely on this).
- `??` only works on Option / failing fns, not `Result` from `try`; `match` instead.
- Views: `vec.view_of()[a..]` returns a borrowed slice without `from { }`; `.slice()`
  of a field does not.
- Struct field defaults let `Host { cvar: .Some(f) }` leave the rest `.None`.
- 64-byte Copy limit: `Host` (600 B) and `Syms` (592 B) cannot keep `@derive(Copy)`;
  `match v.host { .Some(h) => ... }` still reads a non-Copy field in place.
- `std.text.push_byte` lint wants a proven-ASCII byte (`& 127`).
- Tests that read real files do `provide { std.sys.Host } { ... }` and return early
  when PAK0.PAK is absent (`t_real_progs()` in `progs_tests.blood`); mini tests need
  no provider. Test helper names are `t_*`, `Mini`, `mini_progs` to avoid the
  shared-namespace leakage scar.
- While another lane edits `pilot/`, whole-workspace `blood check` can fail on pilot
  files; `blood check progs.blood vm.blood builtins.blood progs_tests.blood
  vm_tests.blood` from `qc/` scopes the check.
