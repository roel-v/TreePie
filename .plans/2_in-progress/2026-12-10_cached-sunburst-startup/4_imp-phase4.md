# Phase 4 — Watch during verification and reconcile changes

Depends on phase 3. StartWatcherForPublishedRoot currently runs after full-root completion. Move readiness earlier
without coupling watcher lifetime to publication of either a cached tree or a live tree.

1. For watched launches, start WatchCoordinator on the validated requested root. In watch.cpp signal readiness when
   the first ReadDirectoryChangesW request is armed. Gate enumeration on readiness, startup failure or cancellation
   on a worker; keep the window interactive. Watch startup failure permits normal verification with existing
   unavailable status. The watch-disabled path does not wait.
2. Tag batches with root and watch generation. While verifying, collect affected paths for later reconciliation.
   Keep the set bounded and collapse overflow or ambiguous events to a dirty-root marker. Avoid applying deletions
   to a cached model as proof of the live state. Root switches retire the previous watch. A same-root F5 must
   preserve notification coverage across generations.
3. At live publication, preserve accumulated work across RefreshScheduler::NoteScanPublished. Reconcile paths
   against the new index; use existing subtree repair, known-delete and uncertain-root paths as appropriate.
   Keep the existing cooldown during heavy writes. Events arriving during handoff must enter this or the next
   repair batch. Only resume normal status after handling the verification transition.
4. Save completed full roots through the phase 3 path. For successful subtree scans, save the verified subtree as
   its own covered root without advancing ancestor or sibling timestamps. Coalesce pending saves by root during
   churn; prefer the newest accepted capture. Do not construct a freshly dated full-drive snapshot from a cheap
   watcher deletion or from a partially refreshed tree.
5. Keep the private store outside typical scan roots. Whole-volume scans can still cover it: exclude TreePie's
   own cache files and SQLite sidecars from scanner accounting and watcher scheduling using the same identity
   rule in cached and uncached runs. Preserve unrelated user files, including similarly named databases.

**Gate.** Use tools/test-watcher.ps1 plus a deterministic fixture that changes files during enumeration, just before
publication and during cooldown. Exercise notification overflow, watcher startup failure and a same-root F5.
Verify automatic convergence, matching branch totals after quiescence, bounded pending work and absence of
self-triggered refreshes. Run tools/test-review-list.ps1 against the complete interaction path.
