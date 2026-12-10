# Animation Phase 2: Hierarchical Rest Pose Assembly

## Goal

Replace the current independent sprite placement with a hierarchy-driven rest pose. The output should prove that child
sprites can align to parent attachment points from one root anchor.

## Scope

Plan-side renderer and metadata only. Do not change TreePie application source code.

## Prerequisite

Phase 1 must produce:

- `assets/metadata/source-03-hybrid-rig.json`
- `assets/rendered_previews/source-03-hybrid-attachment-markers.png`

## Deliverables

- `assets/metadata/source-03-hybrid-rest-pose.json`
- `assets/metadata/render_rig_pose.py`
- `assets/rendered_previews/source-03-hybrid-rest-pose.png`
- `assets/rendered_previews/source-03-hybrid-rest-pose-markers.png`
- README updates with render commands.

## Rest Pose Metadata Shape

Create `source-03-hybrid-rest-pose.json` with:

- reference to `source-03-hybrid-rig.json`
- `root_transform`: position, rotation, and scale
- per-part local transform overrides: rotation, offset, scale, optional opacity
- scene part transforms for sign, folder, dirt, and rocks

The pose file should not duplicate image paths, pivots, or attachment coordinates from the rig file.

## Transform Rules

The renderer should:

- start from `root_transform`
- solve parent world transforms before child transforms
- align child attachment to parent attachment
- then apply local rotation and local offset
- preserve z-order from the rig unless the pose explicitly overrides it

For held props, pick one ownership rule for this phase:

- attach the pickaxe handle to the front paw grip point
- attach the pickaxe head to the handle head attachment
- place the second paw against the handle through its grip point

If that is too unstable, document the issue and keep the pickaxe as a separate scene part until phase 3.

## Marker Overlay

The rest-pose marker preview should draw:

- parent and child attachment points after world transform
- short lines between intended connected points
- a visible root anchor marker

This should make gaps obvious without needing to inspect numeric coordinates.

## Implementation Steps

1. Implement a small 2D transform helper for rotation, translation, and scale.
2. Load the rig and rest-pose metadata.
3. Resolve the hierarchy into world transforms.
4. Render the rest pose.
5. Render the same pose with root and attachment markers overlaid.
6. Tune rest-pose local rotations and offsets until the silhouette resembles the squat Badger Explorer concept.

## Acceptance Checks

- Moving `root_transform.position` moves the entire mascot as one unit.
- Head, helmet, arms, legs, tail, and held pickaxe stay connected in the rest pose.
- The neutral silhouette is shorter and squatter than `source-03-hybrid-ready-preview.png`.
- Marker overlay shows no major gaps at neck, shoulders, hips, knees, ankles, paws, or pickaxe head.
- No independent absolute sprite positions are needed for connected mascot parts.

## Known Risks

- The current upper-body parts may still need revised pivots once hierarchy math is visible.
- The pickaxe may need a separate two-hand constraint later; this phase can use one owner plus visual alignment.
