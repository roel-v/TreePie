# Animation - Exploration

## Goal

Explore TreePie animation work after the scanner and Unicode cleanup settles.

## Current Context

The application already has animation-related globals and message-loop branches, but animation is effectively not
implemented. Recent UI work focused on centering the startup logo/status text and reducing resize jitter.

Update after the first prototype attempt: do not proceed with runtime animation code yet. The rough procedural OpenGL
mascot path was removed. The next step is an asset-first pipeline: style lock, scanning keyframes, puppet parts, cutouts,
metadata, then preview rendering.

## Things To Verify

- What `gbAnimate`, `gbCreate`, and the existing message loop were originally intended to do.
- Whether animation should apply to startup, layout transitions, hover highlighting, drill-down navigation, or all of
  these.
- Whether redraw timing should use a Windows timer, a render loop, or invalidation from state changes.
- Whether current OpenGL immediate-mode rendering is sufficient for simple transitions.
- How resize handling should interact with animated transforms to avoid text or logo jitter.

## Candidate Prototype

Start with a minimal animation pass:

- Add a small animation clock/state object.
- Animate drill-down or hover transitions without changing scan behavior.
- Keep rendering deterministic when no animation is active.
- Measure whether redraws remain responsive on large trees.

## Risks

- The current renderer is immediate-mode OpenGL and already has some layout assumptions.
- Animating too much during scans could make slow scans feel worse instead of better.
- Animation should not obscure file-size readability or make hover/selection imprecise.

# Tree Pie Mascot Animation System

## Goal

Modernize the Tree Pie branding while preserving the recognizable radial filesystem visualization concept.

The selected direction combines:

* A modern radial disk visualization aesthetic
* A friendly badger mascot
* Procedural layered animation instead of hand-drawn frame animation
* Dynamic runtime-generated UI elements

The animation should function as a scanning/loading state while Tree Pie scans directories and calculates disk usage.

The intended emotional tone is:

* Friendly
* Curious
* Competent
* Technical but approachable

The mascot should feel like a filesystem explorer/miner.

---

# Core Branding Direction

## Selected Direction

"Badger Explorer"

A small badger explores and excavates the filesystem.

The radial Tree Pie chart becomes:

* a discovered underground structure
* a filesystem excavation map
* a layered radial visualization

The badger uncovers files and folders while the chart grows.

---

# Visual Style

## Style Goals

Avoid:

* photorealism
* painterly storybook rendering
* overly childish mascot art
* highly detailed fur rendering

Prefer:

* clean 2D cartoon rendering
* vector-like readability
* soft shading
* consistent silhouettes
* strong shape language
* transparent backgrounds
* layered puppet-friendly construction

Target style references:

* modern app mascots
* indie game UI art
* Duolingo-like clarity (but less childish)
* clean SVG/vector illustration aesthetics

---

# Technical Animation Direction

## Important Design Decision

Do NOT use AI-generated full-frame animation.

Instead:

Use procedural layered puppet animation.

The character is assembled from separate image layers.

Animation is generated through:

* rotation
* translation
* scaling
* opacity changes
* sprite swapping

This enables:

* consistent character appearance
* dynamic runtime text
* deterministic rendering
* lightweight animation loops
* easier integration into the application

---

# Planned Animation Structure

## Main Scanning Loop

Length:

* approximately 2-3 seconds
* looping seamlessly

Actions:

1. Badger raises pickaxe
2. Pickaxe swings downward
3. Dirt particles appear
4. Radial chart gains a segment
5. Badger body bobs slightly
6. Repeat

The animation should feel alive even though only a few parts are moving.

---

# Animation States

## idle

Badger stands next to blank chart.

Possible actions:

* blinking
* breathing
* looking around

---

## scanning

Main digging loop.

Includes:

* digging
* dirt particles
* chart growth
* filesystem discovery effects

---

## large_folder_found

Accent animation.

Badger lifts a large folder icon out of the ground.

The folder then moves into the radial chart.

---

## complete

Badger proudly sits or stands next to completed Tree Pie chart.

Subtle idle motion only.

---

## error

Badger appears confused.

Possible props:

* broken map
* question mark sign
* tangled folder icon

---

# Runtime Dynamic Elements

## Dynamic Drive Sign

The sign shown near the badger should NOT contain baked text.

Instead:

* the sign is rendered blank
* the application renders drive/path text dynamically
* text is perspective-transformed onto the sign surface

Examples:

* C:\
* D:\
* E:\Projects
* \NAS\Media

---

# Sign Metadata Format

Store the sign face as a quadrilateral instead of a single angle.

Example:

```json
{
  "part": "drive_sign",
  "text_quad": {
    "top_left": [38, 28],
    "top_right": [162, 16],
    "bottom_right": [170, 74],
    "bottom_left": [44, 88]
  }
}
```

This allows:

* skew
* rotation
* perspective correction
* accurate text warping

---

# Recommended Asset Pipeline

## Phase 1 - Character Design

Generate transparent-background assets:

* neutral pose
* digging pose
* holding sign
* holding folder
* completed pose

---

## Phase 2 - Puppet Parts

Generate separate transparent layers:

* body
* head
* ears
* eyes open
* eyes closed
* mouth variations
* upper arms
* forearms
* paws
* tail
* pickaxe
* sign
* dirt particles
* folder icons
* chart overlays

Each part should:

* share identical art style
* use same scale/proportions
* align to consistent pivots

---

# Part Metadata

Each movable part requires metadata.

Example:

```json
{
  "part": "right_forearm",
  "image": "right_forearm.png",
  "pivot": [42, 18],
  "default_position": [312, 224],
  "default_rotation": -20,
  "z_index": 40
}
```

---

# Procedural Animation Format

Example structure:

```json
{
  "duration_seconds": 2.4,
  "loop": true,
  "tracks": [
    {
      "part": "body",
      "property": "position_y",
      "keys": [
        [0.0, 0],
        [0.3, -4],
        [0.6, 2],
        [1.2, 0],
        [2.4, 0]
      ]
    }
  ]
}
```

---

# Rendering Architecture

## Recommended Approach

Use layered runtime composition.

Potential implementation paths:

### Option A - WebView2 + HTML/CSS/SVG

Pros:

* easy transforms
* SVG radial chart rendering
* flexible runtime text
* quick iteration

Cons:

* embedded browser dependency

---

### Option B - Rive

Pros:

* purpose-built for puppet animation
* state machines
* lightweight runtime
* interactive parameters

Cons:

* initial rigging required

---

### Option C - Procedural Sprite Sheet Renderer

Generate sprite sheets automatically from layered parts.

Pros:

* simplest runtime integration
* deterministic output
* no runtime animation engine

Cons:

* less flexible

---

# Recommended First Milestone

Implement only:

* transparent-background digging badger loop
* no chart initially
* no advanced effects

Required parts:

* body
* head
* left arm
* right upper arm
* right forearm
* pickaxe
* dirt puff
* blinking eyes
* blank sign

Animation features:

* arm swing
* body bob
* pickaxe swing
* dirt particle fade
* blinking

Once stable:

Add:

* radial chart growth
* folder discovery effects
* dynamic sign text
* completion states

---

# Important Principle

Use AI for:

* concept art
* character design
* pose sheets
* layered assets

Use procedural transforms for:

* animation
* consistency
* runtime interaction
* progress synchronization

Avoid relying on AI to generate full continuous animation sequences.

The system should behave more like a game character rig than a rendered movie.
