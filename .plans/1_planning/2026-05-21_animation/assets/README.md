# Animation Assets

This folder is for asset generation and review before any runtime animation work resumes.

## Folders

- `references/`: approved direction boards and style references.
- `keyframes/scanning/`: generated scanning-loop keyframes for visual review.
- `puppet_parts/source_sheets/`: generated source sheets before splitting.
- `puppet_parts/cutouts/`: individual transparent PNG layers after cleanup.
- `metadata/`: pivot, z-index, default transform, and text-region metadata.
- `rendered_previews/`: rendered stills or loops assembled from puppet parts.

## Current Reference

- `references/badger-explorer-direction-board.png`: copied from the existing exploration image.
- `references/badger-explorer-style-lock-01.png`: first generated style-lock draft.

Use this as a character/style reference only. The generated assets should keep the Badger Explorer character direction,
helmet, pickaxe, blank sign, and radial chart language, but use blank backgrounds rather than the board's scenic panels.

## Current Keyframes

First generated scanning-loop drafts are in `keyframes/scanning/`.

## Current Puppet Parts

Generated puppet-part source sheets and transparent cutouts are in `puppet_parts/`.

- Source-01 proves the first layout and animation-preview pipeline.
- Source-02-strict improves source separation, blank sign handling, and chroma-key cleanup, but still needs replacement
  lower-body and pickaxe-handle parts before production rigging.
- Source-03-lower-body-pickaxe supplies focused replacement lower-body and pickaxe-handle parts, then combines them
  with source-02 in a hybrid review layout and loop.
