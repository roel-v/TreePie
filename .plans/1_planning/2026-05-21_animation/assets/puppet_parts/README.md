# Puppet Parts

Generated puppet-part assets for the Badger Explorer animation pipeline.

## Source Sheet

- `source_sheets/badger-explorer-puppet-parts-source-01.png`
- `source_sheets/badger-explorer-puppet-parts-source-02-strict.png`
- `source_sheets/badger-explorer-puppet-parts-source-03-lower-body-pickaxe.png`

These are generated chroma-key magenta source sheets.

## Alpha Sheet

- `cutouts/badger-explorer-puppet-parts-alpha-01.png`
- `cutouts/badger-explorer-puppet-parts-alpha-02-strict.png`
- `cutouts/badger-explorer-puppet-parts-alpha-03-lower-body-pickaxe.png`

These are the source sheets after chroma-key removal.

## Rough Individual Cutouts

- `cutouts/source-01/`
- `cutouts/source-02-strict/`
- `cutouts/source-03-lower-body-pickaxe/`
- `cutouts/source-03-hybrid/`

These are transparent PNG crops generated from the matching crop manifests in `metadata/`.

## Review Notes

- The sheet is good enough for a first puppet layout test.
- The body source still includes attached legs/feet, so a cleaner second source sheet should separate torso and legs more
  strictly before production rigging.
- Arm and paw files are currently numbered by source-sheet position, not semantic left/right naming.
- The chart segments, sign, pickaxe, head, ears, helmet, eyes, mouth, and dirt effects are useful as first-pass parts.
- Source-02 improves torso separation and sign/prop separation, but the generated lower body still merges legs and feet.
- Source-02 also failed to provide a clean pickaxe handle; use it only as a review pass until those parts are replaced.
- Source-03 provides usable separate thighs, lower legs, feet, and clean wooden handles.
- The `source-03-hybrid/` folder mixes source-02 upper-body parts with source-03 replacements for preview rendering.
