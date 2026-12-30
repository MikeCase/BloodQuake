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
