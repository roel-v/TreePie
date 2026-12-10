import json
import math
import shutil
import sys
from copy import deepcopy
from pathlib import Path

from PIL import Image

from render_puppet_preview import hex_color, transform_about_pivot


def lerp(a, b, t):
    return a + (b - a) * t


def smoothstep(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3.0 - 2.0 * t)


def value_at(keys, seconds):
    if not keys:
        return 0
    if seconds <= keys[0][0]:
        return keys[0][1]
    for index in range(1, len(keys)):
        start_time, start_value = keys[index - 1]
        end_time, end_value = keys[index]
        if seconds <= end_time:
            span = end_time - start_time
            if span <= 0:
                return end_value
            t = smoothstep((seconds - start_time) / span)
            return lerp(start_value, end_value, t)
    return keys[-1][1]


def part_index(layout):
    return {part["name"]: part for part in layout["parts"]}


def ensure_track_part(layout, track):
    parts = part_index(layout)
    if track["part"] in parts:
        return parts[track["part"]]

    if "base" not in track or "image" not in track:
        raise ValueError(f"track references unknown part without base/image: {track['part']}")

    part = {
        "name": track["part"],
        "image": track["image"],
        "z_index": track.get("z_index", 50),
        **deepcopy(track["base"]),
    }
    layout["parts"].append(part)
    return part


def apply_tracks(base_layout, tracks, seconds):
    layout = deepcopy(base_layout)

    for part in layout["parts"]:
        part.setdefault("opacity", 1.0)

    for track in tracks:
        part = ensure_track_part(layout, track)
        prop = track["property"]
        value = value_at(track["keys"], seconds)

        if prop == "offset_x":
            part["position"][0] += value
        elif prop == "offset_y":
            part["position"][1] += value
        elif prop == "rotation_delta":
            part["rotation"] = part.get("rotation", 0) + value
        elif prop in ("rotation", "scale", "opacity"):
            part[prop] = value
        else:
            raise ValueError(f"unsupported animation property: {prop}")

    return layout


def render_layout(layout, base):
    canvas_config = layout["canvas"]
    canvas = Image.new(
        "RGBA",
        (int(canvas_config["width"]), int(canvas_config["height"])),
        hex_color(canvas_config.get("background", "#f7f5ee")),
    )

    parts_root = (base / layout["parts_root"]).resolve()
    for part in sorted(layout["parts"], key=lambda item: item["z_index"]):
        opacity = float(part.get("opacity", 1.0))
        if opacity <= 0.0:
            continue

        image = Image.open(parts_root / part["image"]).convert("RGBA")
        scale = float(part.get("scale", 1))
        rotation = float(part.get("rotation", 0))
        transformed, transformed_pivot = transform_about_pivot(image, part["pivot"], rotation, scale)

        if opacity < 1.0:
            alpha = transformed.getchannel("A").point(lambda px: round(px * opacity))
            transformed.putalpha(alpha)

        x = round(part["position"][0] - transformed_pivot[0])
        y = round(part["position"][1] - transformed_pivot[1])
        canvas.alpha_composite(transformed, (x, y))

    return canvas


def render_animation(animation_path):
    animation_path = Path(animation_path).resolve()
    animation = json.loads(animation_path.read_text(encoding="utf-8"))
    base = animation_path.parent

    base_layout_path = (base / animation["base_layout"]).resolve()
    base_layout = json.loads(base_layout_path.read_text(encoding="utf-8"))
    frame_count = max(1, math.ceil(float(animation["duration_seconds"]) * int(animation["fps"])))
    frame_duration_ms = round(1000 / int(animation["fps"]))

    frames_dir = (base / animation["frames_dir"]).resolve()
    if frames_dir.exists():
        shutil.rmtree(frames_dir)
    frames_dir.mkdir(parents=True, exist_ok=True)

    frames = []
    for frame_index in range(frame_count):
        seconds = frame_index / int(animation["fps"])
        layout = apply_tracks(base_layout, animation["tracks"], seconds)
        frame = render_layout(layout, base)
        frame_path = frames_dir / f"frame-{frame_index:03d}.png"
        frame.save(frame_path)
        frames.append(frame)

    gif_path = (base / animation["gif_output"]).resolve()
    gif_path.parent.mkdir(parents=True, exist_ok=True)
    frames[0].save(
        gif_path,
        save_all=True,
        append_images=frames[1:],
        duration=frame_duration_ms,
        loop=0,
        disposal=2,
    )

    print(frames_dir)
    print(gif_path)


def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: render_puppet_animation.py <animation.json>")
    render_animation(sys.argv[1])


if __name__ == "__main__":
    main()
