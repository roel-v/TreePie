# Filesystem Watcher Auto Refresh - Overall Plan

## Strategy

Restart from the prewatcher baseline commit `0d90b1b`, which already contains the useful scan coordinator groundwork:
startup-root hardening, publishable scan state, path indexing, manual partial refresh, and cooperative superseding.

Build the retry in layers that can fail safely:

1. Add explicit watcher activation and status without changing default behavior.
2. Add dirty-state model and rendering before live auto-refresh decisions.
3. Add a low-cost watcher that records dirty signals and proves UI responsiveness under storms.
4. Add the conservative scheduler with cooldown and suppression.
5. Add cheap known-directory delete repair and only then broader partial repair behavior.

The core constraint is that filesystem events must never become direct refresh pressure. The UI should remain responsive
even when the watched root is too busy to refresh automatically.

## Phase 1: Watch Flag And Status Baseline

Goal: make watcher mode explicit and keep non-watcher behavior unchanged.

- Add `--watch` to command-line parsing.
- Preserve existing no-watch startup, picker, scan, and `F5` behavior.
- Store whether watcher mode is enabled in application state.
- Add rendered status states for:
  - watcher disabled;
  - watcher enabled but not yet started;
  - watching active root;
  - watcher unavailable;
  - dirty state;
  - cooldown;
  - suppression.
- Ensure status text can coexist with current-root and hover status.

Verification:

- Launch with and without `--watch`.
- Confirm no watcher starts without `--watch`.
- Confirm invalid startup roots and picker fallback still behave as before.
- Confirm status rendering does not suppress paint during scanning.

## Phase 2: Dirty-State Model And Rendering

Goal: represent stale scan state without rescanning.

- Add dirty metadata to cached directory state or a side index keyed by normalized directory path.
- Track direct dirty state and aggregate ancestor dirty state separately.
- Add helpers to:
  - mark a known directory dirty;
  - mark nearest known ancestor dirty for file/unknown-path events;
  - propagate aggregate dirty state to ancestors;
  - clear dirty state for a repaired subtree;
  - clear all dirty state after a full root publish.
- Render directly dirty directories with stronger styling.
- Render aggregate ancestor dirty state with subtler styling.
- Avoid layout recalculation when only dirty state changes.

Verification:

- Add debug-only triggers or internal test hooks to mark current/hovered directories dirty.
- Confirm direct and ancestor styling differ.
- Confirm navigation, hover, and manual `F5` still work.
- Confirm full root refresh clears dirty state.

## Phase 3: Low-Cost Root Watcher

Goal: receive filesystem events and turn them into dirty signals only.

- Replace the unused `FindFirstChangeNotificationW` sketch with a `ReadDirectoryChangesW` watcher service.
- Open the active root with subtree watching when `--watch` is enabled and the full root scan publishes.
- Subscribe to file name, directory name, and size changes; skip pure last-write timestamp changes.
- Keep watcher lifetime tied to root changes and app shutdown, not refresh operations.
- Copy event data off the watcher thread before posting or queuing it.
- Do not scan, repair, stop/restart the watcher, or do expensive coalescing from the UI thread.
- Convert events into dirty marks and cheap counters.
- Treat malformed batches, overflow, root loss, and generation mismatch as dirty/uncertain status requiring manual `F5`.

Verification:

- Create/delete/rename/resize files under a watched small root and confirm dirty styling appears.
- Confirm timestamp-only changes do not trigger dirty state.
- Change roots and confirm old-root events are ignored.
- Close while watching and confirm watcher resources stop cleanly.

## Phase 4: Scheduler, Cooldown, And Suppression

Goal: prevent event storms from becoming refresh storms.

- Implement scheduler states: `Idle`, `Pending`, `Refreshing`, `Cooldown`, and `Suppressed`.
- Count watcher events over a rolling window.
- Enter cooldown around `20` events in `10` seconds.
- Use stepwise backoff:
  - first cooldown requires about `30` seconds quiet time before expensive refresh can run again;
  - repeated churn requires about `2` minutes quiet time;
  - further repeated churn enters suppression.
