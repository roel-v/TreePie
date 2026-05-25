# Filesystem Watcher Auto Refresh - Implementation Phase 2

## Goal

Represent stale directories in the cached scan model and renderer without involving filesystem watching or automatic
refresh.

This phase proves that TreePie can show "this part is probably stale" while preserving the old layout and navigation.

## Scope

- Add direct and aggregate dirty state.
- Add helpers to mark and clear dirty state.
- Render dirty state with two visual strengths.
- Add debug-only manual triggers to exercise the behavior.
- Do not add a live watcher or scheduler.

## Current Code To Touch

- `DirectoryNode.h/.cpp`
  - Candidate place for node-local dirty flags.
  - Existing mutation helpers already cover parent access, replacement, removal, and size propagation.
- `main.cpp`
  - Owns the directory path index, publish path, full refresh, and debug keyboard hooks.
  - Can clear dirty state after full-root publish.
- Renderer path
  - `drawGLScene()` calls `g_radialRenderer.Draw(...)`.
  - Dirty styling may require adding renderer support if color selection currently only sees `DirectoryNode`.

## Implementation Steps

### 1. Choose Dirty State Storage

- Prefer node-local dirty state unless renderer access makes a side index substantially cleaner.
- Represent at least:
  - direct dirty: this directory or its immediate content is likely stale;
  - aggregate dirty: some descendant is dirty, so this directory's displayed size may be stale.
- Expose small methods such as:
  - `SetDirectDirty(bool)`;
  - `SetAggregateDirty(bool)`;
  - `IsDirectDirty()`;
  - `IsAggregateDirty()`;
  - `ClearDirtyRecursive()`.

### 2. Add Dirty Marking Helpers

- In `main.cpp`, add helpers that use the existing normalized path index:
  - mark an indexed directory directly dirty;
  - mark nearest known ancestor dirty for file or unknown child events;
  - propagate aggregate dirty state to ancestors;
  - clear dirty state for a subtree;
  - clear all dirty state after a full-root publish.
- Ensure marking dirty does not change directory sizes or sort order.
- Ensure marking dirty triggers redraw only after state is coherent.

### 3. Render Dirty Styling

- Add renderer support for two dirty levels:
  - directly dirty directories use a stronger visual change;
  - aggregate dirty ancestors use a subtler visual change.
- Keep the initial styling simple, for example lighter/desaturated wedges.
- Preserve hover and current-directory highlighting precedence so dirty styling does not make navigation unreadable.
- Do not recalculate layout when only dirty state changes.

### 4. Add Debug-Only Test Hooks

- Add `_DEBUG` keyboard triggers for manual verification:
  - mark hovered directory dirty, or current directory if nothing is hovered;
  - clear dirty state under current directory;
  - optionally mark nearest parent dirty from a typed/internal path helper if easy.
- Keep triggers out of Release builds.

### 5. Integrate With Existing Publish Paths

- Full-root scan publish clears all dirty state by replacing the root.
- Subtree replacement clears dirty state for the replaced subtree once the replacement publishes.
- Known-directory delete repair removes dirty state with the deleted subtree.
- Stale or canceled scan completions must not clear dirty state.

### 6. Verification

- Build Debug and Release.
- Use debug triggers to mark current and hovered directories dirty.
- Confirm direct and aggregate styling differ.
- Confirm dirty styling survives navigation until cleared.
- Confirm full `F5` refresh clears dirty state.
- Confirm no layout shift occurs from dirty-only changes.

## Expected End State

- TreePie can visually show stale directories without rescanning.
- Direct and ancestor dirty state are distinct.
- Dirty state is cleared only by successful repair or full refresh.
- No live watcher or cooldown logic exists yet.

## Suggested Commit Subject

`Filesystem watcher auto refresh phase 2: Add dirty directory state`
