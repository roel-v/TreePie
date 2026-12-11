# Regroup TreePie around the lifetime of the displayed directory tree

TreePie can show a cached tree, verify it in the background, and repair individual branches while the user is
exploring. A single repair can affect directory totals, the path index, the viewed folder, hover pointers, cached
chart geometry, and pending disk writes. Today the window procedure and its helpers coordinate those updates.
The clearest user-facing goal is for someone exploring a folder to be able to stay there while its ancestor refreshes.

This exploration records the December 11 source audit, including the in-app watch toggle in the working tree.
The audit traced startup, cached verification, live refresh, navigation, rendering, and shutdown. It did not time
those operations or reproduce the navigation discrepancy interactively.

## Phase 1. Make subtree publication a complete model operation

`DirectoryModel::ReplaceSubtree` and `RemoveSubtree` maintain ownership, the path index, and dirty ancestors.
Their callers in `main.cpp` separately propagate size deltas, sort siblings, repair navigation and hover pointers,
and invalidate the renderer. Adding another caller requires knowing that whole sequence.

There is already a difference between the two refresh paths. Full publication restores the viewed folder by path
and falls back to its nearest surviving ancestor. Partial publication of an ancestor selects the replacement subtree
root even when the folder being viewed survives. For example, someone viewing `Projects/Atlas` can land at
`Projects` after a refresh of `Projects`.

Let the model complete each mutation with its index, totals, ordering, and dirty state consistent. At publication,
navigation should capture the viewed path and restore the nearest surviving folder using the same rule for full and
partial refreshes. Invalidate the renderer once per published change. If the pointer rests on the chart, hit-test
its current position against the new layout, even if the mouse has not moved. If it rests on a review row, preview
that row's path if it still exists. If it disappeared, retain the review entry and clear its chart highlight.
Resolve paths at publication time so ordinary mouse movement keeps its cached hit test.

Source entry points: `DirectoryModel.cpp`, `ApplyKnownDirectoryDelete`, and `PublishScanResult`.

## Phase 2. Give the active root one scan session

In `main.cpp`, both paint and resize can call `startup()`, which draws the splash and may initiate the first scan.
`createObjects` can deliver two results for one request: a cached tree followed by a live one. While verification
runs, the watcher accumulates changes. The window then decides whether to accept the result, publish the tree,
submit a snapshot, consume the pending watcher batch, and update the refresh scheduler. During shutdown the window
also stops the watcher, cancels scans, drains posted results, and joins workers before releasing graphics resources.

Introduce a scan session whose lifetime follows the **opened root**, including time spent zoomed into descendants.
Give it ownership of the existing scan coordinator, watcher, and scheduler. Its entry points should correspond to
opening a root, rescanning, pausing or resuming watch, accepting results, handling a timer, and closing. The window
can continue delivering Win32 messages and timers. An explicit open action starts the scan so paint only draws.

Preserve the ordering that makes the current implementation work:

- Workers build private trees. Publication of an accepted tree happens on the UI thread.
- Cached publication leaves verification running. Superseded scan generations and stale watcher batches are ignored.
- The watcher subscribes before live enumeration. Changes during verification are reconciled after publication.
- Pausing releases the watch and resets scheduled automatic refreshes. A scan already in flight can finish.
  F5 remains available while paused. Resuming watches and verifies the opened root, even when viewing a descendant.
- If live verification fails after cached publication, keep the displayed tree interactive, report the failure,
  and allow an F5 retry. The cached capture time remains associated with that tree until live replacement.
- Closing stops delivery and accounts for already-posted results before their owners disappear.

Source entry points: `StartScanRequest`, `HandleWatcherBatch`, `manage_WM_COMPLETE`, and `WM_DESTROY` in
`main.cpp`, plus `ScanCoordinator.cpp`, `WatchCoordinator.cpp`, `watch.cpp`, and `RefreshScheduler.cpp`.

## Phase 3. Keep view geometry with the radial layout

`RadialLayout` already stores visible sectors in traversal order and indexes them by ring for hit testing.
Building the layout also writes angle, sweep, and depth into each visible `DirectoryNode`. Lookup reads those fields
back, and double-click navigation uses node depth to recognize the hub. Hovering a review entry can prepare a layout
from a different root. A node's geometry therefore describes the most recently prepared view.

Keep angle and depth in the layout. Have a hit identify the hub or the selected sector directly. Preserve the cached
textures, glow geometry, and ring index that make hover responsive. A review preview should be able to choose its
display root without rewriting the directory tree or changing the user's actual navigation position.

The same boundary applies to the scene: it currently initializes navigation, resolves a list preview, sets the
window title, resizes the viewport, and paints. Let the window handle input and title updates, navigation own the
viewed folder, and the scene render the resolved view. Keep the existing OpenGL rendering stack.

Source entry points: `RadialLayout::AddSector`, `RadialLayout::IndexOf`, `OpenGLRadialRenderer::PreviewRoot`,
`DrawTreePieScene`, and the double-click handler in `MainWndProc`.

## Phase 4. Distinguish snapshot writes from retiring old trees

`SnapshotWrite` can represent a database save, an LRU access update, or disposal of a retired tree and index.
The writer thread deliberately destroys old trees away from the UI thread. When a queued capture is superseded,
its token is cleared but its row buffer remains allocated until the worker reaches it. The retention is visible
in the code. Its effect on real workloads has yet to be measured.

Give saving a snapshot, recording use, and retiring a tree distinct work items. All three can use the existing
worker. The ownership change is part of phase 4. Changes to queue scheduling or retention depend on measurements.
Compare peak memory and UI-thread time during repeated rescans on the same large tree before and after the change.
Preserve off-thread destruction, the ordering of accepted saves, LRU updates, and compatibility with existing caches.

Source entry points: `SnapshotWriter.h`, `SnapshotWriter::Submit`, `SnapshotWriter::Run`, and `SnapshotStore.cpp`.

## Scope, sequence, and verification

Keep filesystem traversal, SQLite persistence, review-list selection rules, and window placement as distinct
components. Deliver the four areas as successive phases of this feature. Each phase has its own verification.
Phase 1 uses the existing layout and hit test to restore hover; phase 3 changes the internal representation while
preserving that behavior. Zoom, Parent, review-list selection and clipboard export keep their existing controls.

1. **Start with publication.** Zoom into a nested folder and refresh its ancestor. Verify the viewed folder stays
   selected when it survives and moves to its nearest surviving parent when removed. Compare full and partial
   refreshes, including size totals, sibling order, lookup, and chart invalidation. With the pointer stationary, verify
   hover when a segment moves and when the folder named by a hovered review row disappears.
2. **Extract the session incrementally.** Exercise cached-to-live replacement, F5 during scanning, pause/resume,
   burst recovery without F5, and close with work outstanding. Reuse `tools/test-cached-startup.ps1`,
   `tools/test-cached-replacement.ps1`, and `tools/test-watcher.ps1`. Add deterministic coverage for late results
   and timer decisions so those orderings can be checked without a desktop window or a real cooldown.
3. **Isolate layout state.** Check hub and sector hits, double-click navigation, review previews outside the
   current view, and return from preview. Use `tools/test-review-list.ps1` and check hover responsiveness on a large
   tree against the existing renderer.
4. **Evaluate the writer independently.** Compare queue retention, peak memory, and UI-thread time under the same
   rescan workload. Verify that only accepted captures persist and that retiring large trees keeps the UI responsive.
