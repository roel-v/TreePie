# Filesystem Watcher Auto Refresh - Post-Implementation Notes

## Phase 1

Implemented the `--watch` activation and status baseline without starting a live watcher.

Code changes:

- `main.cpp`
  - Added `--watch` to Boost.Program_options parsing.
  - Carried watch mode through startup-root resolution so picker fallback still preserves the flag.
  - Added `g_watchEnabled` plus a `WatcherStatus` enum for disabled, enabled-pending, active, unavailable, dirty,
    cooldown, and suppressed states.
  - Added watcher status text to the existing rendered status path.
  - Shows `watch: enabled (not active)` when the flag is set; omits watcher status when `--watch` is not set.
  - Does not start or modify any watcher thread.

Verification:

- Debug compile target passed with the installed VS 2022 `v143` toolset override:
  `MSBuild.exe TreePie.vcxproj /t:ClCompile /p:Configuration=Debug /p:Platform=x64 /p:PlatformToolset=v143 /m`
- Release compile target passed with the installed VS 2022 `v143` toolset override:
  `MSBuild.exe TreePie.vcxproj /t:ClCompile /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v143 /m`

Full build limitation:

- Full Debug and Release builds using the project configuration failed before compilation because `MSBuild.exe` was not
  on `PATH`; running the installed VS 2022 MSBuild directly then failed because the project is configured for
  `PlatformToolset=v145`, which is not installed in this environment.
- Full builds with `/p:PlatformToolset=v143` compile successfully but fail at link time because the current vcpkg
  libraries are `vc145` Boost.Program_options libraries and do not link cleanly with the `v143` toolset.

Not manually verified:

- GUI launch with `--watch`, `--watch .`, `. --watch`, invalid roots, multiple roots, and picker fallback.
- Visual status placement while the splash screen is scanning.

## Phase 2

Implemented cached dirty-directory state and renderer support without adding a live watcher or scheduler.

Code changes:

- `DirectoryNode.h/.cpp`
  - Added direct and aggregate dirty flags to each directory node.
  - Added setters/getters plus `ClearDirtyRecursive()`.
  - Clearing children now also clears aggregate dirty state because no dirty descendants remain.
- `main.cpp`
  - Added helpers to mark a directory directly dirty, mark the nearest known directory for a path, clear dirty state for
    a subtree, clear all dirty state, and recompute aggregate dirty state from descendants.
  - Recomputes aggregate dirty state after subtree replacement and known-directory delete repair.
  - Clears all dirty state after successful full-root publish.
  - Added `_DEBUG` keyboard hooks:
    - `Ctrl+Shift+D` marks the hovered directory stale, or the current directory when nothing is hovered.
    - `Ctrl+Shift+C` clears stale state under the hovered/current directory.
- `OpenGLRadialRenderer.cpp`
  - Applies a light/desaturated tint to dirty wedges.
  - Directly dirty directories use the stronger tint.
  - Aggregate-dirty ancestors use a subtler tint.
  - Hover repaint keeps precedence because dirty tint is skipped for lit repaint.

Verification:

- Debug compile target passed with the installed VS 2022 `v143` toolset override:
  `MSBuild.exe TreePie.vcxproj /t:ClCompile /p:Configuration=Debug /p:Platform=x64 /p:PlatformToolset=v143 /m`
- Release compile target passed with the installed VS 2022 `v143` toolset override:
  `MSBuild.exe TreePie.vcxproj /t:ClCompile /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v143 /m`

Full build limitation:

- Full builds are still limited by the local environment: the project is configured for `PlatformToolset=v145`, while
  the installed Visual Studio toolset is `v143`, and the current vcpkg Boost.Program_options libraries were built for
  `vc145`.

Not manually verified:

- Debug GUI interaction for `Ctrl+Shift+D` and `Ctrl+Shift+C`.
- Visual distinction between direct and aggregate dirty styling on a live tree.

## Phase 3

Implemented the guarded root watcher retry as a dirty-signal source only.

Code changes:

