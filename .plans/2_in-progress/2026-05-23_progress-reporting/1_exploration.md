# Progress Reporting - Exploration

## Context

TreePie currently scans directories on a worker thread and renders coarse status text such as scanning, refresh pending,
and watcher unavailable. Long scans can still look stalled because the UI has no indication of how much work has been
visited or whether the scanner is still making progress.

This feature should add progress reporting for scan and refresh work without weakening the existing cancellation,
publish-on-complete, watcher debounce, or cached-tree repair model.

## Initial Goal

Show meaningful progress while TreePie scans or refreshes directories.

The first version should focus on trustworthy activity reporting rather than exact percentages, because total work is
not known cheaply before scanning. Useful signals may include:

- current directory being scanned;
- directories visited;
- files visited;
- bytes accumulated so far;
- elapsed time;
- whether the scan is full-root or subtree refresh.

## Open Design Areas

- Decide whether progress is pushed from `DirectoryScanner` through callbacks, shared state, or posted UI messages.
- Decide how often progress should update to avoid flooding the UI thread.
- Decide what is safe to display while the published tree still represents the previous completed scan.
- Decide whether progress state should be part of the scan request coordinator introduced for watcher auto-refresh.
- Decide whether partial refreshes need separate progress text from full-root scans.

## Constraints

- Do not mutate the published tree during a scan just to show progress.
- Keep scanner cancellation responsive.
- Keep progress reporting non-fatal: failed progress posting must not fail the scan.
- Avoid modal dialogs or blocking UI.
- Keep manual `F5`, watcher-triggered refreshes, and startup scan behavior consistent.

## First Questions

- What status detail is most useful in practice: current path, counters, bytes, elapsed time, or a compact combination?
- Should progress be visible only in the existing OpenGL status area, or should this feature introduce a more prominent
  progress surface?
- Is approximate progress acceptable, or do we need a later two-pass option for true percentage estimates?
