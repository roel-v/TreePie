# Animation - Post-Implementation Notes

## Phase 1

Implemented the first explicit rig metadata pass for `source-03-hybrid`.

Created:

- `assets/metadata/source-03-hybrid-rig.json`
- `assets/metadata/render_rig_markers.py`
- `assets/rendered_previews/source-03-hybrid-attachment-markers.png`

The rig JSON now records pivots, named attachment points, a first hierarchy, and scene-level props. Uncertain attachment
coordinates are marked with `review: true` so phase 2 can tune them against the assembled rest pose.

Verification:

```text
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\render_rig_markers.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-03-hybrid-rig.json
```

The marker sheet renders successfully and is readable enough for attachment review.

Notes for phase 2:

- Several coordinates are intentionally approximate, especially shoulders, hips, knees, ankles, and pickaxe grips.
- Current arm sprites are still combined upper/forearm placeholders, so elbow points are guides rather than true joint
  boundaries.
- The next phase should prove whether the hierarchy can align from one root before changing assets again.

## Phase 2

Implemented the first hierarchy-driven rest-pose renderer and rest-pose metadata.

Created:

- `assets/metadata/source-03-hybrid-rest-pose.json`
- `assets/metadata/render_rig_pose.py`
- `assets/rendered_previews/source-03-hybrid-rest-pose.png`
- `assets/rendered_previews/source-03-hybrid-rest-pose-markers.png`

The renderer resolves mascot parts from one root anchor through parent-child attachment pairs. It renders both a clean
preview and a marker overlay showing parent/child attachment alignment.

Verification:

```text
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\render_rig_markers.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-03-hybrid-rig.json
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\render_rig_pose.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-03-hybrid-rest-pose.json
```

The rest pose renders successfully. The mascot is assembled from the root anchor, and the marker overlay shows the main
connections at neck, headgear, shoulders, hips, knees, ankles, front paw, handle, and pickaxe head.

Deviations and notes:

- The pickaxe handle attachment was corrected in `source-03-hybrid-rig.json` so the head attaches to the upper end of
  the handle in the upright rest pose.
- The front paw owns the pickaxe for this phase. The second paw is only visually posed nearby; a true two-hand
  constraint is deferred.
- Upper arms are still combined arm sprites, so elbow markers remain informational rather than true child joints.

## Phase 3

Implemented named scanning keyframes on top of the hierarchy-driven rest pose.

Created:

- `assets/metadata/source-03-hybrid-scanning-keyframes.json`
- `assets/metadata/render_rig_keyframes.py`
- `assets/rendered_previews/source-03-hybrid-keyframes/`
- `assets/rendered_previews/source-03-hybrid-keyframe-strip.png`

The keyframe metadata stores deltas relative to `source-03-hybrid-rest-pose.json`: root deltas, per-part transform
deltas, and scene-effect deltas. The renderer applies one keyframe at a time through the same hierarchy solver used by
phase 2, writes individual still PNGs, and creates a labeled review strip.

Verification:

```text
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\render_rig_keyframes.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-03-hybrid-scanning-keyframes.json
```

The renderer produced all six keyframes:

- `ready`
- `raise_pickaxe`
- `anticipation`
- `impact`
- `recoil`
- `recovery`

Deviations and notes:

- The `raise_pickaxe` still currently reads as a horizontal windup rather than a true overhead lift.
- Impact and recoil are visually distinct and include dust/rock scene deltas.
- Connected mascot parts remain attached through the still poses.
- A true overhead raise likely needs either separated upper-arm/forearm sprites or a two-hand/handle constraint in a
  later pass.

## Phase 4

Implemented the first hierarchy-driven tween loop from the named scanning keyframes.

Created:

- `assets/metadata/source-03-hybrid-scanning-animation.json`
- `assets/metadata/render_rig_animation.py`
- `assets/rendered_previews/source-03-hybrid-rigged-dig-loop-frames/`
- `assets/rendered_previews/source-03-hybrid-rigged-dig-loop.gif`

The animation metadata keeps tween timing separate from still-pose keyframes. The renderer loads the phase-3 keyframes,
interpolates their local rig-space transforms with named easing functions, renders PNG frames first, and assembles a
looping GIF after all frames succeed.

Verification:

```text
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\render_rig_animation.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-03-hybrid-scanning-animation.json
```

The renderer produced 44 PNG frames and `source-03-hybrid-rigged-dig-loop.gif`.

Deviations and notes:

- First and last frames are close enough for a timing-review loop without an obvious reset jump.
- The loop now uses the parent-child rig solver instead of absolute per-sprite transforms, so the main mascot hierarchy
  remains structurally connected through motion.
- The pickaxe still reads as a windup/swing rather than a clean overhead dig because the current arm sprites are
  combined placeholders and there is no two-hand handle constraint yet.
- The next improvement should be either a handle/second-paw constraint in metadata or cleaner separated upper-arm,
  forearm, and paw source sprites before runtime integration.

Follow-up correction:

- The initial rest pose accidentally scaled both thigh roots to `0.39`. Because child scale is inherited, that also
  shrank the lower legs and feet. The thigh root scale is now `0.55`, and the keyframe strip crop has been expanded so
  the corrected feet remain visible in review previews.
