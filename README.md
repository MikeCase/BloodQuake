# BloodQuake

Quake 1 engine transliterated to [Blood](https://github.com/anomalyco/blood) from id Software's
GPL WinQuake source. Engine code only. No game data is shipped or downloaded — point it at your
own Quake install (e.g. `$HOME/nvme1/SteamLibrary/steamapps/common/Quake`).

## Layout

| Path | What |
|---|---|
| `pilot/` | M0–M4 pilot: CRC, WAD2 loader, PAK filesystem, hunk arena, shims |

## Pilot scope

Source slice from `id-Software/Quake` (WinQuake): `crc.c` (80), `wad.c` (158), FS/PAK subset of
`common.c` (~750–870), hunk-only subset of `zone.c` (~250), plus ~100–150 Blood shims.

| Milestone | Status |
|---|---|
| M0 scaffold | done |
| M1 crc | done |
| M2 wad in memory | done |
| M3 fs + pak | done |
| M4 wire + report | done |

Findings and metrics: `PILOT-REPORT.md`.

## License

GPLv2-or-later. See `LICENSE`. Quake is a trademark of id Software / ZeniMax; this is an
unofficial port.
