# Filesystem Watcher Auto Refresh - Exploration

## Goal

Automatically refresh the current TreePie scan when files or folders under the scanned root change, without forcing a
full root rescan for common Explorer cleanup workflows.

Primary workflow:

- TreePie is open on one screen.
- Explorer or another file manager is open on another screen.
- The user identifies large space hogs in TreePie, deletes them in the file manager, and TreePie updates quickly.

## Current Context

There is an unused watcher sketch in `watch.cpp`:

- `Threadwatch` calls a `WatchDirectory1` function with a directory path.
- The sketch uses `FindFirstChangeNotificationW` for both the selected directory and drive.
- `RefreshDirectory` and `RefreshTree` only set the window title; they do not trigger a rescan.
- Watcher errors call `ExitProcess`, which is not acceptable for a UI feature.
- `main.cpp` declares `Threadwatch`, but the watcher is not wired into startup.

Manual refresh already exists: `F5` calls `startup()`, which starts a new scan through the existing background scan
path. Auto refresh should share the same scan guard and cancellation model.

The command-line-root feature now provides a stable absolute scan root using Boost.Program_options and
`std::filesystem`; watcher work should reuse that root instead of re-normalizing paths independently.

The implementation has been reset to the prewatcher baseline commit:

- `0d90b1b Filesystem watcher auto refresh phases 1-3: Prepare scan coordinator`
- This keeps the scan-state and coordinator groundwork.
- The live watcher implementation that followed this baseline is intentionally not kept in the working tree.

## Failed Approach To Avoid

The first live watcher attempt does not work well enough for drive-root scans or other high-churn roots. The concrete
failure case was scanning a drive root while a large project was building on that same drive. That can generate hundreds
or thousands of changes per minute, and the watcher/update loop overwhelmed the application. After a few seconds the
window could stop responding to messages.

Do not retry this shape:

- A live root watcher that treats event bursts as direct refresh pressure.
- A short debounce with a high storm threshold, such as waiting about `1500 ms` and only treating roughly `1000` events
  in one debounce window as exceptional.
- Stopping and recreating the watcher as part of normal refresh handling.
- Starting or queuing repeated partial/full refreshes while the filesystem is still busy.
- Letting watcher event processing, scan scheduling, or watcher shutdown do enough work on the UI thread to affect
  message responsiveness.

The failed attempt also showed that the watcher must be gated while the design is still experimental. Auto refresh
should be opt-in through a command-line flag until the storm behavior is proven on busy roots.

## Lessons Preserved From The Superseded Plans

The old requirements, overall plan, implementation phase files, and post-implementation notes were reviewed before
restart. The following reminders should survive; the old downstream files should not.

Do preserve:

- The phase 1-3 groundwork in commit `0d90b1b`: validated startup roots, publishable scan state, path indexing,
  manual partial refresh, and cooperative scan superseding are still useful prerequisites.
- `ReadDirectoryChangesW` is still the right Windows API if the design needs event path data.
- The tree model still needs atomic UI-thread publication and mutation. Partial repair remains unsafe unless path-index
  updates, parent pointers, current/hovered pointers, and size deltas stay coherent.
- Manual `F5` must remain the reliable recovery path.
- Watcher failures must remain status-only and non-fatal.
- The watcher must never call `ExitProcess`.

Do not preserve:

- Auto refresh enabled by default. It should stay behind an explicit command-line flag while experimental.
- The old `1500 ms` debounce plus `1000` events per window storm threshold. It is much too permissive for build or
  download churn.
- Treating overflow, ambiguity, or high churn as a reason to repeatedly schedule full root rescans.
- Handling event coalescing, expensive path mapping, scan scheduling, or watcher stop/join work on the UI thread.
- Stopping and recreating the watcher as routine refresh behavior.
- Deferring backoff and suppression until after the live watcher exists. Backoff is now part of the core design.
- Accepting "event eventually refreshes" as success without proving that the whole window remains responsive under
  sustained event storms.

