# Directory tree lifecycle requirements

## Publication and navigation

- R1. After any accepted full refresh, partial repair, or known deletion, the displayed tree must agree with
  a fresh scan of the same stable folder for sizes once outstanding repairs settle. Children are ordered by
  descending size. Equal-sized siblings may appear in either order. Path lookup, parent relationships, and
  outstanding dirty state must agree with the published tree. A rejected or superseded result cannot replace it.
- R2. Keep the viewed folder by path across publication. If it disappeared, show its nearest surviving ancestor
  within the opened root. A failed verification of the root keeps the last usable chart.
- R3. After publication, a stationary pointer over the chart highlights the segment now beneath it. Over a
  review row it previews the row's folder. If the folder disappeared, retain the entry and clear its highlight.
  Hover outside both areas clears the preview. Ordinary mouse movement must remain responsive.

## Session and refresh

- R4. Opening the chosen root starts scanning once. Repainting, resizing, zooming, and temporary previews must
  preserve the session. A cached chart of any age remains interactive and shows its capture time during verification.
  Successful verification replaces it. On failure, keep the capture time, report the failure, and allow F5 to retry.
- R5. Watching defaults to on. Preserve the command-line options, chart toggle, and W shortcut. Pause stops
  watching and scheduled automatic refreshes. An in-flight scan may finish. F5 remains available. Resume catches
  up across the opened root, including changes outside the currently viewed folder.
- R6. While watching, changes during live enumeration or verification must be accounted for. If the watcher
  cannot start or stops unexpectedly, report its status and keep manual scanning usable. After sustained activity settles,
  updates resume automatically. Late scan results, watcher batches, or timer messages from canceled work must
  not publish stale data or resume a paused watch. Closing with work outstanding must release workers, queued
  results, and window resources safely.

## Chart and persistence

- R7. Layout and temporary previews leave directory data and navigation intact. Preserve cached hit testing,
  subtree glow, outlines, and the path, size, and drive readouts. Preserve single-click review selection,
  double-click drill-down, Parent, double-click hub return to the scan root, Explorer, exclusions, and clipboard.
- R8. Saving an accepted capture, recording use for eviction, and disposing of a replaced tree must have distinct
  ownership. An older save must never overwrite a newer accepted capture. Large retired full trees and their
  indexes must be released off the UI thread, including when a capture is superseded.
- R9. Existing SQLite snapshots must still load from the installed and portable cache locations. Preserve
  capture times, least-recently-used eviction, and the ability to scan when persistence is unavailable.
- R10. Compare hover responsiveness and repeated-rescan behavior against the preceding implementation on the
  same workload. Measure peak memory and UI-thread time before changing queue retention or scheduling. Record
  the measurements and any repeatable regression before accepting a performance-sensitive change.