- `Watcher.h`
  - Added owned watcher event and batch types.
  - Added watcher lifecycle entry points: `StartDirectoryWatcher()`, `StopDirectoryWatcher()`, and
    `IsDirectoryWatcherRunning()`.
- `watch.cpp`
  - Replaced the old `FindFirstChangeNotificationW` sketch.
  - Removed `RefreshDirectory`, `RefreshTree`, and all `ExitProcess` behavior.
  - Uses one recursive `ReadDirectoryChangesW` watcher on the active root.
  - Opens the root with `FILE_LIST_DIRECTORY`, read/write/delete sharing, `OPEN_EXISTING`,
    `FILE_FLAG_BACKUP_SEMANTICS`, and `FILE_FLAG_OVERLAPPED`.
  - Watches file name, directory name, and size changes; does not subscribe to last-write timestamp changes.
  - Copies notification records into owned batches before posting to the UI thread.
  - Reports overflow, malformed data, and runtime failure as batch flags instead of mutating the tree directly.
  - Uses a stop event plus `CancelIoEx` and a bounded stop wait.
- `main.cpp`
  - Starts the watcher only after a successful full-root publish when `--watch` is enabled.
  - Does not restart the watcher for subtree refreshes, known deletes, or normal event handling.
  - Stops the watcher on shutdown and when a different published root needs a new watcher.
  - Tags watcher batches with a watcher generation and ignores stale old-root batches.
  - Handles watcher batches by marking nearest known directories dirty, marking the root dirty for uncertain events, and
    updating watcher/status text.
  - Does not start scans or automatic repairs from watcher events.
- `TreePie.vcxproj` / `.filters`
  - Added `Watcher.h` to the project.

Verification:

- Debug compile target passed with the installed VS 2022 `v143` toolset override:
  `MSBuild.exe TreePie.vcxproj /t:ClCompile /p:Configuration=Debug /p:Platform=x64 /p:PlatformToolset=v143 /m`
- Release compile target passed with the installed VS 2022 `v143` toolset override:
  `MSBuild.exe TreePie.vcxproj /t:ClCompile /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v143 /m`

Full build limitation:

- Full builds are still limited by the local `v143`/project `v145` and current vcpkg `vc145` mismatch documented in
  phase 1.

Not manually verified:

- Launch without `--watch` and confirm no watcher starts.
- Launch with `--watch`, scan a small root, and create/delete/rename/resize files.
- Confirm dirty styling appears and no scan starts automatically.
- Confirm timestamp-only changes do not mark dirty.
- Change roots and confirm old-root batches are ignored.
- Close while watching and confirm clean shutdown with no late UI posts.

## Phase 4

Implemented the conservative refresh scheduler state model for watcher event pressure.

Code changes:

- `main.cpp`
  - Added scheduler states: `Idle`, `Pending`, `Refreshing`, `Cooldown`, and `Suppressed`.
  - Added a rolling 10 second event-pressure window with a storm threshold of more than 20 events.
  - Added one scheduler timer for pending/cooldown deadlines; event batches do not create per-event timers.
  - Low-volume watcher batches enter pending state, preserve dirty styling, and then return to dirty/idle status after a
    short quiet window.
  - High-volume batches enter cooldown and collapse event handling to a root dirty mark instead of mapping every path.
  - Cooldown uses stepwise backoff:
    - first storm: about 30 seconds quiet time;
    - second storm: about 2 minutes quiet time;
    - later storm: suppression.
  - During cooldown, new low-volume events extend the quiet deadline; new storms escalate the backoff.
  - Suppression keeps marking the tree stale cheaply, shows manual `F5` recovery status, and does not start scans.
  - Successful full-root publish clears dirty state and resets scheduler cooldown/suppression state.
  - Status text now includes scheduler state such as pending, cooldown remaining time, and suppressed/manual recovery.

Verification:

- Debug compile target passed with the installed VS 2022 `v143` toolset override:
  `MSBuild.exe TreePie.vcxproj /t:ClCompile /p:Configuration=Debug /p:Platform=x64 /p:PlatformToolset=v143 /m`
