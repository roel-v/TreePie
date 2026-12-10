import json
import math
import shutil
import sys
from copy import deepcopy
from pathlib import Path

from PIL import Image

from render_rig_keyframes import pose_for_keyframe
from render_rig_pose import (
    part_index,
    render_parts,
    resolve_mascot_transforms,
    resolve_scene_transforms,
)


def clamp01(value):
    return max(0.0, min(1.0, value))


def ease_value(name, t):
    t = clamp01(t)
    if name in (None, "linear"):
        return t
    if name in ("smoothstep", "ease_in_out"):
        return t * t * (3.0 - 2.0 * t)
    if name == "ease_in":
        return t * t
    if name == "fast_in":
        return t * t * t
    if name == "ease_out":
        return 1.0 - (1.0 - t) * (1.0 - t)
    if name == "sharp_out":
        return 1.0 - (1.0 - t) * (1.0 - t) * (1.0 - t)
    raise ValueError(f"unknown easing: {name}")


def lerp(a, b, t):
    return a + (b - a) * t


def lerp_value(a, b, t):
    if isinstance(a, list) and isinstance(b, list):
        return [lerp(float(a[index]), float(b[index]), t) for index in range(len(a))]
    if isinstance(a, (int, float)) and isinstance(b, (int, float)):
        return lerp(float(a), float(b), t)
    return b if t >= 1.0 else a


def interpolate_mapping(a, b, t):
    result = {}
    for name in sorted(set(a.keys()) | set(b.keys())):
        left = a.get(name, {})
        right = b.get(name, {})
        fields = set(left.keys()) | set(right.keys())
        result[name] = {}
        for field in fields:
            result[name][field] = lerp_value(left.get(field, right.get(field)), right.get(field, left.get(field)), t)
    return result


def interpolate_pose(a, b, t):
    pose = deepcopy(a)
    pose["root_transform"] = {}
    for field in set(a.get("root_transform", {}).keys()) | set(b.get("root_transform", {}).keys()):
        left = a.get("root_transform", {}).get(field, b.get("root_transform", {}).get(field))
        right = b.get("root_transform", {}).get(field, a.get("root_transform", {}).get(field))
        pose["root_transform"][field] = lerp_value(left, right, t)

    pose["part_transforms"] = interpolate_mapping(a.get("part_transforms", {}), b.get("part_transforms", {}), t)
    pose["scene_transforms"] = interpolate_mapping(a.get("scene_transforms", {}), b.get("scene_transforms", {}), t)
    pose["output"] = ""
    pose["marker_output"] = ""
    return pose


def timeline_segment(timeline, seconds):
    if seconds <= timeline[0]["time"]:
        return timeline[0], timeline[1], 0.0
    for index in range(1, len(timeline)):
        start = timeline[index - 1]
        end = timeline[index]
        if seconds <= end["time"]:
            span = end["time"] - start["time"]
            ratio = 1.0 if span <= 0 else (seconds - start["time"]) / span
            return start, end, ratio
    return timeline[-2], timeline[-1], 1.0


def render_frame(rig, parts, parts_root, pose, output_path):
    transforms = resolve_mascot_transforms(rig, pose, parts)
    transforms.update(resolve_scene_transforms(rig, pose, parts))
    render_parts(rig, pose, parts, transforms, parts_root, output_path, draw_markers=False)


def render(animation_path):
    animation_path = Path(animation_path).resolve()
    animation = json.loads(animation_path.read_text(encoding="utf-8"))
    base = animation_path.parent

    keyframes_path = (base / animation["keyframes"]).resolve()
    keyframe_config = json.loads(keyframes_path.read_text(encoding="utf-8"))
    rest_pose = json.loads((base / animation["rest_pose"]).resolve().read_text(encoding="utf-8"))
    rig = json.loads((base / animation["rig"]).resolve().read_text(encoding="utf-8"))

    keyframe_lookup = {keyframe["name"]: keyframe for keyframe in keyframe_config["keyframes"]}
    pose_lookup = {
        name: pose_for_keyframe(rest_pose, keyframe)
        for name, keyframe in keyframe_lookup.items()
    }

    timeline = sorted(animation["timeline"], key=lambda item: item["time"])
    duration = float(animation["duration_seconds"])
    fps = int(animation["fps"])
    frame_count = max(1, math.ceil(duration * fps))
    frame_duration_ms = round(1000 / fps)

    frames_dir = (base / animation["frames_dir"]).resolve()
    if frames_dir.exists():
        shutil.rmtree(frames_dir)
    frames_dir.mkdir(parents=True, exist_ok=True)

    parts = part_index(rig)
    parts_root = (base / rig["parts_root"]).resolve()
    frames = []
    for frame_index in range(frame_count):
        seconds = frame_index / fps
        start, end, ratio = timeline_segment(timeline, seconds)
        eased = ease_value(start.get("ease_to_next", "ease_in_out"), ratio)
        pose = interpolate_pose(pose_lookup[start["keyframe"]], pose_lookup[end["keyframe"]], eased)
        frame_path = frames_dir / f"frame-{frame_index:03d}.png"
        render_frame(rig, parts, parts_root, pose, frame_path)
        frames.append(Image.open(frame_path).convert("RGBA"))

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
        raise SystemExit("usage: render_rig_animation.py <animation.json>")
    render(sys.argv[1])


if __name__ == "__main__":
    main()