- In cooldown:
  - allow cheap known-directory delete repair;
  - block expensive scans/partial rescans.
- In suppression:
  - stop automatic refresh work entirely;
  - continue showing dirty/stale state and status;
  - require manual `F5` to recover or refresh.
- Keep the state model compatible with a later visible resume action, but implement status-only recovery first.

Verification:

- Generate more than about `20` events in `10` seconds and confirm cooldown.
- Repeat churn and confirm the stepwise backoff reaches suppression.
- Confirm no expensive rescan chain is queued during cooldown or suppression.
- Confirm UI repaint, input handling, dirty styling/status, and manual `F5` remain usable during or after the storm.

## Phase 5: Cheap Known-Directory Delete Repair

Goal: support the main Explorer cleanup path without expensive rescans.

- Detect isolated delete events for indexed known directories.
- When scheduler state allows cheap repair:
  - remove the cached subtree;
  - subtract cached size from ancestors;
  - remove dirty/path-index entries for the subtree;
  - move current/hovered pointers to safe ancestors when needed;
  - redraw after the tree is coherent.
- Allow this repair in `Idle`, `Pending`, and `Cooldown`.
- Do not run it in `Suppressed`.
- Treat mixed, repeated, recreated, or ambiguous delete batches as dirty/uncertain and wait for manual `F5`.

Verification:

- Delete a known large directory from Explorer and confirm TreePie updates without a full rescan.
- Delete the current zoomed directory and confirm TreePie navigates to the nearest existing ancestor.
- Delete during cooldown and confirm cheap repair can still apply.
- Delete during suppression and confirm it only marks dirty/stale state.

## Phase 6: Conservative Partial Repair

Goal: reintroduce limited expensive repair only after storm behavior is stable.

- Map quiet, low-volume file and unknown child changes to nearest-known-parent subtree repair.
- Submit expensive repair only when the scheduler is not in cooldown or suppression.
- Keep one active refresh/scan at a time.
- Supersede older unfinished work cooperatively.
- Ignore stale or canceled completions.
- Clear dirty state for successfully repaired subtrees.
- Leave ambiguous rename repair for a later follow-up unless it is clearly safe.

Verification:

- In a quiet watched root, create/resize/delete files and confirm nearest-parent repair.
- Confirm a newer manual `F5` supersedes pending partial repair.
- Confirm dirty state clears only for successfully repaired subtrees.
- Confirm ambiguous rename still marks dirty and waits for manual recovery.

## Phase 7: Stress And Cleanup Pass

Goal: prove the feature is safe enough to leave behind `--watch`.

- Test busy drive roots, small roots, nested roots, removable roots where available, and network roots where available.
- Verify root disappearance, permission loss, watcher failure, shutdown, and root changes while events are pending.
- Add debug consistency checks around dirty state, parent pointers, path index entries, and current/hovered pointers.
- Tune thresholds if real behavior shows the initial `20` events in `10` seconds, `30` seconds, and `2` minutes values
  are too aggressive or too permissive.
- Update post-implementation notes with verification, deviations, and remaining risks.

Verification:

- Build Debug and Release.
- Run manual storm checks while the app is visible.
- Confirm no event storm blocks the UI thread.
- Confirm watcher failures remain status-only and manual refresh remains usable.

## File-Level Direction

- `main.cpp`: command-line flag, scheduler state, status rendering, dirty-state integration, UI messages, and scan
  coordination.
- `DirectoryNode.h/.cpp`: dirty-state support if stored on nodes, plus safe subtree mutation helpers.
- `DirectoryScanner.h/.cpp`: existing cooperative scan cancellation should remain the scan-work boundary.
- `watch.cpp` plus a header if useful: lifecycle-managed `ReadDirectoryChangesW` watcher service.
- `TreePie.vcxproj` / filters: add watcher header/source changes if new files are introduced.

Keep implementation narrow. Do not add settings UI, auto-enable behavior, a visible resume button, multi-root watching,
timestamp-only watching, symlink target canonicalization, or forced thread termination in this feature.
