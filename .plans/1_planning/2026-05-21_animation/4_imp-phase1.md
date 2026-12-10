# Animation Phase 1: Rig Schema And Attachment Markers

## Goal

Define the `source-03-hybrid` puppet rig in metadata and render an attachment-marker review image. This phase should
make the sprite connection decisions visible before any more animation work happens.

## Scope

Work only under `.plans/1_planning/2026-05-21_animation/assets/metadata/`,
`.plans/1_planning/2026-05-21_animation/assets/puppet_parts/`, and
`.plans/1_planning/2026-05-21_animation/assets/rendered_previews/`.

Do not change TreePie application source code.

## Inputs

- `assets/puppet_parts/cutouts/source-03-hybrid/`
- `assets/metadata/source-03-hybrid-ready-layout.json`
- `assets/rendered_previews/source-03-hybrid-ready-preview.png`
- `3_overall-plan.md`

## Deliverables

- `assets/metadata/source-03-hybrid-rig.json`
- `assets/metadata/render_rig_markers.py`
- `assets/rendered_previews/source-03-hybrid-attachment-markers.png`
- README updates describing how to render the marker image.

## Rig Metadata Shape

Create `source-03-hybrid-rig.json` with these sections:

- `canvas`: preview size and background.
- `parts_root`: `../puppet_parts/cutouts/source-03-hybrid`.
- `root`: scene root position, default scale, and default rotation.
- `parts`: one entry per sprite with image path, pivot, attachments, default z-index, and optional notes.
- `hierarchy`: parent-child relationships and the attachment pair used for each relationship.
- `scene_parts`: sign, folder, dirt, rocks, and other non-mascot objects that are not children of the body rig.

Coordinates are local image coordinates. Keep them integer pixel coordinates at this stage.

## Initial Attachment Set

Cover these parts first:

- body torso: neck, shoulders, hips, tail, belt/root
- head: neck, helmet, ears, snout, eyes
- helmet, strap, and headlamp
- arms, paws, and grip points
- thighs, lower legs, feet, and ground contact points
- pickaxe handle and head

Mark any uncertain coordinate with a `review: true` or `note` field instead of pretending it is final.

## Marker Renderer

Add a small plan-side script, `render_rig_markers.py`, that:

- loads the rig JSON
- creates a contact-sheet style canvas from the source images
- overlays each pivot and attachment point
- draws short labels for marker names
- uses distinct colors for pivots, attachment sockets, grip points, and ground/contact points
- writes `source-03-hybrid-attachment-markers.png`

The marker renderer does not need animation or hierarchy solving yet.

## Implementation Steps

1. Create the initial rig JSON from the existing source-03 hybrid assets.
2. Add marker rendering script using Pillow, following the current metadata script style.
3. Render the marker review image.
4. Inspect the marker image and adjust obvious bad attachment coordinates.
5. Update metadata README with the render command.

## Acceptance Checks

- Every required mascot sprite has a pivot.
- Every planned parent-child relationship has named attachment points.
- Marker labels are readable enough to review.
- The marker image renders with `uv run --with pillow python ...`.
- No application source files are changed.

## Known Risks

- Some generated parts may have awkward overlap areas; mark those as review notes instead of solving them by guessing.
- Attachment points chosen in source coordinates may need revision once hierarchy assembly starts.
