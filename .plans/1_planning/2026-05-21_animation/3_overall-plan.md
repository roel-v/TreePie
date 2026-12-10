# Animation - Overall Rigging Plan

## Position

The current previews are not improving because the pipeline is missing an explicit rig. More generated art will not fix
that by itself. The next work should define how sprites attach to each other, how a neutral pose is assembled, how
keyframes are authored, and only then how tweening works between those keyframes.

Use the existing `source-03-hybrid` asset set as the test rig. Treat it as good enough for rigging decisions, not as
final art.

## Core Model

Each sprite needs two kinds of metadata:

- `pivot`: the local point the sprite rotates around.
- `attachments`: named local points where child sprites or held props connect.

Each connection then needs:

- parent part and parent attachment
- child part and child attachment or child pivot
- local rotation offset
- local position offset
- z-order rule for that relationship

The renderer should not place every sprite independently. It should compose a hierarchy from a single root anchor, then
calculate child world transforms from parent world transforms.

## Root Anchor

Anchor the whole mascot at a stable `rig_root` point on the canvas. For the badger, use a pelvis/body-center root rather
than the feet:

- the body can bob during digging
- legs can adjust under the body
- head, helmet, arms, paws, and pickaxe can inherit body motion
- the final runtime can place the whole mascot beside the scan/progress chart by moving one root

The sign, folder, dirt effects, and chart effects should be separate scene-level objects unless a specific animation
requires them to be held by the mascot.

## Attachment Map

Start with these named points.

Torso:

- `neck_socket`
- `left_shoulder_socket`
- `right_shoulder_socket`
- `left_hip_socket`
- `right_hip_socket`
- `tail_socket`
- `belt_center`

Head:

- `neck_attach`
- `helmet_attach`
- `left_ear_socket`
- `right_ear_socket`
- `eye_line`
- `snout_socket`

Helmet:

- `head_attach`
- `lamp_strap_attach`

Arms:

- upper arm: `shoulder_attach`, `elbow_socket`
- forearm: `elbow_attach`, `wrist_socket`
- paw: `wrist_attach`, `grip_point`

Legs:

- thigh: `hip_attach`, `knee_socket`
- lower leg: `knee_attach`, `ankle_socket`
- foot: `ankle_attach`, `ground_contact`

Pickaxe:

- handle: `top_attach`, `bottom_attach`, `front_grip`, `rear_grip`, `head_attach`
- head: `handle_attach`, `impact_tip`

## Planned Steps

1. Attachment definition

   Create a metadata file that records pivots and attachment points for each sprite in local image coordinates. Render a
   review image with colored markers and labels over each sprite sheet so the attachment decisions are visible.

2. Rest-pose assembly

   Define one `ready` pose from relationships, not independent sprite positions. The pose should solve each child
   transform so the child attachment lands on the parent attachment, plus a local rotation/offset. Render an overlay that
   shows attachment-point alignment.

3. Keyframe pose pass

   Define explicit scanning keyframes using the same rig:

   - `ready`
   - `raise_pickaxe`
   - `anticipation`
   - `impact`
   - `recoil`
   - `recovery`

   Keyframes should store transform deltas per part or joint relative to the rest pose. Do not animate by manually
   editing absolute sprite positions.

4. Tweening pass

   Add interpolation only after keyframes look correct. Use easing per track:

   - smooth ease for body bob and head follow-through
   - sharper ease-in for pickaxe downswing
   - short overshoot/recoil after impact
   - opacity/scale tracks for dirt and discovery effects

5. Validation previews

   Render three kinds of previews:

   - attachment-marker sheet
   - still keyframe strip
   - final loop GIF

   A preview is acceptable only when the sprites stay connected through motion and the silhouette reads like the
   approved Badger Explorer concept.

## Implementation Phases

- `4_imp-phase1.md`: rig schema and attachment-marker renderer.
- `4_imp-phase2.md`: hierarchy-driven rest pose assembly.
- `4_imp-phase3.md`: keyframe pose metadata and keyframe strip renderer.
- `4_imp-phase4.md`: tweening metadata and rigged loop preview.

## Metadata Deliverables

Use names like these under `assets/metadata/`:

- `source-03-hybrid-rig.json`: sprite paths, pivots, attachments, hierarchy, and default z-order.
- `source-03-hybrid-rest-pose.json`: assembled neutral/ready pose.
- `source-03-hybrid-scanning-keyframes.json`: named keyframes.
- `source-03-hybrid-scanning-animation.json`: tween/easing tracks and event effects.

Use names like these under `assets/rendered_previews/`:

- `source-03-hybrid-attachment-markers.png`
- `source-03-hybrid-keyframe-strip.png`
- `source-03-hybrid-rigged-dig-loop.gif`

## Asset Change Rule

Do not regenerate broad character sheets while rigging. Change assets only when the rigging pass proves a specific part
cannot work, such as:

- no usable hidden overlap at a joint
- attachment point would need to sit outside the drawn sprite
- part silhouette breaks in every plausible rotation
- missing alternate hand, eye, or mouth shape blocks a required keyframe

When that happens, request only the specific replacement part instead of another full sheet.

## Open Implementation Notes

The current preview renderer applies independent transforms. It is fine for source-sheet proofing, but the next renderer
needs hierarchical transform composition and attachment-marker overlays. That can remain plan-side tooling until the rig
and keyframes are stable enough to discuss runtime integration.
