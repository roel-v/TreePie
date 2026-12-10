# Phase 3 — Interactive startup and publication

Depends on phase 2. Integrate both startup entry points with StartFullScan, createObjects, ScanCoordinator,
manage_WM_COMPLETE, PublishScanResult and CurrentStatusText.

1. For an eligible startup, have the request worker try the indexed snapshot read first. On a hit, post an owned
   cached tree and built path index to the UI, then continue with the normal recursive scan of the requested root.
   On a miss or read failure, keep the current startup progress screen. F5 starts fresh live work. Keep lookup
   cancellable and bounded so abandoning a request or a busy store does not hang the window.
2. Distinguish cached publication from terminal live completion in the result handler. A cache hit initializes the
   chart and ends the splash, but leaves the live generation active. Check generation and root on both messages.
   After live publication, discard late cached messages. On close or failed message delivery release owned payloads;
   make queued messages and background persistence safe across window destruction.
3. Before replacing the displayed model, retain navigation and hover paths, invalidate radial geometry, replace
   the tree and index together, and resolve paths in the new model. Fall back to the nearest surviving zoom
   ancestor and clear a missing hover target. Preserve review paths, exclusions and pending click semantics.
   Expose the chart only once input and layout can use the same tree.
4. Compose the local capture date and time with a verifying indicator in the existing status area. Keep the path
   and size heading usable. On verification failure retain the dated chart with a failure message. On success
   clear the cached status. A confirmed empty live tree replaces an old nonempty tree.
5. Produce immutable save data from worker-owned scan results, then hand it to the cache writer only after the
   matching live publication is accepted. Measure the cost of copying the data; never walk the displayed tree on
   the UI thread to save it. A canceled or stale result has no write authority. A save error cannot undo publication.

**Gate.** Seed a snapshot, change nested files while closed, reopen and exercise hover, zoom, list toggle and list hover
before verification finishes. Confirm status and restored paths after publication. Repeat with watching disabled,
an inaccessible root during verification and a deleted zoom target. Deliberately delay each publication, press F5,
switch roots or close the window. Verify stale messages cannot change a newer chart or save an obsolete result.