- Release compile target passed with the installed VS 2022 `v143` toolset override:
  `MSBuild.exe TreePie.vcxproj /t:ClCompile /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v143 /m`

Full build limitation:

- Full builds are still limited by the local `v143`/project `v145` and current vcpkg `vc145` mismatch documented in
  phase 1.

Not manually verified:

- Generate more than 20 events in 10 seconds and confirm cooldown status.
- Repeat churn and confirm escalation to 2 minute cooldown and then suppression.
- Confirm manual `F5` remains responsive during or immediately after a storm.
- Confirm sustained churn does not queue repeated scans.

## Phase 5

Implemented the strict cheap-repair path for isolated known directory deletes.

Code changes:

- `main.cpp`
  - Added classification for isolated watcher batches containing exactly one `FILE_ACTION_REMOVED` event.
  - Confirms the removed path maps to an indexed non-root `DirectoryNode` before mutating the cached tree.
  - Rejects root deletes, unknown paths, repeated delete records, mixed create/delete/rename batches, empty paths,
    malformed/overflow/failure batches, and active scans.
  - Allows cheap cached delete repair in scheduler `Idle`, `Pending`, and `Cooldown` states.
  - Blocks cached delete repair in `Suppressed` and while scanning; those cases only mark stale state.
  - Reuses the cached delete helper to move current/hover pointers out of the removed subtree, subtract cached size from
    ancestors, sort the parent, rebuild the path index, recompute aggregate dirty state, and redraw after coherent
    state.
  - Avoids using the path-based cached-delete helper for watcher events so ambiguous or unknown deletes do not surprise
    start a full root rescan.
  - Clears a pending scheduler timer after a successful cheap repair, while preserving cooldown when repair occurs
    during cooldown.

Verification:

- Debug compile target passed with the installed VS 2022 `v143` toolset override:
  `MSBuild.exe TreePie.vcxproj /t:ClCompile /p:Configuration=Debug /p:Platform=x64 /p:PlatformToolset=v143 /m`
- Release compile target passed with the installed VS 2022 `v143` toolset override:
  `MSBuild.exe TreePie.vcxproj /t:ClCompile /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v143 /m`

Full build limitation:

- Full builds are still limited by the local `v143`/project `v145` and current vcpkg `vc145` mismatch documented in
  phase 1.

Not manually verified:

- Delete a known large directory from Explorer and confirm cached-tree removal without full rescan.
- Delete the current zoomed directory and confirm current view moves to an ancestor.
- Trigger known delete during cooldown and confirm it can apply.
- Trigger known delete during suppression and confirm it only marks dirty/status.
- Test mixed delete/recreate batches and confirm no unsafe mutation occurs.

## Phase 6

Implemented bounded automatic partial refresh for quiet watcher changes.

Code changes:

- `main.cpp`
  - Added pending partial-repair candidate tracking to the refresh scheduler.
  - Queues at most one coalesced non-root subtree repair target per quiet cycle.
  - Coalesces descendant dirty paths under an already queued ancestor.
  - Maps quiet file, new child, unknown child, and size-change events to the nearest indexed non-root parent.
  - Starts the queued subtree scan only after the pending quiet timer expires.
  - Keeps one active scan/refresh at a time by reusing the existing subtree scan request path and cooperative
    cancellation/generation checks.
  - Blocks automatic expensive repair during cooldown, suppression, active scans, root-level changes, rename events,
    overflow/malformed batches, known-directory delete ambiguity, or too many independent dirty targets.
  - Treats ambiguous or unbounded cases as dirty/manual and shows `F5` recovery status instead of starting a full root
    scan.
  - On successful subtree publish, leaves unrelated dirty state intact and returns the scheduler to idle or back to
    pending if new repair candidates arrived while the scan was running.
  - On missing/failed subtree publish, keeps stale state and manual recovery status instead of surprise-starting a full
    root rescan.

Verification:

