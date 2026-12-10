# 04 Puppet Parts Strict Pass Prompt

Use case: stylized-concept
Asset type: puppet animation source sheet, second pass

Input images:
Use `assets/references/badger-explorer-direction-board.png` as the style and subject reference. Use
`assets/puppet_parts/source_sheets/badger-explorer-puppet-parts-source-01.png` only as a negative/process reference:
preserve the character direction, but fix the production issues from that first sheet.

Primary request:
Create a stricter puppet-parts source sheet for the Badger Explorer scanning animation. This pass is for clean cutout
production, not a presentation image and not a full-frame animation.

Parts:
- torso only, including harness and belt, with no attached legs, arms, head, or tail
- head only
- left ear and right ear
- helmet shell, headlamp strap, and headlamp lens as separate pieces
- eyes open pair and closed/blink eyes pair
- snout/mouth expression
- left upper arm, left forearm, right upper arm, right forearm
- left paw and right paw
- left thigh, right thigh, left foot, right foot
- tail
- pickaxe handle and pickaxe head as separate pieces
- blank wooden drive sign face and sign post as separate pieces
- three separate dirt puff shapes and six separate rock chips
- small folder icon

Style/medium:
Clean vector-like 2D cartoon app mascot, friendly but competent explorer, crisp silhouette, soft minimal shading,
controlled outlines, the same proportions and costume as the approved Badger Explorer direction. Avoid painterly fur;
fur should read as simple clean shape groups suitable for a small loading-state mascot.

Composition/framing:
Orthographic parts sheet on a perfectly flat solid chroma-key magenta background (#ff00ff). Arrange every part
separately with generous padding. No shadows, no floor plane, no gradients, no texture in the background, no scene, no
labels, no captions, no UI cards.

Joint and rigging requirements:
- Every limb segment needs extra hidden overlap at the socket end so rotation does not expose missing art.
- Upper arms need rounded shoulder overlap.
- Forearms need elbow overlap and wrist overlap.
- Paws should be separate and able to rotate independently.
- Thighs and feet should be separate from the torso.
- Torso should include clear shoulder and hip sockets, but no complete attached limbs.
- The sign face must be blank and broad enough for dynamic runtime text.
- Pickaxe handle and head must be separate, with clean overlap where they will be assembled.

Color palette:
Badger black, charcoal, warm white, olive helmet, muted brass headlamp, warm wood sign, restrained explorer gear colors.
Do not use #ff00ff inside any subject.

Text:
No visible text. The sign must be blank.

Constraints:
All parts must share one consistent scale, one lighting direction, and one character identity. Keep edges clean for
chroma-key removal. Keep the full subject inside the frame with no cropping at image edges.

Avoid:
An assembled full character, overlapping parts, merged torso-and-legs, merged arm-and-paw pieces, missing hidden joint
areas, radial chart wedges, decorative sparkle artifacts, baked path text, transparent-looking background, cast shadows,
watermarks, labels, scenic background, trees, flowers, UI cards, caption text, photorealism.
