# Directory tree lifecycle verification

## Delivered phases

| Phase | Change | Evidence |
| --- | --- | --- |
| 1 — fb601f1 | Model mutations update sizes and ordering through all ancestors. Publication restores the viewed path and rechecks the stationary pointer. | Native nested replacement/deletion, sibling reordering, and independent dirty branches. |
| 2 — 7ffd3a3 | The opened root owns a scan session. Workers deliver private trees; the UI accepts generations. Paint and resize no longer start a scan. | Controlled timer and generation checks, cache verification and retry, real watcher pause/resume and build churn. |
| 3 — 6cd5579 | Each layout owns its sectors and lookup index. Review previews leave directory data and navigation intact. | Two simultaneous layouts, hub/sector/blank hits, UI review previews and zoom, and the timing comparison below. |
| 4 — snapshot work | Saving, touching a cache entry, and retiring a tree are separate worker tasks. Tasks from one publication share a queue lock and wake-up. | Blocked SQLite writer, out-of-order saves for one root, interleaved roots, close with work pending, and an observed off-UI-thread tree destructor. |

Built x64 Debug and Release with MSVC latest after each phase. The native suite covers model publication, layouts,
scan generations, scheduler timing, scanner outcomes, SQLite ordering, LRU eviction and interrupted transactions.
The checkout's README and screenshot drafts were excluded from the implementation commits.

## Integration results

- The watched navigation fixture changes a sibling's size under a stationary pointer, repairs an ancestor of the
  viewed folder, and then deletes the viewed folder. The highlight followed the pointer, zoom survived the repair,
  and deletion selected the nearest surviving parent. Parent and hub navigation worked. Deleting a hovered review
  path kept its row and cleared its highlight. Reproduce with `tools/test-tree-navigation.ps1` and the instrumented build.
- The cached replacement fixture exercised stale captures, same-byte moves, failed verification, F5 recovery,
  pausing with verification in flight and closing with F5 blocked. The final implementation read and verified a
  database created by the phase 3 build. Production cache identity checks resolved the installed and portable paths.
- The Release and Debug watcher tests recovered after approximately 30 seconds of cooldown and restored original
  ring geometry after a file was removed. The busy-startup runs accepted window probes throughout the write burst.
- The interactive review harness found non-text data on the desktop clipboard. The review traversal, highlighting,
  removal, scrolling, zoom and rescan ran with clipboard operations omitted. The actual Unicode copy function was
  separately exercised with a review list containing a Unicode exclusion in a private Windows window station.

## Measurements

Windows x64, Ryzen 9 5950X, MSVC optimized builds, D: SSD. The layout fixture had 65,793 nodes and 257 visible
sectors. Three paired runs of one million angular hit tests plus node-index lookups at a fixed radius returned the
same checksum. Median elapsed time went from 29.7 ms to 15.8 ms. This measures cached lookup independently of painting.

The writer fixture had 6,177 directories (32 branches, 64 children each, two leaves per child). Each process
performed an initial live scan followed by six F5 rescans. Three paired runs compared phase 3 with phase 4.
Temporary Release instrumentation measured the result handler's thread cycles, queued capture counts, and row-array
capacity. Process working set, UI-thread CPU time and window heartbeat latency were sampled separately.

| Median over three runs | Phase 3 | Phase 4 |
| --- | ---: | ---: |
| Publication cycles across six rescans | 2,023,160 | 2,135,167 |
| UI-thread CPU across six rescans | 78.1 ms | 62.5 ms |
| Peak process working set | 111.2 MiB | 111.3 MiB |
| 95th-percentile heartbeat latency | 1.37 ms | 1.18 ms |
| Peak queued captures | 1 | 1 |
| Peak queued row-array bytes, excluding strings | 388,416 | 388,416 |

Publication used about 5.5% more cycles in this fixture. An initial version acquired the queue lock twice for a
full publication; batching the handoff narrowed the difference. Peak memory and responsiveness were comparable.
This workload did not accumulate a save backlog. The worker keeps the existing superseded-buffer release policy;
slower storage or much larger queues would need separate measurements.

## Drive-wide verification

The cold scan of D:\ accepted hover and zoom after 127.6 seconds. Reopening the same drive from its cached
snapshot during a real Release rebuild accepted hover and zoom after 1.94 seconds. Background verification
finished 46.9 seconds after launch. The longest measured UI heartbeat was 16 ms, and the rebuild succeeded.
