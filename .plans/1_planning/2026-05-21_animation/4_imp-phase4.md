# Animation Phase 4: Tweening And Loop Preview

## Goal

Interpolate between the approved keyframes and render a loop preview that tests timing, easing, and secondary effects.

## Scope

Plan-side animation metadata and preview rendering only. Do not change TreePie application source code.

## Prerequisite

Phase 3 must produce:

- `assets/metadata/source-03-hybrid-scanning-keyframes.json`
- `assets/rendered_previews/source-03-hybrid-keyframe-strip.png`

## Deliverables

- `assets/metadata/source-03-hybrid-scanning-animation.json`
- `assets/metadata/render_rig_animation.py`
- `assets/rendered_previews/source-03-hybrid-rigged-dig-loop.gif`
- frame PNGs under `assets/rendered_previews/source-03-hybrid-rigged-dig-loop-frames/`
- README updates with render commands.

## Animation Metadata Shape

Create `source-03-hybrid-scanning-animation.json` with:

- reference to rig, rest pose, and keyframe metadata
- ordered timeline entries mapping time to keyframe names
- easing per transition or per part track
- optional secondary effect tracks for dirt, rocks, folder, or chart reveal
- frame rate, duration, output frame directory, and GIF output path

Keep keyframe data separate from tween data so still poses can be reviewed independently.

## Timing Draft

Start with a 2.4 second loop:

- `0.00s`: ready
- `0.35s`: raise_pickaxe
- `0.55s`: anticipation
- `0.75s`: impact
- `1.00s`: recoil
- `1.35s`: recovery
- `2.40s`: ready

Use the loop preview to tune timing rather than locking these values too early.

## Easing Draft

- body and head: smooth ease-in-out
- pickaxe downswing: fast ease-in
- impact to recoil: sharp ease-out with slight overshoot
- recovery to ready: slow ease-in-out
- dust: opacity and scale burst around impact

## Renderer Requirements

`render_rig_animation.py` should:

- reuse the hierarchy solver from phase 2
- interpolate local keyframe deltas, not final absolute world positions
- support easing functions by name
- render PNG frames first
- assemble a GIF only after frames render
- optionally render marker-debug frames behind a flag if practical

## Implementation Steps

1. Define timeline and easing metadata.
2. Implement interpolation between named keyframes.
3. Render a first loop.
4. Inspect representative frames for broken attachments and bad timing.
5. Tune timeline, easing, and keyframe deltas.
6. Update `3_overall-plan.md` or post-implementation notes with any asset blockers discovered by animation.

## Acceptance Checks

- GIF loops without a visible reset jump.
- Attached sprites remain connected through the whole loop.
- Pickaxe motion reads as raise, swing, impact, and recovery.
- Dust/folder/chart effects do not hide sprite problems.
- The loop is good enough to evaluate animation direction before runtime integration.

## Known Risks

- Linear interpolation of rotations may not be enough for the pickaxe and wrists.
- A proper grouped or constrained two-hand hold may be needed before the loop looks production-ready.
- Runtime integration should wait until this plan-side loop is structurally sound.
