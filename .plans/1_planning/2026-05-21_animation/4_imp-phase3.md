# Animation Phase 3: Keyframe Pose Authoring

## Goal

Define the scanning animation as named keyframe poses on top of the hierarchical rest pose. This phase should produce a
reviewable still strip before any tweening is considered done.

## Scope

Plan-side metadata and preview rendering only. Do not change TreePie application source code.

## Prerequisite

Phase 2 must produce:

- `assets/metadata/source-03-hybrid-rig.json`
- `assets/metadata/source-03-hybrid-rest-pose.json`
- `assets/metadata/render_rig_pose.py`

## Deliverables

- `assets/metadata/source-03-hybrid-scanning-keyframes.json`
- `assets/metadata/render_rig_keyframes.py`
- `assets/rendered_previews/source-03-hybrid-keyframe-strip.png`
- individual keyframe PNGs under `assets/rendered_previews/source-03-hybrid-keyframes/`
- README updates with render commands.

## Keyframes

Create these named keyframes:

- `ready`
- `raise_pickaxe`
- `anticipation`
- `impact`
- `recoil`
- `recovery`

Each keyframe stores local transform deltas relative to the rest pose:

- body root offset and rotation
- head/helmet follow-through
- arm, paw, and pickaxe joint rotations
- leg compression and foot stabilization
- dirt/folder scene effect visibility where relevant

Avoid absolute world coordinates for connected mascot parts.

## Keyframe Renderer

Add `render_rig_keyframes.py` that:

- loads rig, rest pose, and keyframe metadata
- applies one named keyframe at a time
- renders individual stills
- renders a horizontal or grid keyframe strip with labels

Labels are acceptable in this plan-side review image; they are not runtime assets.

## Pose Rules

- The feet should stay visually grounded unless a keyframe intentionally shifts weight.
- The body should compress before impact and rebound after impact.
- The head and helmet should lag body motion slightly.
- The pickaxe should read clearly at raised, impact, and recovery poses.
- The sign and folder can remain scene-level props unless a keyframe explicitly uses them.

## Implementation Steps

1. Define keyframe metadata schema.
2. Add renderer that applies keyframe deltas through the hierarchy solver from phase 2.
3. Author the six keyframes with conservative first-pass values.
4. Render the keyframe strip.
5. Tune until every still reads as a plausible pose with connected sprites.
6. Document asset-specific blockers instead of generating new art immediately.

## Acceptance Checks

- All six keyframes render.
- Sprites stay attached in every keyframe.
- Pickaxe raised and impact poses are visually distinct.
- The mascot keeps a compact, readable silhouette.
- Remaining issues are classified as rig metadata, pose values, renderer limitation, or asset limitation.

## Known Risks

- Two-hand interaction with the pickaxe may need an inverse-kinematic-style constraint later.
- Some keyframes may prove that an alternate paw or forearm shape is needed.
