# Debug Reporting - Exploration

## Context

TreePie has internal scan state, a published directory tree, and watcher-driven refresh paths, but it does not expose a
stable debug summary of the currently published model. During watcher and partial-refresh development, it would be useful
to always see basic aggregate facts about the tree that is currently rendered.

## Goal

Add a debug reporting overlay in the bottom-right corner of the UI.

It should always show, not only while scanning:

- number of files currently represented in the published tree;
- number of directories currently represented in the published tree;
- total size represented by the published tree.

## Initial Interpretation

The overlay should report on the published tree, not on in-progress worker-thread scan state. That keeps the values
coherent with what the user is seeing and avoids reading partially built worker data.

The count should update after:

- initial full scan publish;
- full refresh publish;
- subtree refresh publish;
- cached known-directory delete;
- cached known-directory rename if it changes only paths and not counts;
- fallback full rescans.

## Open Design Areas

- Decide whether this is `_DEBUG`-only or always available while the feature is in progress.
- Decide where to store aggregate file count, because `DirectoryNode` currently stores directory size and children but
  does not appear to store direct file count.
- Decide whether file count should be exact after scans, or initially approximate from scanner events if exact counting
  requires adding model fields.
- Decide whether total size should use the root node size directly or recompute recursively as a consistency check.
- Decide how the bottom-right text should be rendered with the current OpenGL text helpers.

## Constraints

- Do not scan the filesystem again just to draw debug reporting.
- Do not read worker-thread scan data from the UI thread before publication.
- Keep rendering cheap enough to run every frame.
- Keep the overlay separate from normal status text so it remains visible while status changes.
