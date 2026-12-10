# Rendered Previews

Generated previews assembled from puppet-part cutouts and metadata.

## Files

- `source-01-ready-preview.png`: first rough ready-pose assembly test.
- `source-01-ready-preview-02.png`: improved ready-pose assembly test using the current layout metadata.
- `source-01-dig-loop.gif`: first looping animation preview rendered from transform tracks.
- `source-01-dig-loop-frames/`: PNG frames used to build the GIF.
- `source-02-strict-ready-preview.png`: rough assembly review from the stricter second source sheet.
- `source-03-hybrid-ready-preview.png`: source-02 upper-body parts combined with source-03 lower-body and handle
  replacements.
- `source-03-hybrid-dig-loop.gif`: rough motion preview using the source-03 hybrid layout.
- `source-03-hybrid-dig-loop-frames/`: PNG frames used to build the source-03 GIF.
- `source-03-hybrid-attachment-markers.png`: first rig marker sheet showing pivots, attachment points, grips, contacts,
  guides, and review flags.
- `source-03-hybrid-rest-pose.png`: first hierarchy-driven assembled rest pose.
- `source-03-hybrid-rest-pose-markers.png`: rest-pose overlay showing root and parent-child attachment alignment.
- `source-03-hybrid-keyframes/`: individual still PNGs for the named scanning keyframes.
- `source-03-hybrid-keyframe-strip.png`: labeled strip showing ready, raise/windup, anticipation, impact, recoil, and
  recovery.
- `source-03-hybrid-rigged-dig-loop.gif`: first hierarchy-driven loop interpolated between the named scanning
  keyframes.
- `source-03-hybrid-rigged-dig-loop-frames/`: PNG frames used to build the hierarchy-driven GIF.

## Current Read

The second preview proves the source-01 cutouts can be assembled through metadata-driven transforms. It is good enough to
start testing pivots and z-order, but not final art.

The first dig-loop GIF proves the metadata pipeline can render motion frames and looping previews. It is a timing and
transform test, not an art-quality animation.

The source-02 preview proves the second sheet can be chroma-keyed, split, and assembled through the same metadata path.
It also makes the remaining asset problems visible: legs are still merged with feet, the pickaxe handle is missing, and
the helmet/head placement needs manual tuning.

The source-03 hybrid preview proves the focused replacement pass fixed the missing lower-body and handle parts. The
current neutral pose is too tall, so the next improvement is metadata and rig tuning rather than another broad asset
sheet.

The marker sheet starts the rigging pass. It is not an assembled pose; it is for reviewing local sprite coordinates
before building the hierarchy-driven rest pose.

The rest-pose previews prove the mascot can now be assembled from a single root anchor through parent-child attachment
relationships. The second paw is still only visually posed near the held pickaxe; a proper two-hand constraint remains
for a later pass.

The keyframe strip proves the animation can now be authored as rest-pose deltas. The raise pose currently reads more as
a windup than an overhead lift because the available arm sprites are combined upper/forearm placeholders.

The rigged dig-loop GIF proves the phase-3 keyframes can be tweened in local rig space without going back to detached
absolute transforms. The loop is good enough for timing review, but the current pickaxe hold still depends on one paw
owning the handle and the other paw being visually posed nearby.

## Known Issues

- The torso source still includes attached legs, so leg animation will require a cleaner second source sheet.
- Arm/paw parts can be posed, but the generated shapes are not yet ideal for natural shoulder and wrist joints.
- Chart segment parts do not form a clean radial chart yet; these likely need deterministic vector/UI assets rather than
  image-generated wedges.
- The current motion test has visible limb separation because there is no parent-child transform hierarchy and the
  generated limb cutouts do not have enough overlap at the joints.
- Source-02 is better for torso and prop separation but is still not a final rig source.
- Source-03 separated the lower body, but grouped transforms are still needed so limbs, paws, handle, helmet, and head
  stay connected through motion.
- The hierarchy-driven loop still needs either cleaner separated arm sprites or a two-hand handle constraint before the
  pickaxe motion will read as a production-quality overhead swing.
