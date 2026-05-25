# Filesystem Watcher Auto Refresh - Requirements

## Scope

TreePie should optionally watch the active scanned root and keep the UI useful when files or directories change outside
the application. The feature is primarily for the workflow where TreePie is open beside Explorer and the user deletes
large folders from the file manager.

This retry deliberately prioritizes responsiveness and visible stale-state reporting over aggressive automatic rescans.
The failed design treated filesystem events as direct refresh pressure and overwhelmed the UI on busy roots. That must
not recur.

## Activation And Lifecycle

- Auto refresh is opt-in through the `--watch` command-line flag.
- Without `--watch`, TreePie behavior remains manual: scan startup root or picker selection, and refresh with `F5`.
- With `--watch`, TreePie starts watching only after a successful root scan publishes.
- Watcher lifetime is tied to the active scan root, not to individual refreshes.
- Changing the scanned root stops tracking the old root and starts tracking the new published root when `--watch` is on.
- Closing TreePie releases watcher resources cleanly.
- Watcher setup/runtime failures are non-fatal and shown as rendered status, not modal dialogs.
- The watcher must never call `ExitProcess`.

## Event Coverage

- Use `ReadDirectoryChangesW` for Windows filesystem change notifications.
- Start from one long-lived recursive watcher on the active scan root.
- Watch file name, directory name, and file-size-relevant changes.
- Do not subscribe to pure last-write timestamp churn in the first implementation.
- Try local, removable, network, and drive-root paths normally.
- Treat watcher events as dirty signals, not as authoritative model changes.
- Buffer overflow, malformed events, ambiguous renames, index mismatches, root loss, or unmappable paths mark state dirty
  and wait for manual `F5`.

## Responsiveness

- The UI thread must remain responsive while a watched root is busy.
- Watcher event handling must not perform expensive path mapping, scan scheduling, scanning, watcher stop/join, or heavy
  coalescing work on the UI thread.
- During sustained filesystem churn, the window must continue repainting and responding to input.
- Dirty styling and watcher/status text should appear within a bounded time during or immediately after a storm.
- Manual `F5` must remain usable during or immediately after a storm.
- Sustained churn must not queue repeated expensive rescans.

## Dirty State

- Watcher events mark affected directories dirty in cached scan state.
- Directly affected directories get strong dirty styling.
- Ancestors get subtler aggregate dirty styling because their displayed total size may also be stale.
- Dirty rendering must not require layout recalculation by itself.
- Dirty state clears when the affected subtree is successfully repaired or the full root is manually refreshed.
- Unknown or ambiguous dirty state should be visible rather than silently hidden.

## Scheduler States

- The refresh scheduler has at least these conceptual states:
  - `Idle`: no pending dirty paths.
  - `Pending`: dirty paths exist and the scheduler is waiting for a quiet window.
  - `Refreshing`: one repair or scan is active; new events only mark more dirty state.
  - `Cooldown`: the event rate is too high for expensive refresh work.
  - `Suppressed`: auto refresh is halted because the event stream is not trustworthy or churn repeated too often.
- The first cooldown threshold is about `20` events in `10` seconds.
- Cooldown uses stepwise backoff: about `30` seconds quiet time, then about `2` minutes quiet time, then suppression
  after repeated churn.
- Suppression does not recover automatically.
- In suppression, status text explains that auto refresh paused and manual `F5` is required to resume/update.
- The state model should allow a later visible resume action, but the first implementation may use status text only.

## Refresh And Repair Behavior

- Manual `F5` remains the reliable recovery path and can refresh after suppression or uncertain dirty state.
- Expensive refresh work must not run concurrently with another scan/refresh.
- Newer scan/refresh requests supersede older unfinished work cooperatively.
- Canceled or stale work must not publish a tree, mutate the path index, or redraw stale results.
- File changes should prefer nearest-known-parent subtree repair when the scheduler allows expensive work.
- Unknown file or directory changes that cannot be mapped safely mark dirty and wait for manual recovery.
- Known directory delete repair is considered cheap:
  - it may remove the cached subtree, subtract cached size from ancestors, and redraw;
  - it is allowed during cooldown;
  - it is not allowed during suppression.
- If the current zoomed directory is deleted by a known-directory delete repair, TreePie navigates to the nearest
  still-existing ancestor.
- Known directory rename repair may be added after dirty-state and scheduler behavior are stable.
- Ambiguous or unpaired renames mark state dirty and wait for manual `F5`.

## Cached Tree Requirements

- The scanned tree remains cached application state, not only renderer input.
- Directory nodes need enough stable state for dirty marking and partial repair: size, parent, children, and absolute
  full path.
- Maintain a case-insensitive path index for known directories.
- Path keys are normalized absolute paths with non-root trailing separators trimmed.
- Reparse-point and symlink target resolution are out of scope for the first implementation.
- Tree mutations and dirty-state changes must be atomic from the UI perspective.

## Status And User Communication

- Render watcher state, cooldown, suppression, dirty-state, and failure messages in the existing status area.
- Do not show modal dialogs for normal watcher setup/runtime failure, cooldown, suppression, or dirty state.
- Suppression status should make clear that the displayed tree is stale and that `F5` is the manual recovery action.
- Dirty styling should complement status text, not replace it.

## Acceptance Checks

- Launch without `--watch`; no watcher starts and manual scan/refresh behavior is unchanged.
- Launch with `--watch`; the watcher starts after a successful root scan publishes.
- Create/delete/rename/resize activity below a watched root marks affected directories dirty without blocking the UI.
- A synthetic storm above about `20` events in `10` seconds enters cooldown instead of starting repeated rescans.
- Repeated churn reaches suppression, shows status, and stops automatic expensive refresh work.
- During a sustained storm, the window keeps repainting and responding to input.
- During or immediately after a storm, dirty styling/status appears and manual `F5` remains usable.
- Buffer overflow, malformed events, ambiguous rename, root loss, or index mismatch marks state dirty and waits for
  manual `F5`; it does not surprise-start a full root rescan.
- A known directory delete can update the cached tree during cooldown, but not during suppression.
- Closing the app while watching does not leak watcher handles or post into a destroyed window.

## Out Of Scope

- Auto refresh enabled by default.
- Settings UI for configuring watcher behavior.
- A visible resume button in the first implementation, although the state model should allow one later.
- Watching only the largest directories instead of one root watcher.
- Pure last-write timestamp watching.
- Multiple active scan roots.
- Reparse-point or symlink target canonicalization.
- Forced scan thread termination.
