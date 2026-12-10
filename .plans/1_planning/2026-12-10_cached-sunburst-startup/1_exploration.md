# Cached sunburst startup

On repeat visits to a scan root, let the user explore the last completed sunburst while TreePie checks the disk.
The first milestone should work with the existing scanner and ordinary user permissions.

## First milestone

- Store the directory hierarchy and byte counts in SQLite after a completed scan. Identify snapshots by user, volume,
  scan root and compatible scan settings. Batch writes off the UI thread and publish the snapshot atomically.
- Enable automatic snapshot reads and writes for fixed local drives. Removable drives and network shares, including
  mapped network drives, use the existing scanner without reading or writing snapshots.
- On opening a folder, apply the coverage rules below. Show the requested folder from a usable snapshot regardless
  of age. Keep its original capture time visible throughout background verification. On a cache miss, show the
  existing scan screen.
- Keep the latest completed snapshot per scanned root. When space is needed, evict snapshots in least-recently-used
  order. Displaying a snapshot, including a subtree from it, counts as use. Track last use separately from capture time.
  If a verified snapshot cannot be saved even after eviction, keep the live chart usable and retry on a later scan.
- On every cache hit, run a full recursive scan of the requested folder in the background while the cached chart is
  interactive. Opening a descendant from a drive snapshot only requires scanning that descendant. Carry changes during
  verification into the refresh cycle, preserve zoom and review paths, and avoid watcher feedback from cache writes.

## Integration constraints

- Treat cache loading and live verification as distinct results for the same scan request. A late cache read must
  never replace a newer live result. Switching roots or pressing F5 must supersede outstanding work safely.
- Rebuild the path index before exposing a cached or verified tree. Rebind hover and zoom by path after replacement;
  if a zoom target disappeared, use its nearest surviving ancestor. Review entries retain their session lifetime.
- Run startup verification even when live watching is disabled. With watching enabled, account for changes during
  verification and retain the existing cooldown during sustained build activity.
- A failed verification should leave the last usable snapshot visibly dated. Keep ordinary and elevated scans
  separate. Validate the requested root through the normal startup path before displaying a snapshot.
  Show when verification fails. Once a successful live scan replaces the snapshot, clear the cached verification
  status and resume normal watcher status reporting.
- Distinguish an empty root from a failed root enumeration. A successful empty scan replaces an old nonempty tree;
  a failed or canceled root scan must never overwrite the last completed snapshot. Keep existing scanner rules for
  skipped children, so cached totals remain comparable with a normal scan.
- When snapshots overlap, use the newest completed scan covering the requested path. If that scan omitted the folder,
  treat it as a cache miss. An older snapshot must not resurrect the folder. Verifying one branch only advances the
  capture time for that branch.
- Start collecting watch events before live verification enumerates the root. Reconcile queued changes after publishing
  the verified tree. Coalesce cache writes during build activity and avoid committing an older scan over a newer one
  when two TreePie windows are open.

## Verification

Measure time to the first interactive chart and time to verified totals separately on the same D: drive with and
without a snapshot. Record cache size and write time. Repeat during a real build and check hover, zoom and convergence
after the build settles. With TreePie closed, add, move and delete nested files, including a move that preserves the
root total. Compare the reopened chart's branches and totals with a fresh scan. Interrupt a cache write and reopen.
Also exercise a corrupt cache, F5 during cache loading, a missing zoom target, and startup with watching disabled.

After caching only `D:\`, open `D:\source\treepie` directly. Confirm its cached subtree is immediately navigable,
the live scan stays inside that folder, and the final totals match a fresh scan of that folder. Open a new folder
absent from the snapshot and confirm the normal scan screen appears. Check a removable drive and a network share
for normal scanning without cache reads or writes.

Compare empty-root and failed-root outcomes. Exercise overlapping drive and folder snapshots in both time orders,
including removal and recreation of a folder. Run two windows on the same root and confirm an interrupted or older
writer cannot replace a newer snapshot.

Open a three-month-old compatible snapshot and confirm its original capture time stays visible throughout verification.
To test eviction, open a subtree from an older drive snapshot, then force space pressure with a newer but less recently
used snapshot also present. Confirm the less recently used snapshot is evicted first. Simulate an unwritable cache
and confirm the live result remains interactive.

On matched repeat launches of D:, the cached chart should respond to hover and zoom sooner than the uncached chart
and before verification finishes. Inspect the capture time during verification and the status after success or failure.
Choose the storage budget and free-space trigger during implementation planning, using measured snapshot sizes.

## Possible follow-up

If full verification proves costly, prototype using the NTFS USN journal to identify affected directories since a
saved checkpoint. Fall back to the full scan whenever history is incomplete or inaccessible. Top-level directory
metadata alone cannot validate descendant sizes. The existing Everything scanner proposal is another possible
source for verification; the SQLite milestone can be measured independently.
