# Filesystem Watcher Auto Refresh - Implementation Phase 1

## Goal

Add explicit watcher activation and status groundwork without starting a watcher or changing default TreePie behavior.

This phase should be safe to ship by itself: without `--watch`, TreePie behaves as it does at the prewatcher baseline.

## Scope

- Add `--watch` command-line parsing.
- Store watcher-enabled state.
- Add status vocabulary for future watcher states.
- Preserve startup scan, picker fallback, manual `F5`, rendering, and scan superseding behavior.
- Do not add a live watcher, dirty-state rendering, cooldown logic, or filesystem event handling.

## Current Code To Touch

- `main.cpp`
  - Startup parsing already uses Boost.Program_options and resolves startup root paths.
  - `g_scanStatus` and `CurrentStatusText()` already feed rendered status text.
  - `StartScanRequest`, `ScanRequestKind`, and `createObjects` own the current scan lifecycle.
- No `DirectoryNode`, `DirectoryScanner`, or `watch.cpp` behavior should be needed in this phase.

## Implementation Steps

### 1. Extend Startup Options

- Add a named boolean option `--watch`.
- Keep the existing positional scan-root behavior:
  - no root opens the folder picker;
  - one root is validated and normalized;
  - multiple roots remain invalid and fall back to picker.
- Ensure `--watch .` and `treepie . --watch` both work.
- Treat option parse errors as invalid startup input, consistent with existing startup-root handling.

### 2. Store Watch Mode

- Add a small global or application-state field such as `g_watchEnabled`.
- Set it during startup parsing before the first scan starts.
- Keep watcher mode independent of scan root validity; if the root falls back to the picker, the chosen root should still
  inherit `--watch`.

### 3. Add Watcher Status Vocabulary

- Add simple status helpers or state enum values for future watcher states:
  - disabled;
  - enabled but no published root yet;
  - watching active root;
  - watcher unavailable;
  - dirty;
  - cooldown;
  - suppressed.
- In this phase, only render disabled/enabled-pending status when useful.
- Keep the current-root path and hover path visible. Watch status should augment, not replace, important path text.

### 4. Preserve Paint And Scan Behavior

- Confirm `WM_PAINT` still paints while scanning.
- Confirm `F5` still routes through the existing full-root scan path.
- Do not call or modify `Threadwatch`, `WatchDirectory1`, `RefreshDirectory`, or `RefreshTree` yet.
- Do not create new worker threads.

### 5. Verification

- Build Debug and Release.
- Launch without arguments and confirm folder picker behavior is unchanged.
- Launch with a valid path and without `--watch`; confirm no watcher status implies active watching.
- Launch with `--watch` and a valid path; confirm watcher mode status appears after startup but no watcher starts yet.
- Launch with `--watch .`; confirm the displayed scan root is absolute.
- Launch with invalid startup paths and multiple positional roots; confirm picker fallback still works.
- Press `F5` and confirm it performs a full active-root rescan.

## Expected End State

- `--watch` is parsed and stored.
- Default behavior is unchanged when `--watch` is omitted.
- Status rendering has a place for watcher state.
- No live filesystem watching exists yet.

## Suggested Commit Subject

`Filesystem watcher auto refresh phase 1: Add watch flag and status baseline`
