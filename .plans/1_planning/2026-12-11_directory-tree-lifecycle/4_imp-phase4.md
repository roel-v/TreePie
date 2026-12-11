# Phase 4. Separate snapshot persistence and tree retirement

1. Establish a Release baseline with an eligible fixed-drive root and a repeatable rescan workload. Record tree
   size, cache state, rescan count, pending captures and retained row bytes, peak process memory, and UI-thread
   time during publication. Record window-response latency separately from UI-thread work.
2. Replace the overloaded SnapshotWrite payload with explicit work for saving an accepted capture, touching a
   loaded capture, and retiring an old full tree and its index. Update the session's accepted-result handoff and
   SnapshotWriter together. Retain the existing worker and SQLite format. Ensure disposal work is enqueued even
   when a tree produces no cache write or its save has been superseded.
3. Preserve generation and token ordering, LRU touches, and orderly draining on shutdown. Exercise worker backlog
   with successive saves for the same volume and interleaved saves for another volume. Check that each retired
   object has one owner and that skipping an obsolete save cannot discard a required retirement.
4. Repeat the baseline workload under the same conditions. If superseded buffers cause material retention,
   evaluate prompt background release and repeat the comparison. Document the evidence and decision whether
   to change queue behavior. The ownership separation is a deliverable regardless of that decision.

## Acceptance checks

Use tools/test-snapshot-native.ps1 for store behavior and the cache startup/replacement scripts for publication.
Open a pre-change snapshot, verify capture time, save a new one, touch an older one, and exercise eviction under
space pressure. Check both installed and portable data paths, unavailable persistence, superseded captures, and
close with queued work. Compare peak memory, UI-thread time, and window responsiveness with the baseline.
For a successful save, verify reopening selects the newest eligible capture for that root. For a failed or
interrupted save, verify the live chart still works and an existing intact capture can still be read. Use a
pre-phase database copy and disposable installed/portable profiles so eviction tests cannot affect real caches.
Verify retired full trees and their indexes are destroyed on the worker.
