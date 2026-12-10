# Animation Handoff And AI-Assisted Workflow

## Purpose

This plan tree is for building the Badger Explorer scanning/loading animation as an asset-first 2D puppet pipeline.
Do not restart from runtime code. The intended flow is:

1. Generate visual direction and review keyframes with AI.
2. Generate puppet source sheets with separated parts.
3. Split parts into transparent sprites.
4. Define pivots, attachment points, hierarchy, and rest pose.
5. Author keyframes as rig-space deltas.
6. Tween those keyframes into preview frames/GIFs.
7. Only after the rig looks structurally sound, discuss runtime integration.

AI-generated video or full-frame animation should not be the production source. AI is used to create reference art and
sprite parts; animation is built by metadata, attachments, keyframes, and deterministic tweening.

## Current Visual Target

Use `assets/references/badger-explorer-direction-board.png` as the direction reference. Follow the Direction 2
"Badger Explorer" character:

- small competent badger filesystem explorer/miner
- olive explorer helmet with headlamp
- pickaxe as main scanning/digging prop
- blank wooden drive sign for dynamic runtime text
- compact radial disk-map motif
- clean app-mascot look, readable at loading-state size

All generated production assets should use a blank background. No forest, sky, card, captions, UI frame, scenic
landscape, baked path text, or presentation-board layout.

## Existing Plan Files

- `1_exploration.md`: initial exploration and concept direction.
- `2_asset_pipeline.md`: asset-first reset and generation pipeline.
- `3_overall-plan.md`: rigging plan based on pivots, attachments, hierarchy, keyframes, and tweening.
- `4_imp-phase1.md`: attachment metadata and marker renderer.
- `4_imp-phase2.md`: hierarchy-driven rest-pose assembly.
- `4_imp-phase3.md`: keyframe authoring from rest-pose deltas.
- `4_imp-phase4.md`: tweening and loop preview.
- `5_post-implementation-notes.md`: notes from completed phases.
- `6_handoff_ai_animation_workflow.md`: this file.

## Existing Assets

### References

- `assets/references/badger-explorer-direction-board.png`: source concept board copied from the exploration image.
- `assets/references/badger-explorer-style-lock-01.png`: first generated style-lock draft.

### Visual Keyframes

Stored under `assets/keyframes/scanning/`:

- `frame-01-ready.png`: neutral ready pose with pickaxe low.
- `frame-02-pickaxe-raised.png`: anticipation pose with pickaxe raised.
- `frame-03-impact.png`: compressed impact pose with dirt burst.
- `frame-04-discovery.png`: discovery pose with radial chart segment reveal.
- `frame-05-recovery.png`: recovery pose that should loop back to ready.

These are visual targets only. They are not the animation source.

### Puppet Source Sheets And Cutouts

- `source-01`: first broad puppet sheet. Useful as a pipeline proof, not production art.
- `source-02-strict`: stricter sheet with better torso, sign, prop, and chroma-key handling.
- `source-03-lower-body-pickaxe`: focused replacement sheet for lower body and pickaxe handle.
- `source-03-hybrid`: working test rig that mixes source-02 upper-body parts with source-03 replacements.

Important folders:

- `assets/puppet_parts/source_sheets/`: original generated magenta-background source sheets.
- `assets/puppet_parts/cutouts/`: alpha sheets and individual transparent PNGs.
- `assets/puppet_parts/cutouts/source-03-hybrid/`: current working sprite set.

### Metadata And Renderers

Main current files:

- `assets/metadata/source-03-hybrid-rig.json`: sprite paths, pivots, attachment points, hierarchy, z-order, scene parts.
- `assets/metadata/source-03-hybrid-rest-pose.json`: current hierarchy-driven neutral pose.
- `assets/metadata/source-03-hybrid-scanning-keyframes.json`: named keyframes as deltas from rest pose.
- `assets/metadata/source-03-hybrid-scanning-animation.json`: timeline, easing, FPS, and output paths.
- `assets/metadata/render_rig_markers.py`: renders pivot/attachment marker sheet.
- `assets/metadata/render_rig_pose.py`: resolves hierarchy and renders rest-pose previews.
- `assets/metadata/render_rig_keyframes.py`: renders individual keyframe stills and strip.
- `assets/metadata/render_rig_animation.py`: interpolates keyframes and renders frames/GIF.

