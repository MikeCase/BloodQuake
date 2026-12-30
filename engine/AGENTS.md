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
