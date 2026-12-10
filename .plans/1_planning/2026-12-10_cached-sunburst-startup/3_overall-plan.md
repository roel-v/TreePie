# Cached sunburst startup implementation plan

Deliver the feature in five ordered phases. Phase 1 establishes what may be trusted and saved. Phase 2 proves the
SQLite store independently. Phase 3 connects it to interactive startup. Phase 4 closes the watcher gap under load.
Phase 5 qualifies the complete feature. Release after all five gates pass.

| Phase | Deliverable | Requirements |
| --- | --- | --- |
| [1. Scan outcomes and cache identity](4_imp-phase1.md) | Explicit scan outcomes and a fixed-drive eligibility decision | 1, 2, 4, 7 |
| [2. Snapshot store](4_imp-phase2.md) | Transactional reads, writes, subtree lookup and eviction | 1, 2, 5, 7, 9, 10 |
| [3. Interactive startup](4_imp-phase3.md) | Dated cached chart, background verification and safe replacement | 2–7, 9 |
| [4. Watcher integration](4_imp-phase4.md) | Capture during verification and reconcile after build activity | 4–9 |
| [5. Release verification](4_imp-phase5.md) | Correctness, recovery, storage and timing evidence | 1–10 |

## Ownership and ordering

The UI thread owns the displayed DirectoryModel and OpenGL renderer. Workers own their SQLite connections, transient
trees and path indexes until publication. Pass owned data and request identifiers across threads. Never give a writer
pointers into the displayed tree. A snapshot read may provide an initial chart. Only the current live scan can declare
verification complete. UI interaction, cache save and live completion therefore have separate lifetimes.

Use one private SQLite store per user and access context. Store a complete hierarchy for each retained scan root, with
capture time, last use, volume identity and scan semantics. A scan of a descendant can produce its own snapshot.
Opening the parent still gives a coherent single capture. No cross-snapshot merging is required.

## Storage sizing

A planning probe used an in-memory SQLite table keyed by snapshot and node ID, indexed by snapshot, parent and name.
Rows used names of the form project-output-N, integer parent IDs and 64-bit-capable byte totals. Allocated pages used
770,048 bytes for 10,000 directories, 8,056,832 for 100,000 and 86,147,072 for one million. These figures exclude
transaction journals and use synthetic names. They estimate data size only.

Start with a 512 MiB cache budget and a 1 GiB free-space floor on the cache volume. The budget allows several
million-directory snapshots at the measured size. The floor is a provisional operating margin. Account separately
for peak transaction growth when admitting a write. Recheck both defaults with an actual D-drive snapshot in phase 5.
Keep the cache and build artifacts on D: on this machine, with the cache in user-private storage outside the checkout.
Disable caching gracefully if private storage or safe write headroom is unavailable.

The release uses full recursive verification of the opened folder. USN journal and Everything integration remain
separate follow-ups. No database or Windows API access is needed on the rendering path.
