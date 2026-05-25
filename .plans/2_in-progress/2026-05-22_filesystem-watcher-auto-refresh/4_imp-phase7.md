# Filesystem Watcher Auto Refresh - Implementation Phase 7

## Goal

Stress-test the completed `--watch` feature, tune thresholds if needed, and document remaining limitations.

This phase is for hardening, verification, and cleanup rather than broad new behavior.

## Scope

- Exercise busy roots and failure cases.
- Add debug consistency checks where useful.
- Tune storm thresholds only if testing justifies it.
- Clean up watcher resources, posted batches, timers, and status transitions.
- Update post-implementation notes.

## Current Code To Touch

- `main.cpp`
  - Scheduler diagnostics, status cleanup, debug checks, shutdown/root-change paths.
- `DirectoryNode.h/.cpp`
  - Optional debug validation helpers if they keep checks localized.
- `watch.cpp` / watcher header
  - Stop/shutdown behavior, malformed batch handling, and resource ownership.
- `.plans/.../5_post-implementation-notes.md`
  - Verification results, deviations, and follow-up work.

## Implementation Steps

### 1. Add Debug Consistency Checks

- In `_DEBUG`, validate after publish, delete repair, subtree repair, and dirty-state operations:
  - parent pointers match child ownership;
  - indexed paths point into the published root;
  - dirty direct/aggregate state is coherent enough for rendering;
  - `g_currentDirectory` and `g_foundDirectory` point into the published root or are null;
  - indexed paths match normalized `FullPath()` values.
- Keep checks out of Release builds or cheap enough not to matter.

### 2. Exercise Failure Paths

- Root disappears or becomes inaccessible.
- Permission loss while watching.
- Watcher setup failure.
- Watcher runtime failure.
- Malformed or overflow event batch.
- Root change while a watcher batch, scheduler timer, or scan completion is pending.
- App shutdown while watching and while scan/repair work is active.

### 3. Exercise Storm Scenarios

- Generate sustained events on a small test root.
- Generate sustained events on a busy drive root, such as while a build is running.
- Confirm:
  - UI paints and processes input;
  - dirty styling/status appears;
  - manual `F5` is usable during or immediately after the storm;
  - no chain of expensive scans builds up;
  - suppression requires manual recovery.

### 4. Tune Thresholds Conservatively

- Start from:
  - cooldown threshold around `20` events in `10` seconds;
  - first quiet period around `30` seconds;
  - second quiet period around `2` minutes.
- Change thresholds only if manual testing shows they are clearly too permissive or too aggressive.
- Record any tuning in post-implementation notes.

### 5. Resource Cleanup

- Ensure watcher handles, stop events, overlapped events, scan handles, timers, and heap-owned posted batches are owned
  and released once.
- Ensure stale generation batches are deleted when ignored.
- Ensure shutdown cannot post into a destroyed window.
- Ensure root changes do not leave old watchers running.

### 6. Post-Implementation Notes

- Add or update `5_post-implementation-notes.md`.
- Include:
  - commits or phase summaries;
  - build results;
  - manual storm-test results;
  - threshold deviations;
  - known limitations;
  - recommended follow-up features, such as a visible resume action or rename repair.

### 7. Verification

- Build Debug and Release.
- Run manual tests for:
  - no `--watch`;
  - `--watch` on a small root;
  - `--watch` on a busy root;
  - root change;
  - root disappearance;
  - app shutdown during watch;
  - manual `F5` during cooldown and suppression.

## Expected End State

- `--watch` remains opt-in but is stable enough for further use.
- Event storms do not freeze the UI.
- Failures remain status-only and recover through manual refresh.
- Remaining risks and follow-ups are documented.

## Suggested Commit Subject

`Filesystem watcher auto refresh phase 7: Harden watcher stress behavior`
