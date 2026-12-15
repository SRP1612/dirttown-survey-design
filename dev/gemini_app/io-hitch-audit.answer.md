# `survey_design` Audit Report (`5caaabc`)

- **Repository**: `survey_design`
- **Commit**: `5caaabc`
- **Bundle timestamp**: `2026-12-15 10:08`
- **Packets covered**: `io-hitch-audit`, `untested-features-review`

## Packet 1: `io-hitch-audit`

### High-impact frame-thread synchronous I/O

| Area | Location | Blocking Work on Frame Thread |
| :--- | :--- | :--- |
| Original-ground save | `mod/src/survey_design.cpp:2524-2525`, `mod/src/eg.h:38-40`, `mod/src/eg.h:562-626` | `StepEg` calls `eg::Save` synchronously inside `Update`, writing up to 4001x4001 floats (~64 MB) in 64 KB chunks with CRC-32 and `MoveFileExW`. |
| Original-ground load | `mod/src/survey_design.cpp:2454-2474`, `mod/src/survey_design.cpp:2485` | `LoadEg` reads up to ~64 MB synchronously with CRC-32, `EgIdRead`/`EgIdWrite`, and `FileHash` on site load/change and inside `StartEg`. |
| Original-ground retake backup | `mod/src/survey_design.cpp:2509-2510` | `StartEg` calls `CopyFileW` synchronously on up to ~64 MB to create `.dteg.bak`. |
| Import folder scan | `mod/src/survey_design.cpp:2041-2084`, `mod/src/survey_design.cpp:2007-2014` | `ScanImports` enumerates `ImportDir()`, reads and parses up to 200 `.dtdesign` / `.sticks.csv` files (up to 8 MB each via `ReadShareFile`), and runs `FitHere` synchronously when opening IMPORT. |
| Design export | `mod/src/survey_design.cpp:1625-1735` | `ExportDesign` synchronously writes `.xml`, `.csv`, `.sticks.csv`, `run_info.txt`, and `.dtdesign` plus `FileHash` and `PrepareFolders` (only the original-ground survey grid uses `WriteAsync` at `1734`). |
| Legacy folder migration | `mod/src/survey_design.cpp:1753-1806`, `mod/src/survey_design.cpp:1827-1872`, `mod/src/survey_design.cpp:4047` | `MoveFromModFolder` / `MoveFromDocuments` / `CopyTree` synchronously copy whole directory trees (including `.dteg` files) on `OnFrame`. |
| Explorer launch | `mod/src/survey_design.cpp:1873-1878`, `mod/src/survey_design.cpp:2141`, `mod/src/survey_design.cpp:3653` | `OpenFolder` calls `ShellExecuteW` synchronously on the frame thread (can block 50-500+ ms on Explorer/COM initialization). |

### Periodic frame-thread polling and syscall churn

- **Duplicate log polling (`SiteLoads` + `FollowSave` + site-change retry)**:
  - `SiteLoads` (`mod/src/survey_design.cpp:262-290`) runs every 500 ms and calls `NewestLog()`, which runs `NewestLogScan` (`mod/src/survey_design.cpp:166-182`) every 2 s with nested `FindFirstFileW` walks over `%APPDATA%\Dirt Town\*\log\run.*.log`.
  - `FollowSave` (`mod/src/survey_design.cpp:1575-1619`) independently runs every 2 s, calls `NewestLog()` and `GetFileAttributesExW`, and on any size/mtime change calls `ReadSite` -> `WithLogText` (`mod/src/survey_design.cpp:198-216`), re-opening and re-reading the log.
  - For 30 s after a site load, `Update` (`mod/src/survey_design.cpp:2599-2603`) also calls `ReadSite` every 2 s.
- **Per-frame `VirtualQuery` in `AreasAt`**: `Readable` (`mod/src/survey_design.cpp:810`) calls `VirtualQuery`, and `AreasAt` invokes it for every non-empty stick area (`mod/src/survey_design.cpp:830`) on every live-stick read (`Update` every frame, plus `StickCount` / `StickPtr` helpers).
- **Non-live 1 s design reload loop**: When `!g_live`, `Update` (`mod/src/survey_design.cpp:2651-2666`) calls `GetFileAttributesExW` every 1 s and synchronously reloads the save/design file (`stake::LoadSticks` / `stake::Load`) on the frame thread.
- **Per-event flush in background evidence writer**: `mod/src/evidence.h:156` calls `out.flush()` inside the per-event loop rather than once per drained batch, amplifying write syscalls during bursty playtest logging. (Frame-thread `evidence::Record` at `mod/src/evidence.h:190` only holds `q.lock` briefly while `Drain` writes outside the lock.)

### Hitch-accounting and `costs.io` instrumentation gaps

- **Double-counted I/O in `Window::Add`**: `mod/src/session_stats.h:43` computes `spikeMod += u + d + frameIo;`, even though every `session::Timer{session::costs.io}` runs inside `Update` (`u`) or `Draw` (`d`) (documented at `mod/src/session_stats.h:17`). By contrast, `Hitches::Record` (`mod/src/session_stats.h:90`) correctly computes `mod = update + draw`.
- **Uninstrumented frame-thread I/O paths (invisible in `costs.io`)**:
  - `SaveStretches` (`mod/src/survey_design.cpp:1488-1493`) and `LoadStretches` (`mod/src/survey_design.cpp:1494-1497`) lack `session::Timer{session::costs.io}` (unlike `SaveRadii` at `1478` and `SaveBank` at `1506`), even though `SaveStretches` runs `MakeDir` x3 + `fopen`/`fwrite`/`MoveFileExW` on `MarkEdited` (`2697`), `PruneBends` (`1544`), and `GradeHeights` (`1141`).
  - `StartEg` `.bak` copy (`2509-2510`), `ScanImports` (`2041-2084`), `ExportDesign` (`1625-1735`), `MoveFromModFolder` / `MoveFromDocuments` (`1753-1872`), `OpenFolder` (`1873-1878`), the 30 s `ReadSite` retry (`2599-2603`), the non-live reload (`2651-2666`), and `mpown::Load`/`Save` (`mod/src/mpowner.h:182-218`, billed to `costs.mp` plus `MakeDir`/`CopyFileW` in `mpown::g_paths.file` at `mod/src/survey_design.cpp:4253-4260`).

### Recommended remediation order

1. Fix `spikeMod += u + d;` in `mod/src/session_stats.h:43` and wrap `SaveStretches`, `LoadStretches`, `ScanImports`, `ExportDesign`, `StartEg` backup, and `OpenFolder` with `session::Timer{session::costs.io}` so hitch attribution is accurate.
2. Move `eg::Save`, `eg::Load`, `.bak` copy, `ScanImports`, and `ExportDesign` off the frame thread onto a background worker with atomic handoff, and dispatch `OpenFolder` on a detached thread.
3. Unify `SiteLoads` and `FollowSave` onto a single incremental log reader so the game log is only scanned and tailed once.