- Debug compile target passed with the installed VS 2022 `v143` toolset override:
  `MSBuild.exe TreePie.vcxproj /t:ClCompile /p:Configuration=Debug /p:Platform=x64 /p:PlatformToolset=v143 /m`
- Release compile target passed with the installed VS 2022 `v143` toolset override:
  `MSBuild.exe TreePie.vcxproj /t:ClCompile /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v143 /m`

Full build limitation:

- Full builds are still limited by the local `v143`/project `v145` and current vcpkg `vc145` mismatch documented in
  phase 1.

Not manually verified:

- In a quiet watched root, create, resize, and delete files under a known parent and confirm nearest-parent repair.
- Confirm dirty state clears only for repaired subtrees.
- Trigger a storm and confirm expensive repair is blocked by cooldown/suppression.
- Press `F5` while a repair is pending/running and confirm manual refresh wins.
- Confirm ambiguous rename still marks dirty and waits for manual recovery.

## Phase 7

Added hardening diagnostics and cleanup checks for the completed `--watch` pipeline.

Code changes:

- `main.cpp`
  - Added `_DEBUG` tree/index consistency validation.
  - Checks parent pointers, path-index entries, index count, index keys, direct/aggregate dirty coherence, and whether
    current/hover pointers still point into the active root.
  - Runs validation after dirty clearing, watcher dirty updates, watcher runtime failure, known-directory delete repair,
    subtree publish, full publish, and debug dirty marking.
  - Runtime watcher failure now marks scheduler state uncertain and clears the scheduler timer before status/redraw.
- `watch.cpp`
  - Added a `_DEBUG` trace when watcher stop exceeds the bounded wait, making shutdown stalls visible while relying on
    generation checks to ignore stale batches.

Verification:

- Debug compile target passed with the installed VS 2022 `v143` toolset override:
  `MSBuild.exe TreePie.vcxproj /t:ClCompile /p:Configuration=Debug /p:Platform=x64 /p:PlatformToolset=v143 /m`
- Release compile target passed with the installed VS 2022 `v143` toolset override:
  `MSBuild.exe TreePie.vcxproj /t:ClCompile /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v143 /m`

Full build limitation:

- Full builds are still limited by the local `v143`/project `v145` and current vcpkg `vc145` mismatch documented in
  phase 1.

Not manually verified:

- No `--watch` launch behavior.
- `--watch` on a small root.
- `--watch` on a busy root.
- Root change while watcher batches, scheduler timer, or scan completion are pending.
- Root disappearance or permission loss while watching.
- App shutdown during watch and during scan/repair work.
- Manual `F5` during cooldown and suppression.

Known follow-up candidates:

- Add a visible resume/re-enable action for suppressed auto refresh.
- Add controlled same-parent directory rename repair after delete repair is proven stable.
- Add a small local stress-test harness for watcher events so cooldown/suppression behavior can be verified without
  manual Explorer interaction.

## Post-Phase 7 Responsiveness Fix

Followed up on a reported hang when scanning a busy build directory before the radial display appeared.

Code changes:

- `main.cpp`
  - Moved watcher startup out of `PublishScanResult()` and into `manage_WM_COMPLETE()` after the first `drawScene()`, so
    the first radial render is not blocked by watcher startup/status handling.
  - Removed the `_DEBUG` tree consistency validation and all call sites because it was not requested explicitly and was
    too expensive to keep in the interactive path.
  - Moved full-root path-index rebuilding until after the first `drawScene()`, so expensive index construction no
    longer blocks the first radial render after scan completion.

Verification:

- Debug compile target passed with the installed VS 2022 `v143` toolset override:
  `MSBuild.exe TreePie.vcxproj /t:ClCompile /p:Configuration=Debug /p:Platform=x64 /p:PlatformToolset=v143 /m`
- Release compile target passed with the installed VS 2022 `v143` toolset override:
  `MSBuild.exe TreePie.vcxproj /t:ClCompile /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v143 /m`

Still needs manual verification:

- Scan the reported busy build directory and confirm the radial display appears promptly after scan completion.
- Confirm `--watch` still starts after the first full-root render.
