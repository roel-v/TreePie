# Phase 5 — Release verification and sizing

Depends on phase 4. Use a Release build for timing and both x64 configurations for functional regressions. Use
isolated test caches for destructive recovery tests and preserve the user's actual snapshots.

1. Extend the existing PowerShell UI tests or add a focused cached-startup harness beside them. Record launch,
   first accepted chart interaction and live verification completion separately. Do not count splash dismissal as
   interactive. Confirm a known segment responds to hover and zoom. Capture the verifying, verified and failed
   statuses, including the capture time on an old snapshot.
2. Use a deterministic tree for nested additions, deletions, renames and an equal-byte move between siblings.
   Compare paths and sizes with an independent fresh run after activity settles. Exercise drive and descendant
   launches, both overlapping-capture orders, incompatible identities, missing roots, empty roots, parser/picker
   entry points and watcher-disabled verification. Include removable and mapped network roots when available;
   identify any environment-dependent check left unverified.
3. Exercise stale messages, F5 during load, navigation during replacement, process exit mid-save, concurrent windows,
   read-only and corrupted databases, storage exhaustion and forced eviction. Confirm a hit on an old subtree
   refreshes recency while retaining capture time. Rerun watcher and review-list regressions.
4. After checking D-drive headroom, collect a real D-drive snapshot. Record node count, allocated and reusable bytes,
   peak transaction disk use, save duration and verification duration. Check the proposed 512 MiB budget and 1 GiB
   reserve against those measurements. Adjust defaults with recorded evidence if they prevent safe useful caching.
5. On the same drive and build, alternate multiple cache-hit launches with cache-miss controls using isolated
   stores and comparable filesystem warmth. Record individual timings and medians. Repeat during a real build,
   checking hover and zoom throughout and convergence after it settles without F5. Fresh-scan a stable subtree
   for exact comparison where unrelated drive activity prevents a reproducible whole-volume total.

**Release gate.** Meet every acceptance case in 2_requirements.md. On matched repeat launches the cached chart accepts
input before verification completes and sooner than the uncached chart. Report both timings, storage measurements,
build workload, failures and limitations in the post-implementation notes. Reopen the owning phase for any failing
case before calling the feature complete.
