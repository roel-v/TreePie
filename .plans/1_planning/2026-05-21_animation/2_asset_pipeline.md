# Animation - Asset Pipeline

## Reset

The procedural OpenGL mascot prototype was removed. The next work should not start from runtime code. The first milestone
is a proper asset pack that can support keyframe review, interpolation, and later runtime composition.

## Target

Create a clean 2D puppet animation asset set for the Badger Explorer scanning state.

The existing concept board in `assets/references/badger-explorer-direction-board.png` is the visual reference for the
character direction. Use the Badger Explorer direction from that board, but do not keep its scenic backgrounds, cards,
labels, or presentation layout. Generated assets need blank backgrounds suitable for cutout and runtime composition.

The asset set must support:

- hand-authored keyframe review before runtime integration
- individual body-part layers with stable pivots
- generated in-between frames from transforms, not AI-generated video frames
- dynamic text on a blank drive sign
- later replacement of rough generated parts with cleaned production art

## Output Folder Shape

```text
.plans/1_planning/2026-05-21_animation/assets/
  references/
  keyframes/
    scanning/
  puppet_parts/
    source_sheets/
    cutouts/
  metadata/
  rendered_previews/
```

## Asset Sequence

1. Style lock

   Generate one high-quality Badger Explorer style sheet that defines proportions, helmet/headlamp, pickaxe, blank sign,
   radial chart palette, and the clean app-mascot look.

2. Scanning keyframes

   Generate a five-frame scanning pose sheet:

   - ready stance
   - pickaxe raised
   - impact
   - dirt puff and chart segment reveal
   - recovery stance

   These are for visual approval, not for direct frame animation.

3. Puppet source sheet

   Generate separated parts on a flat chroma-key background with consistent scale:

   - body
   - head
   - ears
   - helmet
   - headlamp
   - eyes open
   - eyes closed
   - snout/mouth
   - left upper arm
   - left forearm
   - right upper arm
   - right forearm
   - paws
   - legs/feet
   - tail
   - pickaxe
   - blank drive sign
   - dirt puffs
   - folder icon
   - radial chart segment overlays

   Status: first draft generated as `assets/puppet_parts/source_sheets/badger-explorer-puppet-parts-source-01.png`.
   Second stricter pass generated as
   `assets/puppet_parts/source_sheets/badger-explorer-puppet-parts-source-02-strict.png`.
   Focused lower-body and pickaxe replacement pass generated as
   `assets/puppet_parts/source_sheets/badger-explorer-puppet-parts-source-03-lower-body-pickaxe.png`.

4. Cutout pass

   Remove chroma-key backgrounds, split the source sheet into individual PNGs, and keep a copy of the original sheet.

   Status: first alpha sheet and rough individual cutouts generated under `assets/puppet_parts/cutouts/`.
   Source-02 alpha sheet and individual cutouts generated under `assets/puppet_parts/cutouts/source-02-strict/`.
   Source-03 alpha sheet and replacement cutouts generated under
   `assets/puppet_parts/cutouts/source-03-lower-body-pickaxe/`.

5. Metadata pass

   Define each part's pivot, default position, z-index, and expected transform limits.

   Status: first ready-pose layout metadata created as `assets/metadata/source-01-ready-layout.json`.
   Source-02 crop manifest and a rough ready-pose layout created as `assets/metadata/source-02-strict-crop-manifest.json`
   and `assets/metadata/source-02-strict-ready-layout.json`.
   Source-03 crop manifest, hybrid cutout folder, hybrid ready layout, and hybrid loop metadata created for review.

6. Preview render

   Use the parts and metadata to render static keyframes and a looping preview. This is the first point where runtime
   animation code should be discussed.

   Status: first static assembly previews and first transform-track loop rendered under `assets/rendered_previews/`.
   Source-02 static assembly review rendered as `assets/rendered_previews/source-02-strict-ready-preview.png`.
   Source-03 hybrid static preview and loop rendered as
   `assets/rendered_previews/source-03-hybrid-ready-preview.png` and
   `assets/rendered_previews/source-03-hybrid-dig-loop.gif`.

## Current Pipeline Finding

The source-01 cutouts are good enough to prove the pipeline, but not good enough for production animation. The next
asset-generation pass should request a stricter puppet sheet with:

- torso separated from legs and feet
- upper arms, forearms, and paws with larger hidden overlap at joints
- neutral limb shapes that rotate cleanly around shoulder, elbow, and wrist pivots
- deterministic radial chart/vector parts instead of generated irregular wedges
- no decorative dirt or sparkle artifacts baked into the character parts

The source-02 strict pass improves the torso separation, part padding, prop separation, blank sign, and removable
chroma-key background. It still is not production-ready:

- the generated legs are still combined leg/foot parts instead of separate thighs and feet
- the pickaxe handle was not generated as a clean usable handle
- the head/helmet/strap alignment needs manual layout tuning
- the assembly preview proves the new parts can be split, but the pose is not animation-ready

Next asset pass should focus narrowly on replacement lower-body and pickaxe-handle parts rather than regenerating the
entire character sheet again.

The source-03 focused pass fixes the missing separate lower-body and pickaxe-handle assets:

- thighs, lower legs, and feet now exist as separate parts with socket overlap
- straight and diagonal wooden pickaxe handles are available without a baked metal head
- a source-03 hybrid preview can assemble source-02 upper-body parts with source-03 replacements
- the source-03 hybrid dig loop proves the new handle and separated legs work in the metadata renderer

The next work should be rig/metadata tuning, not more broad AI generation. The detailed plan is in
`3_overall-plan.md`:

- shorten and pose the source-03 lower body into the squat badger silhouette from the concept board
- tune pivots and z-order for the hip, knee, ankle, and paw/handle contact points
- add parent-child transform support or grouped transforms so handle, head, helmet, and paws stay connected
- keep radial chart pieces deterministic instead of image-generated wedges

## Quality Bar

- The badger must look like a competent explorer, not a generic cute animal.
- Shape language must stay simple enough for small loading-state rendering.
- The same character must be recognizable across all keyframes and parts.
- Backgrounds must be blank: no forest, no sky, no dirt field, no UI card, no caption area, no scene frame.
- No baked path text.
- No full-frame AI animation as the production source.
- No painterly fur, photorealism, or noisy storybook background.

## First Generation Prompts

- `asset-prompts/01_style_lock.md`
- `asset-prompts/02_scanning_keyframes.md`
- `asset-prompts/02_individual_frame_prompts.md`
- `asset-prompts/03_puppet_parts.md`
- `asset-prompts/04_puppet_parts_strict_pass.md`
- `asset-prompts/05_replacement_lower_body_pickaxe.md`

The first actual image generation should start with the style lock. After that, generate individual frames from
`02_individual_frame_prompts.md` before trying a combined pose sheet. Puppet parts should only be generated after the
frame designs are acceptable.