Manual verification gaps from the failed attempt are also important. The old phase notes repeatedly left GUI behavior,
root changes, shutdown, root disappearance, and real event bursts unverified. The retry should define stress and
responsiveness checks before implementation reaches a live watcher phase.

## Resolved Decisions

- Use `ReadDirectoryChangesW`, not `FindFirstChangeNotificationW`, because partial repair needs relative path and action
  data.
- Start the next exploration from a single long-lived watcher on the active scan root, but do not stop/recreate it as
  part of normal refresh handling.
- Auto-refresh should be opt-in behind a `--watch` command-line flag until the behavior is proven.
- Try watching network and removable paths normally. If setup or runtime watching fails, show status and keep manual
  refresh available.
- Watch create, delete, rename, and file-size-relevant changes. The first implementation should subscribe to
  `FILE_NOTIFY_CHANGE_FILE_NAME`, `FILE_NOTIFY_CHANGE_DIR_NAME`, and `FILE_NOTIFY_CHANGE_SIZE`, but not
  `FILE_NOTIFY_CHANGE_LAST_WRITE`.
- Event storms need a defensive low threshold. Start cooldown at about `20` events in `10` seconds, then calibrate from
  real behavior.
- A storm should not immediately escalate to repeated full root rescans. Overflow, lost authority, or ambiguous events
  should mark state dirty and wait for manual `F5`, not trigger surprise expensive work.
- Backoff and suppression are first-class behavior, not a deferred optimization.
- Heavy churn should halt auto refresh, show clear UI status, and require user action to resume. Manual `F5` remains the
  baseline recovery action; a separate explicit resume control can be considered if the status UI needs it.
- Suppression UI starts with status text only, but the state model should allow a visible resume action later.
- Cooldown should use stepwise backoff: start with about `30` seconds quiet time, then about `2` minutes, then enter
  suppression after repeated churn.
- Ambiguous events, overflow, or uncertain scan state should mark affected state dirty and wait for manual `F5`, avoiding
  surprise full-root rescans.
- If a new scan request arrives before an earlier refresh scan finishes, cancel or supersede the older work
  cooperatively. Do not forcibly terminate scan threads.
- The newest scan/refresh request wins. Canceled scans must not publish their tree or redraw.
- The startup-root hardening from the command-line scan-root feature is a prerequisite before watcher phases begin.
- The existing phase 1-3 groundwork should remain the baseline before adding a live watcher.
- File changes should rescan the nearest known parent directory, not the whole root.
- Known directory deletion may use the cached size, remove the node immediately, propagate the size delta, and redraw.
  This cheap repair is allowed during cooldown, but not during suppression.
- If the current zoomed directory is deleted, navigate to the nearest still-existing ancestor, usually the parent.
- Watcher failures should be status-only, not modal dialogs.
- Status-only messages should use the existing rendered status text area.
- Invalid command-line scan roots must be fixed before watcher implementation starts. Bad startup roots should show a
  status/error and fall back to the folder picker instead of starting an empty scan.
- Multiple positional command-line arguments are invalid for now. Future named options can be added later.
- Watcher/index paths should be absolute normalized paths with non-root trailing separators trimmed and
  case-insensitive comparisons. Do not resolve reparse points or symlinks in the first implementation.

## API Direction

Use `ReadDirectoryChangesW` on a handle opened for the active scan root, with subtree watching enabled.

The next design should still consider one recursive watcher rather than watching the top 100 or 200 directories:

- One root watcher uses one handle and sees changes anywhere below the scan root.
- Watching only large child directories can miss deletion of the watched directory itself unless the parent/root is also
  watched.
- Per-directory watchers add handle limits, wait complexity, and bookkeeping before proving the simpler model is too
  noisy.

However, a root watcher on a busy drive must be treated as a dirty signal, not as refresh work. Events should update
cheap counters and dirty markers first. Refresh scheduling should be separately rate-limited and allowed to enter
cooldown or suppression when the root is too noisy.

