import json
import shutil
import sys
from copy import deepcopy
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

from render_rig_pose import (
    hex_color,
    part_index,
    render_parts,
    resolve_mascot_transforms,
    resolve_scene_transforms,
)


def add_pair(a, b):
    return [a[0] + b[0], a[1] + b[1]]


def merge_transform(base, delta):
    merged = deepcopy(base)
    if "offset" in delta:
        if "position" in merged:
            merged["position"] = add_pair(merged.get("position", [0, 0]), delta["offset"])
        else:
            merged["offset"] = add_pair(merged.get("offset", [0, 0]), delta["offset"])
    if "position_offset" in delta:
        merged["position"] = add_pair(merged.get("position", [0, 0]), delta["position_offset"])
    if "rotation_delta" in delta:
        merged["rotation"] = float(merged.get("rotation", 0)) + float(delta["rotation_delta"])
    if "scale" in delta:
        merged["scale"] = float(merged.get("scale", 1)) * float(delta["scale"])
    if "opacity" in delta:
        merged["opacity"] = float(delta["opacity"])
    if "z_index" in delta:
        merged["z_index"] = delta["z_index"]
    return merged


def pose_for_keyframe(rest_pose, keyframe):
    pose = deepcopy(rest_pose)
    pose["output"] = ""
    pose["marker_output"] = ""

    root_delta = keyframe.get("root_delta", {})
    if root_delta:
        root = deepcopy(pose.get("root_transform", {}))
        if "offset" in root_delta:
            root["position"] = add_pair(root.get("position", [0, 0]), root_delta["offset"])
        if "rotation_delta" in root_delta:
            root["rotation"] = float(root.get("rotation", 0)) + float(root_delta["rotation_delta"])
        if "scale" in root_delta:
            root["scale"] = float(root.get("scale", 1)) * float(root_delta["scale"])
        pose["root_transform"] = root

    part_transforms = deepcopy(pose.get("part_transforms", {}))
    for name, delta in keyframe.get("part_deltas", {}).items():
        part_transforms[name] = merge_transform(part_transforms.get(name, {}), delta)
    pose["part_transforms"] = part_transforms

    scene_transforms = deepcopy(pose.get("scene_transforms", {}))
    for name, delta in keyframe.get("scene_deltas", {}).items():
        scene_transforms[name] = merge_transform(scene_transforms.get(name, {}), delta)
    pose["scene_transforms"] = scene_transforms

    return pose


def render_frame(rig, parts, parts_root, pose, output_path):
    transforms = resolve_mascot_transforms(rig, pose, parts)
    transforms.update(resolve_scene_transforms(rig, pose, parts))
    render_parts(rig, pose, parts, transforms, parts_root, output_path, draw_markers=False)


def text_size(draw, text, font):
    bbox = draw.textbbox((0, 0), text, font=font)
    return bbox[2] - bbox[0], bbox[3] - bbox[1]


def render_strip(frame_paths, labels, strip_config, output_path):
    font = ImageFont.load_default()
    label_height = int(strip_config.get("label_height", 34))
    cell_width = int(strip_config.get("cell_width", 360))
    cell_height = int(strip_config.get("cell_height", 500))
    background = hex_color(strip_config.get("background", "#f7f5ee"))
    crop_box = tuple(strip_config.get("crop_box", [0, 0, 1536, 1024]))

    strip = Image.new("RGBA", (cell_width * len(frame_paths), cell_height), background)
    draw = ImageDraw.Draw(strip)
    image_height = cell_height - label_height

    for index, frame_path in enumerate(frame_paths):
        frame = Image.open(frame_path).convert("RGBA")
        cropped = frame.crop(crop_box)
        cropped.thumbnail((cell_width - 16, image_height - 16), Image.Resampling.LANCZOS)
        cell_x = index * cell_width
        image_x = cell_x + (cell_width - cropped.width) // 2
        image_y = label_height + (image_height - cropped.height) // 2
        strip.alpha_composite(cropped, (image_x, image_y))

        label = labels[index]
        label_width, label_text_height = text_size(draw, label, font)
        draw.text(
            (cell_x + (cell_width - label_width) // 2, (label_height - label_text_height) // 2),
            label,
            fill="#111111",
            font=font,
        )
        draw.line([(cell_x, 0), (cell_x, cell_height)], fill="#d7d3c7", width=1)

    output_path.parent.mkdir(parents=True, exist_ok=True)
    strip.convert("RGB").save(output_path)


def render(keyframes_path):
    keyframes_path = Path(keyframes_path).resolve()
    config = json.loads(keyframes_path.read_text(encoding="utf-8"))
    base = keyframes_path.parent

    rest_pose_path = (base / config["rest_pose"]).resolve()
    rest_pose = json.loads(rest_pose_path.read_text(encoding="utf-8"))
    rig_path = (base / config["rig"]).resolve()
    rig = json.loads(rig_path.read_text(encoding="utf-8"))
    parts = part_index(rig)
    parts_root = (base / rig["parts_root"]).resolve()

    frames_dir = (base / config["frames_dir"]).resolve()
    if frames_dir.exists():
        shutil.rmtree(frames_dir)
    frames_dir.mkdir(parents=True, exist_ok=True)

    frame_paths = []
    labels = []
    for keyframe in config["keyframes"]:
        pose = pose_for_keyframe(rest_pose, keyframe)
        output_path = frames_dir / f"{keyframe['name']}.png"
        render_frame(rig, parts, parts_root, pose, output_path)
        frame_paths.append(output_path)
        labels.append(keyframe.get("label", keyframe["name"]))

    strip_output = (base / config["strip_output"]).resolve()
    render_strip(frame_paths, labels, config.get("strip", {}), strip_output)

    print(frames_dir)
    print(strip_output)


def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: render_rig_keyframes.py <keyframes.json>")
    render(sys.argv[1])


if __name__ == "__main__":
    main()
