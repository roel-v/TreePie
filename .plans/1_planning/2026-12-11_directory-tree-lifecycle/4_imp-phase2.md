# Phase 2. Give the opened root one scan session

1. Map ownership of the active generation, cached capture time, verification flag, watcher subscription, timers,
   and pending results. Separate the worker's scan-and-build routine from the window procedure while preserving
   cancellation checks, progress, cache eligibility, and watcher readiness before enumeration.
2. Introduce a session around ScanCoordinator, WatchCoordinator, and RefreshScheduler. Route explicit open,
   F5, pause, resume, scan completion, watcher batch, timer, and close through it. Start the session once after
   root selection and window initialization. Keep paint and resize limited to presenting current state.
3. Accept cached and live results on the UI thread through phase 1 publication. A cached result keeps its scan
   generation active. A failed verification reports failure while retaining the last chart. Superseding a scan
   invalidates its deliveries. Validate watcher generation separately and reconcile buffered changes after publication.
4. On pause release the subscription and reset scheduled work. On resume subscribe and verify the opened root.
   During close, prevent further delivery, dispose of posted results, and join workers without holding the delivery
   lock across a join. Release the window and graphics resources after callbacks can no longer use them.

## Acceptance checks

Exercise event orderings with controlled time and injected completions: cached then live, cached then failed
then F5, superseded completion, stale watcher batch after resume, timer after pause, and close during delivery.
Use the real Windows path for subscription readiness, file changes during verification, churn followed by quiet,
and shutdown. Exercise watcher overflow followed by reconciliation and unavailable watch followed by manual F5.
Check a cold open without a cache, default-on launch, --no-watch, and pause with a scan already in flight. Confirm
that its completion cannot restart watching. Reuse tools/test-cached-startup.ps1, tools/test-cached-replacement.ps1,
and tools/test-watcher.ps1.
Verify that repeated paints and resizes do not start extra scans and that resuming from a zoomed view also updates
a changed sibling outside that view.
