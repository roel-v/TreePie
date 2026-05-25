# Filesystem Watcher Auto Refresh - Implementation Phase 5

## Goal

Add cheap known-directory delete repair for the main Explorer cleanup workflow.

This phase intentionally handles only isolated, trustworthy directory deletes. Mixed or ambiguous batches stay dirty and
manual.

## Scope

- Detect isolated delete events for indexed directories.
- Apply cached-tree removal when scheduler state allows cheap repair.
- Allow cheap repair in `Idle`, `Pending`, and `Cooldown`.
- Block cheap repair in `Suppressed`.
- Do not add rename repair or broad automatic partial rescans.

## Current Code To Touch

- `main.cpp`
  - Watcher batch classification.
  - Existing `ScanRequestKind::KnownDirectoryDelete` or equivalent cached-delete helper from the baseline.
  - Current/hovered pointer repair.
  - Path-index rebuild/removal helpers.
- `DirectoryNode.h/.cpp`
  - Existing `RemoveChild`, `PropagateSizeDelta`, and sorting helpers should cover most tree mutation work.

## Implementation Steps

### 1. Classify Isolated Known Deletes

- Within a bounded batch/coalescing window, identify exactly one directory delete path.
- Normalize it to the same path-index key used by `g_directoryPathIndex`.
- Confirm the path maps to an indexed `DirectoryNode`.
- Reject:
  - root deletion;
  - mixed create/delete/rename batches;
  - repeated delete records;
  - delete followed by recreate at the same path;
  - paths that cannot be mapped confidently.

### 2. Check Scheduler Permission

- Allow cheap known-delete repair in `Idle`, `Pending`, and `Cooldown`.
- In `Suppressed`, mark dirty/stale only and show status.
- If a scan/expensive refresh is active, supersede or defer consistently with the existing scan lifecycle.

### 3. Apply Cached Delete Repair

- Remove index entries for the deleted subtree.
- Use the deleted node's cached size as the size delta.
- Remove the node from its parent.
- Subtract cached size from ancestors.
- Re-sort the changed parent by size.
- Clear dirty entries for the removed subtree.
- If `g_currentDirectory` or `g_foundDirectory` pointed into the deleted subtree:
  - move current to the nearest still-existing ancestor;
  - clear hover/found pointer.
- Redraw after the tree and index are coherent.

### 4. Fallback Behavior

- If delete classification is not clearly safe, mark relevant ancestors dirty and wait for manual `F5`.
- Do not start a full root rescan for ambiguous delete batches.
- Do not restart the watcher as part of repair.

### 5. Verification

- Build Debug and Release.
- Delete a known large directory from Explorer and confirm cached-tree removal without full rescan.
- Delete the current zoomed directory and confirm current view moves to an ancestor.
- Trigger known delete during cooldown and confirm it can apply.
- Trigger known delete during suppression and confirm it only marks dirty/status.
- Test mixed delete/recreate batches and confirm no unsafe mutation occurs.

## Expected End State

- Common known-directory deletion is cheap and immediate when safe.
- Cooldown still allows this cheap cleanup workflow.
- Suppression remains fully manual.
- Ambiguous deletes cannot corrupt the tree.

## Suggested Commit Subject

`Filesystem watcher auto refresh phase 5: Repair known directory deletes`
