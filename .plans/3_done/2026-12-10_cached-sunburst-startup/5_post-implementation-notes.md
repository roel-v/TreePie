# Cached startup verification — 11 December 2026

## D-drive measurements

The x64 Release benchmark opened D: with watching enabled. It sent a hover and double-click to a child segment,
confirmed the zoom through the window title, and timed live publication independently. Each database belonged to an
isolated test session. Build runs launched an actual full Release rebuild into a separate D-drive build directory.

| Workload | Snapshot | Interactive | First live verification |
| --- | --- | ---: | ---: |
| No explicit rebuild | Miss | 101.312 s | 101.218 s |
| No explicit rebuild | Hit | 5.516 s | 83.734 s |
| Release rebuild | Miss | 75.984 s | 75.922 s |
| Release rebuild | Hit | 5.719 s | 105.453 s |

Across the two workloads the median time to interaction was 5.618 s with a snapshot and 88.648 s without one.
These are individual workstation runs on a changing drive. Filesystem warmth and other activity affect verification.
During the cached rebuild run, the largest measured post-interaction window heartbeat was 32 ms. A subsequent live
update arrived at 304.641 s from launch without F5. The checkout opened from the drive snapshot in 1.484 s and its
verification finished at 1.531 s.

A single drive capture with 830,936 directory rows occupied 62,169,088 bytes with zero reusable pages after commit.
The largest observed combined database and journal size during the cached rebuild run was 128,283,184 bytes. The
first observed write transaction lasted about 5.05 s at the harness polling resolution. Keep the 512 MiB cache budget
and 1 GiB free-space floor. The cache uses a private, per-user directory on D: on this machine.

## Findings and checks

- The real rebuild exposed recurring background drive writes that could postpone refresh indefinitely. Quiet bursts
  still use the existing 30-second cooldown. Repeated storms can now defer starting the next repair for at most
  90 seconds per cooldown. Scan time is additional.
- Replacing the chart transfers disposal of the old tree and index to the background writer. Closing the window
  cancels outstanding scans, drains pending results and waits for worker exit.
- The store tests cover Unicode paths, totals above 4 GiB, subtree selection, conflicting captures, LRU pressure,
  competing writers, a process terminated inside a write transaction, read-only storage and corruption. The scanner
  tests distinguish empty, locked, canceled and missing roots.
- The desktop fixture reopened a snapshot dated January 2000, zoomed before verification, superseded an in-flight
  verification with F5, and restored the nearest surviving ancestor after a move that preserved the root total.
  Opening a descendant reused the parent snapshot. Locking that root preserved its cached chart on verification
  failure. Releasing the lock and pressing F5 recovered. These checks ran with watching disabled.
- The standard folder picker restored the D-drive snapshot. Separate instances used isolated stores for full-drive
  benchmarks. All attached drive letters were fixed local drives; live removable-media and mapped-share checks remain
  environment-dependent. Ordinary and elevated stores have separate paths and ACLs; a separate elevated UI session
  was not exercised.
- Watcher regressions passed in Debug and Release, including automatic recovery 30 seconds after a synthetic burst.
  The review-list regression covered toggles, exclusions, scrolling, zoom, rescan and Unicode clipboard output.
  Debug and Release binaries link the static vcpkg SQLite library. Neither executable imports a SQLite DLL.

## Reproducing the checks

Use an x64 Visual Studio developer shell and the project's D-drive build and temporary paths. Build the manifest
dependencies for x64-windows-static. Run tools/test-snapshot-native.ps1 for scanner and database tests.
Run tools/test-watcher.ps1 and tools/test-review-list.ps1 against the normal desktop builds.

For cached-startup measurements build TreePie.sln in Release with TargetName=TreePieCacheTest, OutDir and IntDir
under x64/CacheTest/, and ForceImportBeforeCppTargets set to the absolute path of tools/cache-test-output.targets.
This enables test-only publication timestamps and a separate cache namespace. Run tools/test-cached-replacement.ps1
for deterministic replacement and recovery. Run tools/test-cached-startup.ps1 with a fresh 32-character hexadecimal
Session, then repeat with the same Session and RequireHit. Add Build for the rebuild workload and WaitForCatchUp to
observe a later automatic publication. Benchmark snapshots can be retained between runs. The test databases used
for the recorded measurements were removed after verification.
