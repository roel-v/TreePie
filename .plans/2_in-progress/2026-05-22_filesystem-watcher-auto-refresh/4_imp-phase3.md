# Filesystem Watcher Auto Refresh - Implementation Phase 3

## Goal

Replace the old watcher sketch with a low-cost `ReadDirectoryChangesW` watcher that marks dirty state only.

The watcher must not start scans, repair subtrees, restart itself for refreshes, or do expensive UI-thread work.

## Scope

- Add a lifecycle-managed watcher service.
- Start it only when `--watch` is enabled and a full-root scan publishes.
- Convert event batches into dirty marks and status.
- Treat malformed/overflow/failed events as dirty/uncertain state requiring manual `F5`.
- Do not add cooldown/suppression scheduling yet, except for counters needed by phase 4.

## Current Code To Touch

- `watch.cpp`
  - Replace `FindFirstChangeNotificationW`, `RefreshDirectory`, `RefreshTree`, and `ExitProcess` behavior.
- New watcher header if useful, for example `Watcher.h`.
- `main.cpp`
  - Start/stop watcher on full-root publish, root changes, and shutdown.
  - Add custom window messages or a thread-safe queue for copied watcher batches.
  - Map copied batches to dirty-state helpers from phase 2.
- `TreePie.vcxproj` / filters
  - Add new header/source entries if a header is introduced.

## Implementation Steps

### 1. Define Watcher Batch Types

- Define owned event records that do not reference the `ReadDirectoryChangesW` buffer.
- Include:
  - watcher/root generation;
  - event action;
  - relative path;
  - flags for overflow, malformed data, or runtime failure.
- Keep allocations bounded and easy to delete when stale batches are ignored.

### 2. Implement Watcher Service

- Open the active root with `CreateFileW`:
  - `FILE_LIST_DIRECTORY`;
  - shared read/write/delete;
  - `OPEN_EXISTING`;
  - `FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED`.
- Use recursive subtree watching.
- Subscribe to:
  - `FILE_NOTIFY_CHANGE_FILE_NAME`;
  - `FILE_NOTIFY_CHANGE_DIR_NAME`;
  - `FILE_NOTIFY_CHANGE_SIZE`.
- Do not subscribe to `FILE_NOTIFY_CHANGE_LAST_WRITE`.
- Use a stop event and overlapped completion event.
- On stop, use `CancelIoEx` and bounded cleanup. Do not block the UI thread indefinitely.
- Never call `ExitProcess`.

### 3. Start And Stop Lifecycle

- Start watching after a successful full-root scan publishes and `g_watchEnabled` is true.
- Do not restart the watcher for partial repairs or ordinary event handling.
- Stop the old watcher only when:
  - the active root changes;
  - watcher mode is shutting down;
  - the app closes;
  - the watcher itself reports unrecoverable failure.
- Tag each watcher with a generation so stale old-root events are ignored.

### 4. Event Delivery

- Copy event records on the watcher thread.
- Post a custom message to the UI thread or push into a synchronized queue with a wake-up message.
- The UI thread should only:
  - validate generation;
  - enqueue or hand off the copied batch;
  - do cheap dirty/status updates.
- Expensive path mapping and coalescing must stay off the UI thread or remain strictly bounded.

### 5. Dirty Marking

- For normal file/directory actions, mark nearest known directory dirty.
- For unknown paths, mark the nearest known ancestor dirty.
- For malformed, overflow, root loss, or generation mismatch, mark root or current scan state uncertain and show status
  requiring manual `F5`.
- Do not start full rescans from watcher failures.

### 6. Verification

- Build Debug and Release.
- Launch without `--watch` and confirm no watcher starts.
- Launch with `--watch`, scan a small root, and create/delete/rename/resize files.
- Confirm dirty styling appears and no scan starts automatically.
- Confirm timestamp-only changes do not mark dirty when possible to test.
- Change roots and confirm old-root batches are ignored.
- Close while watching and confirm no posts arrive after destruction.

## Expected End State

- The app has a real low-cost root watcher behind `--watch`.
- Watcher events mark dirty state and status only.
- Event storms cannot yet start refresh storms because the watcher does not schedule refreshes.

## Suggested Commit Subject

`Filesystem watcher auto refresh phase 3: Watch root changes as dirty signals`