Older proofing files still exist:

- layout-based `source-01-*`, `source-02-*`, and `source-03-hybrid-*` preview metadata
- `render_puppet_preview.py`
- `render_puppet_animation.py`

Use the rig-based renderer for current development. The old layout renderer is only a proofing artifact.

### Rendered Previews

Key outputs under `assets/rendered_previews/`:

- `source-03-hybrid-attachment-markers.png`
- `source-03-hybrid-rest-pose.png`
- `source-03-hybrid-rest-pose-markers.png`
- `source-03-hybrid-keyframe-strip.png`
- `source-03-hybrid-keyframes/`
- `source-03-hybrid-rigged-dig-loop.gif`
- `source-03-hybrid-rigged-dig-loop-frames/`

The current loop renders successfully, but it is a structural/timing review, not production quality.

## AI Generation Workflow

### 1. Style Lock

Goal: create one strong visual target before any sprite slicing.

Prompt source:

- `asset-prompts/01_style_lock.md`

Requirements:

- blank off-white background
- same Badger Explorer direction as the concept board
- one main three-quarter pose plus detail callouts
- no labels, cards, scenery, UI, logos, or baked text
- puppet-friendly shapes: clear head, torso, limbs, paws, helmet, pickaxe, sign

Acceptance:

- character reads as competent explorer, not generic cute animal
- helmet/headlamp/pickaxe/sign/radial chart language is stable
- silhouette is simple enough for small loading-state rendering

### 2. Visual Keyframe Generation

Goal: generate review poses before cutting sprites.

Prompt sources:

- `asset-prompts/02_scanning_keyframes.md`
- `asset-prompts/02_individual_frame_prompts.md`

Preferred order:

1. Generate individual frames first, using the same style-lock/reference images every time.
2. Only generate a combined pose sheet if individual frames are acceptable.

Each keyframe prompt must specify:

- same camera angle
- same character scale
- same baseline/foot contact height
- same lighting direction
- same blank background
- expected movement direction from prior pose
- whether the body is stretching upward, compressing downward, recoiling backward, or settling forward
- what props move with the character and what stays scene-anchored

Current target keyframes:

- `ready`
- `raise_pickaxe`
- `anticipation`
- `impact`
- `recoil`
- `recovery`

Visual keyframes should not include visible technical markers. They are for art direction. Technical markers are added
after cutout, in metadata and rendered marker overlays.

### 3. Puppet Source Sheet Generation

Goal: generate individual sprite parts on a flat chroma-key sheet.

Prompt sources:

- `asset-prompts/03_puppet_parts.md`
- `asset-prompts/04_puppet_parts_strict_pass.md`
- `asset-prompts/05_replacement_lower_body_pickaxe.md`

General requirements:

- flat solid magenta background `#ff00ff`
- all parts separated and non-overlapping
- generous padding around every part
- no labels, cast shadows, floor plane, gradients, UI, or scenery
- no `#ff00ff` inside any sprite
- consistent scale, outline thickness, lighting, and character identity
- hidden overlap at all joints, so rotations do not reveal missing art

Parts should be requested as isolated sprite parts, not as an assembled character. When a problem is specific, generate
only the replacement parts, not another full character sheet.

### 4. Cutout And Crop Pass

Goal: split source sheets into transparent sprites.

Current method:

- crop manifests live in `assets/metadata/*crop-manifest.json`
- `assets/metadata/split_source_sheet.py` removes chroma-key and crops named PNGs

Commands:

```text
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\split_source_sheet.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-02-strict-crop-manifest.json
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\split_source_sheet.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-03-lower-body-pickaxe-crop-manifest.json
```

After cropping, inspect dimensions and padding. A sprite with bad padding or hidden overlap should usually be regenerated
as a focused replacement part.

### 5. Marker And Rig Metadata

Goal: make all connection assumptions explicit.

Each sprite needs:

- `pivot`: local sprite coordinate used for rotation.
- `attachments`: named local points for sockets, child attachments, grips, contacts, and guides.
- `z_index`: draw order.
- optional notes/review flags where coordinates are guessed.

Marker kinds currently used:

- `root`: purple marker/cross for the whole rig anchor.
- `socket`: parent-side connection point.
- `attach`: child-side connection point.
- `grip`: paw/handle hold point.
- `contact`: ground or impact contact point.
- `guide`: non-connecting alignment guide.

Rendered overlay colors currently used:

- red cross: pivot on marker sheets.
- purple: rig root.
- blue: parent attachment/socket in pose overlays.
- green: child attachment in pose overlays.
- orange: connection line or grip marker.
- yellow: contact marker.
- gray: guide marker.

Important rule: do not ask image generation to bake these marker dots into production sprites. Keep clean sprites, then
store marker coordinates in JSON and render review overlays from metadata.

### 6. Direction And Motion Metadata

For every animated part or prop, the handoff should record the expected movement:

- direction in screen space: up/down/left/right, or diagonal vector
- rotation direction: clockwise/counter-clockwise in screen coordinates
- anchor point: pivot, socket, grip, or root
- whether it inherits parent movement
- whether it should lag/follow through relative to parent
- expected transform limits

Recommended future metadata fields:

```json
{
  "motion_guides": {
    "pickaxe_handle": {
      "primary_direction": "raised up-left, swing down-right toward impact",
      "rotation_direction": "clockwise on downswing",
      "anchor": "front_paw.grip_point",
      "requires_constraint": "rear paw should stay near rear_grip"
    },
    "head": {
      "primary_direction": "small follow-through opposite body bob",
      "rotation_direction": "leans down on impact, recovers upward"
    }
  }
}
```

The current rig does not yet include this field, but future agents should add it before more complex animation tuning.

### 7. Rest Pose

Goal: assemble the character from one root through parent-child attachments.

Current root:

- `body_torso.rig_root` at canvas position `[550, 560]`

Current hierarchy:

- torso owns head, arms, tail, thighs
- head owns helmet
- helmet owns headlamp strap
- strap owns lens
- arms own paws
- thighs own lower legs
- lower legs own feet
- front paw owns pickaxe handle
- pickaxe handle owns pickaxe head

Command:

```text
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\render_rig_pose.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-03-hybrid-rest-pose.json
```

Review both:

- clean rest pose
- marker overlay

Do not move to keyframes until the rest-pose proportions and attachments are acceptable.

### 8. Keyframe Authoring

Goal: keyframes should be deltas from the rest pose, not manually placed absolute sprites.

Current keyframe metadata:

- `assets/metadata/source-03-hybrid-scanning-keyframes.json`

Current renderer:

```text
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\render_rig_keyframes.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-03-hybrid-scanning-keyframes.json
```

Author keyframes by changing:

- `root_delta`
- `part_deltas`
- `scene_deltas`

Movement expectations:

- `ready`: compact neutral stance, pickaxe low.
- `raise_pickaxe`: body lifts, pickaxe moves up/behind, eyes focus on target.
- `anticipation`: body begins compressing into the strike.
- `impact`: body compresses, pickaxe reaches impact, dust/rocks appear.
- `recoil`: body and pickaxe rebound.
- `recovery`: body settles toward ready.

### 9. Tweening And Loop Preview

Goal: interpolate between approved keyframes.

Current animation metadata:

- `assets/metadata/source-03-hybrid-scanning-animation.json`

Current renderer:

```text
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\render_rig_animation.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-03-hybrid-scanning-animation.json
```

Current timing:

- `0.00s`: ready
- `0.35s`: raise_pickaxe
- `0.55s`: anticipation
- `0.75s`: impact
- `1.00s`: recoil
- `1.35s`: recovery
- `2.40s`: ready

Current FPS: `18`

Current output: 44 PNG frames plus `source-03-hybrid-rigged-dig-loop.gif`.

Tweening should interpolate local rig-space transforms. Do not interpolate final absolute world positions.

## Current Known Problems

### Leg Proportions Are Wrong

The latest visual review found that the legs are tiny compared to the torso. This is real.

Immediate evidence:

- `source-03-hybrid-rest-pose.json` scales both thighs to `0.39`.
- lower legs and feet inherit the thigh scale through the hierarchy, so the entire leg chain becomes too small.
- source-03 lower-body sprites are large enough as source images; the current rest-pose metadata is the likely first
  place to fix.

Next agent should start here:

1. Tune `left_thigh` and `right_thigh` scale in `source-03-hybrid-rest-pose.json`.
2. Re-render rest pose and rest-pose markers.
3. Adjust hip, knee, ankle attachments only if scaling exposes alignment problems.
4. Re-render keyframe strip and rigged loop after rest pose looks correct.
5. Document the new proportions in `5_post-implementation-notes.md`.

Do not regenerate leg assets until metadata tuning proves the source sprites cannot work.

### Arms Are Not True Upper-Arm/Forearm Rigs

Current arm sprites are combined upper/forearm placeholders:

- `arm_01.png`
- `arm_04.png`

This blocks clean overhead pickaxe motion. The `raise_pickaxe` keyframe reads more like a horizontal windup than a true
overhead lift.

### No True Two-Hand Handle Constraint

The front paw owns the pickaxe handle. The other paw is visually posed nearby but is not constrained to the rear grip.

A later pass should add either:

- a metadata constraint that keeps `back_paw.grip_point` near `pickaxe_handle.rear_grip`, or
- a more complete inverse-kinematic/handle ownership model.

### Pickaxe Motion Needs Better Rigging

The current loop is connected enough for timing review but not production quality. The pickaxe, wrists, and arms need
better constraints or better separated arm sprites before runtime integration.

### Chart Segments Should Be Deterministic

The generated chart wedges are not clean enough for production. Use deterministic vector/UI chart parts later rather
than relying on AI-generated radial segment images.

## Recommended Next Phases

### Phase 5: Proportion And Rest-Pose Repair

Objective: fix the badger proportions before more motion work.

Tasks:

- tune leg-chain scale and offsets
- render rest-pose marker overlay
- verify feet, hips, knees, and ankles still align
- update keyframes and loop after rest-pose changes

Acceptance:

- legs read as intentional short badger legs, not broken tiny appendages
- torso and lower body share one believable scale
- the root remains stable for later runtime placement

### Phase 6: Handle And Two-Hand Constraint

Objective: stop relying on visual-only second-hand placement.

Tasks:

- add constraint metadata for `back_paw.grip_point` to follow `pickaxe_handle.rear_grip`
- decide whether handle ownership should be front paw, rear paw, or a separate prop root
- render marker/debug frames around raise, impact, and recovery

Acceptance:

- both paws appear to hold the pickaxe through the loop
- pickaxe head remains attached to handle
- no visible wrist/handle separation during the downswing

### Phase 7: Focused Asset Replacement

Objective: regenerate only parts proven impossible to fix with metadata.

Possible replacement requests:

- true separated upper arms and forearms
- alternate paws with better grip poses
- cleaner lower-body parts if scale/overlap still fails
- deterministic chart segment/vector asset set

Avoid broad full-character regeneration unless the style itself has been rejected.

## Minimal Handoff Instructions For Another Agent

Read these files first:

1. `2_asset_pipeline.md`
2. `3_overall-plan.md`
3. `5_post-implementation-notes.md`
4. `6_handoff_ai_animation_workflow.md`
5. `assets/metadata/source-03-hybrid-rig.json`
6. `assets/metadata/source-03-hybrid-rest-pose.json`
7. `assets/metadata/source-03-hybrid-scanning-keyframes.json`
8. `assets/metadata/source-03-hybrid-scanning-animation.json`

Then inspect these previews:

1. `assets/rendered_previews/source-03-hybrid-rest-pose.png`
2. `assets/rendered_previews/source-03-hybrid-rest-pose-markers.png`
3. `assets/rendered_previews/source-03-hybrid-keyframe-strip.png`
4. `assets/rendered_previews/source-03-hybrid-rigged-dig-loop.gif`

First concrete continuation task:

Fix Phase 5, the lower-body proportion problem, by tuning rest-pose metadata and regenerating the rig previews. Do not
touch TreePie runtime source code yet.
