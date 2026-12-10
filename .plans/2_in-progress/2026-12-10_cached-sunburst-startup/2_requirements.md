# Cached sunburst startup requirements

## Opening a folder

1. **Eligibility.** With ordinary user permissions, TreePie must automatically save and reuse directory snapshots on
   fixed local drives. Removable drives, UNC shares and mapped network drives must use the existing scanner without
   reading or writing snapshots. Normal startup validation of the requested folder applies to every launch.
2. **Snapshot selection.** Use the newest completed snapshot whose scan root is the requested folder or an ancestor,
   for the same user, access context, volume and compatible scan settings. If it contains the folder, open its subtree
   as the chart root regardless of snapshot age. If it omits the folder, use the normal scan screen. A missing,
   incompatible, unreadable or corrupt cache must also allow a normal scan.
3. **Interactive startup.** The cached chart must support hover, zoom and review-list interactions while TreePie
   verifies it. Show the snapshot's original capture time and verification status throughout that interval.
4. **Verification scope.** On every cache hit, start a full background scan of the requested folder, including its
   descendants, whether or not watching is enabled. Reusing an ancestor snapshot must not expand the scan scope.
   The verified hierarchy and byte totals must follow the existing scanner's rules, including skipped children.

## Publishing results

5. **Successful scan.** Publish the live tree, clear the cached verification status and resume normal status reporting.
   An empty root confirmed by a successful scan must replace an older nonempty result. Verifying one branch must
   preserve the original capture times of unverified siblings.
6. **Continuity.** Preserve the zoom and hover targets by path when they survive replacement. If the zoom target
   disappears, show its nearest surviving ancestor. Review-list paths and exclusions must survive the refresh and
   retain their existing session lifetime.
7. **Failures and overlapping work.** If verification fails, keep the dated chart usable and show that verification
   failed. Failed, canceled or superseded work must never replace a completed snapshot. After F5 or a root change,
   only results for the current request may update the chart. A late cache read must never supersede a live result.
8. **Live changes.** With watching enabled, account for changes from the start of verification and reconcile them
   after publishing the live tree. During sustained build activity, preserve the existing refresh cooldown, group
   cache writes and keep the chart interactive. After activity settles, the chart must catch up without F5.
   Cache writes must not trigger a refresh loop.

## Retention and recovery

9. **Persistence.** Keep the latest completed directory hierarchy and byte counts per scanned root. An interrupted save
   must leave a complete snapshot usable if one existed. Concurrent windows must not let an older scan overwrite a
   newer one. A save failure must leave the live chart usable and allow a later scan to retry.
10. **Eviction.** When space is needed, evict the least recently used snapshot first. Opening any subtree counts as
    use of its containing snapshot and leaves its capture time intact. Set the cache budget and free-space threshold
    during implementation planning using measured snapshot sizes.

## Release acceptance

- Compare matched cached and uncached launches on `D:\`. Measure launch to first responsive hover and zoom separately
  from launch to verified totals. The cached chart must respond before verification finishes and sooner than the
  uncached chart. Record snapshot size and write time. Repeat during a real build and check convergence after it ends.
- After caching only `D:\`, open `D:\source\treepie` directly and confirm verification stays inside that folder.
  Exercise exact-root and ancestor snapshots in both capture orders, a newly created folder and a removed then
  recreated folder. Test mismatched access contexts and volumes, and normal startup on removable and network drives.
- While TreePie is closed, add, move and delete nested files, including a move between branches that preserves the
  root total. Compare branches and byte counts after verification with a fresh scan. Repeat with watching disabled.
- Verify an old snapshot's displayed capture time, successful empty scans, failed root enumeration, a disappearing
  zoom target and preserved review entries. Exercise F5 and root switching during load, two concurrent windows,
  an interrupted save, and corrupt and unwritable caches.
- Force space pressure after opening a subtree from an older snapshot. Confirm that a newer but less recently used
  snapshot is evicted first.
