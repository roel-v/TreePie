# Phase 1. Publish consistent tree changes and restore the view

1. Trace full swap, subtree replacement, known deletion, and missing-target repair through DirectoryModel,
   PublishScanResult, and ApplyKnownDirectoryDelete. Capture current behavior with a nested fixture that has
   differently sized siblings, an unaffected branch, and a descendant eligible for review.
2. Move indexing, ancestor size deltas, sibling ordering, and dirty-ancestor updates into the corresponding
   model operations. Validate targets before mutation. Keep the existing fallback to a full repair when a
   target can no longer be resolved. Preserve the existing handoff of retired full roots to background disposal.
3. At the publication boundary capture the viewed path and active interaction, drop references to invalidated
   nodes, apply the accepted mutation, and restore the nearest surviving viewed path. Use this sequence for full
   and partial updates. Invalidate the affected chart cache once. Reconcile hover against the newly prepared
   layout and current pointer or review row before displaying the next frame.
4. Keep path restoration off the ordinary mouse-move path. Let ReviewList retain entries independently of
   whether a matching directory currently exists.

## Acceptance checks

Compare a stable fresh scan with the same tree after partial update and deletion. Check totals, ordering,
lookup, parent links, and dirty state, including the unaffected sibling. Include equal-sized siblings and check
size ordering without assuming a tie-break. With two dirty branches, publish one repair and verify the other stays
marked until its own repair settles. Zoom two levels below a repaired
ancestor; repeat with the viewed folder present, then deleted. Verify the same destination after a full refresh.
Hold the pointer still while a sector moves, while a reviewed path disappears, and over the footer. Check both
the highlight and the review list. Extend the cached-replacement and review-list tests where their fixtures fit.
