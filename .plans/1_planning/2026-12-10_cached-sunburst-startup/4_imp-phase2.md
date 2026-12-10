# Phase 2 — Transactional snapshot store

Depends on phase 1. Add sqlite3 to vcpkg.json and link through the existing x64 static triplet in TreePie.vcxproj.
Keep the storage interface independent of window handles and OpenGL so failure cases can be tested deterministically.

1. Version the schema and create metadata for each capture: compatibility key, covered root, original capture time,
   scan ordering token and last use. Store directory nodes with snapshot ID, node ID, parent ID, component name,
   sibling order and signed 64-bit size. Index child lookup and snapshot selection. Preserve Unicode names, byte
   totals and equal-size sibling order on a round trip.
2. Compare path components to choose the newest compatible completed capture covering the requested path. Choose
   coverage before checking membership. If the chosen capture omits the requested child, report a miss. Descend
   through indexed children then read only that subtree. Restore the requested absolute root name, parent links,
   child order and DirectoryModel path index. A successful display, including a subtree, updates last use separately.
3. Reserve a monotonically ordered scan token across processes when starting a cacheable scan. Use it to stop a
   slow earlier request replacing a later published result, independent of clock changes. Reject superseded and
   canceled results before authorizing a save. Commit nodes, metadata and replacement of the prior root capture
   atomically. Keep transactions off the UI thread, use bounded lock waits, and tolerate a busy database as a miss
   or skipped save. Validate schema and decoded data before publication; unreadable caches fall back to live scanning.
4. Apply the overall plan's byte budget and free-space floor. Estimate incoming pages and peak journal growth before
   writing. Account for SQLite reusable pages versus filesystem free bytes. Reuse freed pages or reclaim space
   when a physical reserve requires it. Evict by last use, with a deterministic tie break. Preserve the existing
   completed capture for the target if its replacement cannot commit. Skip an oversized save without impairing the UI.
5. Scope database maintenance to TreePie's private store. Use per-worker connections, parameterized operations and
   transactions. Coalesce pending last-use updates while maintaining eviction order across successful displays.

**Gate.** Round-trip an old capture, Unicode names and sizes above 4 GiB. Exercise overlapping roots in both capture
orders, path-component prefix collisions, a missing child, incompatible keys and a cache older than three months.
Force pressure on a small test budget after displaying an older subtree. Simulate a full or unwritable store, competing
writers, a killed transaction and corrupt data. Verify recovery, last-use ordering and previous-capture integrity.