The watcher event stream is not authoritative. Buffer overflow, inaccessible roots, unsupported filesystem behavior,
ambiguous rename batches, index mismatch, or event mapping failure must mark the scan state uncertain and require manual
`F5`, not surprise full-root rescans or an uncontrolled chain of rescans.

## Scan Model Needed For Partial Refresh

Keep the scanned tree as cached state, not just render input:

- Each `DirectoryNode` keeps size, parent, children, and a stable absolute full path.
- Maintain an index from canonical absolute directory path to `DirectoryNode*`.
- Scanner can scan into an existing node for one subtree instead of always replacing the entire root.
- Tree mutation helpers support removing a child subtree, replacing a child subtree, and propagating size deltas up to
  the root.
- Path index updates when subtrees are removed, replaced, or renamed.
- Partial mutations must be atomic from the UI thread's point of view.

This makes large-folder deletion cheap on the happy path: find the existing node by path, subtract its cached size from
ancestors, remove the subtree, navigate away if needed, and redraw.

## Event Handling Strategy

Process watcher events on a worker thread, but mutate the tree only on the UI/main thread:

- Watcher thread reads `FILE_NOTIFY_INFORMATION` batches and posts a custom message with copied event data.
- UI thread does only cheap state updates and invalidation. It must not run event mapping, scanning, watcher shutdown,
  or heavy coalescing work.
- Worker/coordinator code coalesces events by nearest known directory subtree.
- Use a generation token or cancellation flag checked during traversal. If a newer refresh arrives, older work exits
  cooperatively and does not publish results.
- If too many events arrive in a short window, enter cooldown or suppression instead of starting more refresh work.
- While a scan is active, incoming events only mark affected paths dirty. They do not start concurrent scan work.
- Manual refresh remains available and can clear suppression when the user explicitly asks for a current view.

Candidate coordinator states for the retry:

- `Idle`: no pending dirty paths.
- `Pending`: dirty paths exist and the system is waiting for a quiet window before refresh.
- `Refreshing`: one partial or full refresh is running; new events are remembered as dirty.
- `Cooldown`: event rate is too high; do not start expensive refresh work until the filesystem has been quieter for
  longer. Use stepwise backoff, starting around `30` seconds quiet time, then around `2` minutes.
- `Suppressed`: event rate, overflow, or repeated churn made auto refresh untrustworthy; halt auto refresh, show status,
  and wait for manual `F5`. Keep the state model compatible with a later explicit resume action.

Suggested event handling:

- Known directory delete: remove the cached subtree, subtract its size from ancestors, move current view to the nearest
  still-existing ancestor if needed, and redraw. This is cheap enough to allow during cooldown, but not suppression.
- Unknown file or directory create/delete/modify: rescan the nearest known parent directory and propagate the size delta.
- Known directory rename with paired old/new names: update the node name/path index, then optionally rescan the renamed
  subtree or parent.
- Unpaired rename, buffer overflow, root deletion, index mismatch, or mapping failure: mark the scan state uncertain
  and wait for manual `F5`.

## Dirty Directory Visualization Idea

The UI can communicate uncertainty instead of trying to refresh immediately. If the watcher knows that a directory, or
something under it, probably changed, TreePie can draw that directory lighter or otherwise visually subdued. That would
tell the user: this is the previous scanned state, but TreePie knows the size is likely stale.

This may be a better user experience during event storms:

- The UI stays responsive.
- The old scan remains useful as a navigation aid.
- Busy areas are visible as stale/dirty rather than silently wrong.
- The user can choose manual refresh when the external churn has settled.

Dirty state should propagate with two visual strengths:

- A directly affected directory gets strong dirty styling.
- Ancestors get subtler aggregate dirty styling because their total size may now be stale.
- Dirty rendering should not require layout recalculation unless the user refreshes.
- Dirty state should clear when the affected subtree is successfully rescanned or the whole root is rescanned.

## Retry Direction

The next approach should separate watching, dirty tracking, refresh scheduling, and rendering:

- Watcher lifetime is tied to the scan root, not to individual refreshes.
- Watcher events are cheap dirty signals.
- Dirty signals can update UI-visible stale state even when refresh is suppressed.
- Refresh scheduling has low storm thresholds, exponential or stepwise backoff, and a hard suppression state.
- The first cooldown threshold is about `20` events in `10` seconds; later plans should leave room to calibrate.
- Initial cooldown behavior is stepwise: about `30` seconds quiet time, then about `2` minutes, then suppression after
  repeated churn.
- Suppression does not auto-recover. The user resumes by manual `F5`; the implementation should not preclude a later
  visible resume affordance.
- The scheduler should distinguish cheap repairs from expensive scans. Known-directory delete repair can run during
  cooldown, but suppression stops automatic refresh work entirely.
- Full rescans happen deliberately through manual `F5`, not as a repeated reaction to ongoing churn or ambiguous event
  batches.
- The UI thread remains responsive even when the watched root is busy.
- Auto refresh stays behind the `--watch` command-line flag until this behavior is proven.

## Candidate Feature Shape

The old feature shape is superseded. The restart should produce new requirements and a new plan from this exploration
rather than editing the failed phase files.

Likely restart shape:

1. Define the watcher as a low-cost dirty-signal source, not a refresh trigger.
2. Define dirty state in the scan model and renderer before live refresh work.
3. Define a conservative scheduler with `Idle`, `Pending`, `Refreshing`, `Cooldown`, and `Suppressed` states.
4. Prove UI responsiveness under synthetic event storms before implementing detailed delete/rename repair.
5. Add partial repair only after dirty-state rendering and scheduler backoff behave correctly.

## Acceptance Direction

The next requirements should prioritize storm responsiveness before detailed repair behavior:

- While filesystem events arrive continuously, the window keeps repainting and responding to input.
- Dirty styling and watcher/status text appear within a bounded time during or immediately after a storm.
- Manual `F5` remains usable during or immediately after a storm.
- Sustained churn does not queue repeated expensive rescans.
- Ambiguous or overflowed event batches mark state dirty and wait for manual recovery.

## Superseded Acceptance Checks

These checks belonged to the failed implementation direction. The next exploration should replace them with acceptance
checks that prove responsiveness under event storms before proving detailed partial repair behavior.

Historical checks:

- After scanning a root, creating, deleting, or renaming a file below that root triggers one automatic refresh or partial
  repair.
- Deleting a known large directory removes it from the visualization without a full root rescan.
- Creating or modifying content under a known parent rescans only the nearest affected parent subtree.
- A burst of filesystem events coalesces into one bounded refresh operation after the debounce interval.
- More than roughly `1000` events in one debounce window falls back to a full root rescan.
- A newer refresh request cooperatively cancels or supersedes older refresh work that has not finished.
- Canceled refresh work does not publish a tree, update the index, or redraw.
- If the current view is inside a deleted subtree, the view moves to the nearest still-existing ancestor.
- Changes during an active scan do not start a concurrent scan.
- Changing the scanned root stops the old watcher and starts a watcher for the new root.
- Watch failures are visible but non-fatal; the app remains usable with manual refresh.
- Watch and refresh status uses the existing rendered status area, not modal dialogs.
- Closing the app stops watcher resources cleanly.

## Risks

- Recursive watching of large folders, filesystem roots, network shares, or removable drives can be noisy or unreliable.
- The current scan path may not be reentrant, so auto refresh must guard shared `DirectoryNode` and renderer state.
- Partial repair can corrupt the visualization if tree mutations and path-index updates are not atomic from the UI
  thread's point of view.
- Rename pairing and case-insensitive path matching need careful handling on Windows.
- Very large event bursts may make partial repair slower or riskier than a full rescan; escalation thresholds should be
  conservative.
- Frequent temp-file churn can make the UI feel unstable. The retry should make backoff, suppression, and visible dirty
  state part of the first live-watcher design instead of later hardening.
