# Animation Metadata

Metadata and helper scripts for turning generated assets into reviewable puppet assemblies.

## Files

- `source-01-crop-manifest.json`: crop boxes for splitting the first alpha source sheet.
- `source-02-strict-crop-manifest.json`: crop boxes for splitting the stricter second alpha source sheet.
- `source-03-lower-body-pickaxe-crop-manifest.json`: crop boxes for the focused replacement-parts sheet.
- `split_source_sheet.py`: crops named transparent PNG parts from the alpha sheet.
- `source-03-hybrid-rig.json`: first explicit rig metadata with pivots, attachment points, hierarchy, and scene parts.
- `render_rig_markers.py`: renders a contact sheet with pivot and attachment markers from rig metadata.
- `source-03-hybrid-rest-pose.json`: first hierarchy-driven rest pose using the source-03 hybrid rig.
- `render_rig_pose.py`: resolves parent-child attachments from one root and renders pose previews with optional markers.
- `source-03-hybrid-scanning-keyframes.json`: first named scanning keyframes as deltas from the rest pose.
- `render_rig_keyframes.py`: renders individual keyframe stills and a labeled keyframe strip.
- `source-03-hybrid-scanning-animation.json`: timeline, easing, frame rate, and output paths for the rigged scanning loop.
- `render_rig_animation.py`: interpolates named keyframes through the hierarchy solver and renders frames plus a GIF.
- `source-01-ready-layout.json`: first pivot, z-index, transform, and composition layout for a ready-pose preview.
- `source-02-strict-ready-layout.json`: rough assembly layout for reviewing the stricter second source sheet.
- `source-03-hybrid-ready-layout.json`: hybrid layout using source-02 upper-body parts and source-03 replacement parts.
- `render_puppet_preview.py`: renders a preview PNG from a layout JSON file.
- `source-01-dig-loop-animation.json`: first animation-track test for the digging loop.
- `source-03-hybrid-dig-loop-animation.json`: rough loop test for the hybrid source-03 rig.
- `render_puppet_animation.py`: renders PNG frames and a looping GIF from animation-track metadata.

## Run

```text
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\render_puppet_preview.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-01-ready-layout.json
```

The layout JSON stores each part's source image, pivot, canvas position, rotation, scale, and z-index.

Source-02 split:

```text
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\split_source_sheet.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-02-strict-crop-manifest.json
```

Source-02 preview:

```text
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\render_puppet_preview.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-02-strict-ready-layout.json
```

Source-03 split:

```text
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\split_source_sheet.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-03-lower-body-pickaxe-crop-manifest.json
```

Source-03 hybrid preview and loop:

```text
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\render_puppet_preview.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-03-hybrid-ready-layout.json
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\render_puppet_animation.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-03-hybrid-dig-loop-animation.json
```

Rig attachment marker review:

```text
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\render_rig_markers.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-03-hybrid-rig.json
```

This writes `assets/rendered_previews/source-03-hybrid-attachment-markers.png`. Blue markers are sockets, green markers
are child attachment points, orange markers are grips, yellow markers are contacts, gray markers are guides, red crosses
are pivots, and purple markers are rig roots. Markers drawn as hollow crossed circles are intentionally flagged for
review in the JSON.

Hierarchy-driven rest pose:

```text
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\render_rig_pose.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-03-hybrid-rest-pose.json
```

This writes `assets/rendered_previews/source-03-hybrid-rest-pose.png` and
`assets/rendered_previews/source-03-hybrid-rest-pose-markers.png`. Blue markers are parent attachment locations, green
markers are child attachment locations, orange lines show the intended connection, and the purple cross marks the root.

Scanning keyframe strip:

```text
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\render_rig_keyframes.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-03-hybrid-scanning-keyframes.json
```

This writes individual keyframe PNGs under `assets/rendered_previews/source-03-hybrid-keyframes/` and the labeled strip
`assets/rendered_previews/source-03-hybrid-keyframe-strip.png`.

Rigged scanning loop:

```text
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\render_rig_animation.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-03-hybrid-scanning-animation.json
```

This interpolates the named keyframes in local rig space, writes frame PNGs under
`assets/rendered_previews/source-03-hybrid-rigged-dig-loop-frames/`, and assembles
`assets/rendered_previews/source-03-hybrid-rigged-dig-loop.gif`.

```text
uv run --with pillow python .plans\1_planning\2026-05-21_animation\assets\metadata\render_puppet_animation.py .plans\1_planning\2026-05-21_animation\assets\metadata\source-01-dig-loop-animation.json
```

The animation JSON applies additive offsets and rotations to the base layout, then writes both a frame directory and a
GIF preview.
