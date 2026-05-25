# Filesystem Watcher Auto Refresh - Implementation Phase 6

## Goal

Reintroduce limited expensive partial repair only when event volume is quiet and the scheduler allows it.

This phase should improve convenience without weakening the storm-safety guarantees from phase 4.

## Scope

- Map quiet file/unknown-child changes to nearest-known-parent subtree repair.
- Submit expensive repair only outside cooldown and suppression.
- Keep one active scan/refresh at a time.
- Clear dirty state only for successfully repaired subtrees.
- Leave ambiguous rename repair for later unless it is clearly safe.

## Current Code To Touch

- `main.cpp`
  - Existing `RequestSubtreeRefresh`, `FindNearestIndexedDirectory`, `StartScanRequest`, and completion publishing.
  - Scheduler state from phase 4.
  - Dirty-state helpers from phase 2.
- `DirectoryScanner.h/.cpp`
  - Existing cooperative cancellation should remain the scan-work boundary.

## Implementation Steps

### 1. Coalesce Quiet Dirty Paths

- When the scheduler exits `Pending` and is not in cooldown/suppression, collect dirty paths that are eligible for
  expensive repair.
- Reduce child paths covered by an ancestor repair to one parent request.
- Bound the number of repairs per cycle. If too many remain, stay dirty and require manual `F5` rather than starting a
  large repair queue.

### 2. Map To Nearest Known Parent

- For file, unknown child, or size-change events, find the nearest indexed parent directory.
- If no safe parent exists, mark uncertain and wait for manual `F5`.
- Do not use watcher events as authoritative sizes.

### 3. Submit Subtree Repair

- Use the existing subtree scan request path.
- Start repair only when:
  - scheduler is not `Cooldown` or `Suppressed`;
  - no newer scan/refresh already supersedes it;
  - the target directory still exists.
- Preserve cooperative cancellation and stale-generation checks.
- Do not run multiple expensive repairs concurrently.

### 4. Publish And Clear Dirty State

- On successful subtree publish:
  - replace the subtree atomically;
  - rebuild affected path-index entries;
  - repair current/hovered pointers;
  - clear dirty state for the repaired subtree;
  - keep unrelated dirty state.
- On failure, cancellation, or stale completion:
  - keep dirty state;
  - show status if useful;
  - do not redraw stale results.

### 5. Rename Handling

- For this phase, treat ambiguous or unpaired renames as dirty/uncertain and wait for manual `F5`.
- Only add clear same-parent known-directory rename repair if it is small and obviously safe after delete repair has
  proven stable.
- If rename repair is added, keep it behind the same scheduler restrictions as other non-cheap repairs.

### 6. Verification

- Build Debug and Release.
- In a quiet watched root, create, resize, and delete files under a known parent and confirm nearest-parent repair.
- Confirm dirty state clears only for repaired subtrees.
- Trigger a storm and confirm expensive repair is blocked by cooldown/suppression.
- Press `F5` while a repair is pending/running and confirm manual refresh wins.
- Confirm ambiguous rename still marks dirty and waits for manual recovery.

## Expected End State

- Quiet, low-volume changes can refresh automatically through bounded subtree repair.
- Event storms still do not create scan queues.
- Manual `F5` remains the recovery path for uncertain state.

## Suggested Commit Subject

`Filesystem watcher auto refresh phase 6: Add bounded partial refresh`
