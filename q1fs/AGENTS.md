This is a Blood package (`package.blood` + `.blood` files).
Run `blood guide` for syntax/laws, `blood guide std` for typed stdlib signatures, and `blood guide list` for all topics.
Run `blood check` and `blood test` after edits (both auto-sync disk).

## Scars (blood 0.0.23, from the M0–M3 transliteration)

- All `.blood` files in the package — test files included — share one namespace. A `priv` helper in
  `*_tests.blood` can silently satisfy a call in non-test code during `blood check`/`blood test`;
  `blood run` excludes test files and catches it (`unbound_name`). Don't name test helpers generically
  (`crc_bytes`, `read_u32_le`), and run the entry point once before trusting check/test.
- Signature order is `needs { ... }` before `fails { ... }`, and it propagates through every helper
  that touches filesystem capabilities.
- `@budget(...)` cannot decorate a `test` item; put it on a private wrapper fn.
- `let mut` does not exist; `/* */` comments are refused; `type` is a keyword (rename fields);
  `str` cannot hold arbitrary binary — use `std.bytes.Bytes` / `[u8]`.
- `Option` + `?` in a `fails` fn: `f()?` leaves `Option<T>`; match it, don't unwrap with `.Some(v)`.
- MemFs tests: call `make_dir_all` before writing into a subdirectory.
- Retail Quake on Linux (Steam) has uppercase `id1/PAK0.PAK` / `PAK1.PAK`; the C code probes lowercase
  `pak%i.pak`, so `Fs.add_game_dir` loads 0 packs on a case-sensitive filesystem. Pass explicit pack
  paths or make the probe case-insensitive in a real port.
