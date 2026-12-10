import json
import math
import sys
from pathlib import Path

from PIL import Image, ImageDraw


MARKER_COLORS = {
    "root": "#8e24aa",
    "parent": "#1e88e5",
    "child": "#43a047",
    "line": "#ff8f00",
}


def hex_color(value):
    value = value.lstrip("#")
    if len(value) != 6:
        raise ValueError(f"expected #rrggbb color, got {value!r}")
    return tuple(int(value[i : i + 2], 16) for i in (0, 2, 4)) + (255,)


def rotate_point(point, degrees):
    radians = math.radians(degrees)
    cos_v = math.cos(radians)
    sin_v = math.sin(radians)
    x, y = point
    return [x * cos_v - y * sin_v, x * sin_v + y * cos_v]


def add_points(a, b):
    return [a[0] + b[0], a[1] + b[1]]


def sub_points(a, b):
    return [a[0] - b[0], a[1] - b[1]]


def mul_point(point, scale):
    return [point[0] * scale, point[1] * scale]


def point_from_attachment(value):
    if isinstance(value, list):
        return value
    return value["point"]


def part_index(rig):
    items = {}
    for part in rig.get("parts", []):
        item = dict(part)
        item["group"] = "mascot"
        items[item["name"]] = item
    for part in rig.get("scene_parts", []):
        item = dict(part)
        item["group"] = "scene"
        items[item["name"]] = item
    return items


def transform_point(transform, local_point):
    pivot = transform["pivot"]
    delta = sub_points(local_point, pivot)
    scaled = mul_point(delta, transform["scale"])
    rotated = rotate_point(scaled, transform["rotation"])
    return add_points(transform["position"], rotated)


def local_offset_to_world(offset, parent_transform):
    scaled = mul_point(offset, parent_transform["scale"])
    return rotate_point(scaled, parent_transform["rotation"])


def resolve_mascot_transforms(rig, pose, parts):
    transforms = {}
    part_transforms = pose.get("part_transforms", {})
    root_config = rig["root"]
    root_pose = pose.get("root_transform", root_config)
    root_part_name = root_config["part"]
    root_part = parts[root_part_name]
    root_local = part_transforms.get(root_part_name, {})
    root_attachment = point_from_attachment(root_part["attachments"][root_config["attachment"]])
    root_rotation = float(root_pose.get("rotation", 0)) + float(root_local.get("rotation", 0))
    root_scale = float(root_pose.get("scale", 1)) * float(root_local.get("scale", 1))
    root_offset = root_local.get("offset", [0, 0])
    root_target = add_points(root_pose["position"], rotate_point(mul_point(root_offset, root_scale), root_rotation))
    root_pivot_delta = rotate_point(
        mul_point(sub_points(root_attachment, root_part["pivot"]), root_scale),
        root_rotation,
    )

    transforms[root_part_name] = {
        "name": root_part_name,
        "pivot": root_part["pivot"],
        "position": sub_points(root_target, root_pivot_delta),
        "rotation": root_rotation,
        "scale": root_scale,
        "z_index": root_local.get("z_index", root_part.get("z_index", 0)),
        "opacity": float(root_local.get("opacity", 1.0)),
    }

    pending = list(rig.get("hierarchy", []))
    while pending:
        progressed = False
        for edge in pending[:]:
            parent_name = edge["parent"]
            child_name = edge["child"]
            if parent_name not in transforms:
                continue

            parent_transform = transforms[parent_name]
            parent_part = parts[parent_name]
            child_part = parts[child_name]
            child_pose = part_transforms.get(child_name, {})

            parent_attachment = point_from_attachment(parent_part["attachments"][edge["parent_attachment"]])
            child_attachment = point_from_attachment(child_part["attachments"][edge["child_attachment"]])
            target = transform_point(parent_transform, parent_attachment)
            target = add_points(target, local_offset_to_world(child_pose.get("offset", [0, 0]), parent_transform))

            child_rotation = parent_transform["rotation"] + float(child_pose.get("rotation", 0))
            child_scale = parent_transform["scale"] * float(child_pose.get("scale", 1))
            child_pivot_delta = rotate_point(
                mul_point(sub_points(child_attachment, child_part["pivot"]), child_scale),
                child_rotation,
            )

            transforms[child_name] = {
                "name": child_name,
                "pivot": child_part["pivot"],
                "position": sub_points(target, child_pivot_delta),
                "rotation": child_rotation,
                "scale": child_scale,
                "z_index": child_pose.get("z_index", child_part.get("z_index", 0)),
                "opacity": float(child_pose.get("opacity", 1.0)),
            }
            pending.remove(edge)
            progressed = True

        if not progressed:
            unresolved = ", ".join(edge["child"] for edge in pending)
            raise ValueError(f"could not resolve hierarchy for: {unresolved}")

    return transforms


def resolve_scene_transforms(rig, pose, parts):
    transforms = {}
    scene_transforms = pose.get("scene_transforms", {})
    for scene_part in rig.get("scene_parts", []):
        name = scene_part["name"]
        config = scene_transforms.get(name)
        if config is None:
            continue
        transforms[name] = {
            "name": name,
            "pivot": scene_part["pivot"],
            "position": config["position"],
            "rotation": float(config.get("rotation", 0)),
            "scale": float(config.get("scale", 1)),
            "z_index": config.get("z_index", scene_part.get("z_index", 0)),
            "opacity": float(config.get("opacity", 1.0)),
        }
    return transforms


def resize_part(image, scale):
    if scale == 1:
        return image
    width = max(1, round(image.width * scale))
    height = max(1, round(image.height * scale))
    return image.resize((width, height), Image.Resampling.LANCZOS)


def transform_about_pivot(image, pivot, rotation_degrees, scale):
    image = resize_part(image, scale)
    pivot_x = pivot[0] * scale
    pivot_y = pivot[1] * scale

    if rotation_degrees == 0:
        return image, [pivot_x, pivot_y]

    diagonal = math.ceil(math.hypot(image.width, image.height))
    canvas_size = max(diagonal * 3, image.width * 3, image.height * 3)
    center = canvas_size // 2
    staging = Image.new("RGBA", (canvas_size, canvas_size), (0, 0, 0, 0))
    staging.alpha_composite(image, (round(center - pivot_x), round(center - pivot_y)))
    rotated = staging.rotate(rotation_degrees, resample=Image.Resampling.BICUBIC, center=(center, center))
    bbox = rotated.getchannel("A").getbbox()
    if bbox is None:
        return rotated, [center, center]
    cropped = rotated.crop(bbox)
    return cropped, [center - bbox[0], center - bbox[1]]


def render_parts(rig, pose, parts, transforms, parts_root, output_path, draw_markers=False):
    canvas_config = rig.get("canvas", {})
    canvas = Image.new(
        "RGBA",
        (int(canvas_config.get("width", 1536)), int(canvas_config.get("height", 1024))),
        hex_color(canvas_config.get("background", "#f7f5ee")),
    )
    draw = ImageDraw.Draw(canvas)
    for name, transform in sorted(transforms.items(), key=lambda item: item[1]["z_index"]):
        if transform["opacity"] <= 0:
            continue
        part = parts[name]
        image = Image.open(parts_root / part["image"]).convert("RGBA")
        transformed, transformed_pivot = transform_about_pivot(
            image,
            transform["pivot"],
            transform["rotation"],
            transform["scale"],
        )
        if transform["opacity"] < 1.0:
            alpha = transformed.getchannel("A").point(lambda px: round(px * transform["opacity"]))
            transformed.putalpha(alpha)

        x = round(transform["position"][0] - transformed_pivot[0])
        y = round(transform["position"][1] - transformed_pivot[1])
        canvas.alpha_composite(transformed, (x, y))

    if draw_markers:
        draw_pose_markers(draw, rig, parts, transforms, pose)

    canvas.save(output_path)


def draw_marker(draw, point, color, radius=5):
    x, y = point
    draw.ellipse([x - radius, y - radius, x + radius, y + radius], fill=color, outline="#111111", width=1)


def draw_cross(draw, point, color, radius=9):
    x, y = point
    draw.line([(x - radius, y), (x + radius, y)], fill=color, width=3)
    draw.line([(x, y - radius), (x, y + radius)], fill=color, width=3)


def draw_pose_markers(draw, rig, parts, transforms, pose):
    root_config = rig["root"]
    root_part = parts[root_config["part"]]
    root_point = point_from_attachment(root_part["attachments"][root_config["attachment"]])
    root_world = transform_point(transforms[root_config["part"]], root_point)
    draw_cross(draw, root_world, MARKER_COLORS["root"])

    for edge in rig.get("hierarchy", []):
        if edge["parent"] not in transforms or edge["child"] not in transforms:
            continue
        parent_part = parts[edge["parent"]]
        child_part = parts[edge["child"]]
        parent_point = point_from_attachment(parent_part["attachments"][edge["parent_attachment"]])
        child_point = point_from_attachment(child_part["attachments"][edge["child_attachment"]])
        parent_world = transform_point(transforms[edge["parent"]], parent_point)
        child_world = transform_point(transforms[edge["child"]], child_point)
        draw.line([tuple(parent_world), tuple(child_world)], fill=MARKER_COLORS["line"], width=2)
        draw_marker(draw, parent_world, MARKER_COLORS["parent"])
        draw_marker(draw, child_world, MARKER_COLORS["child"])


def render(pose_path):
    pose_path = Path(pose_path).resolve()
    pose = json.loads(pose_path.read_text(encoding="utf-8"))
    base = pose_path.parent
    rig_path = (base / pose["rig"]).resolve()
    rig = json.loads(rig_path.read_text(encoding="utf-8"))
    parts = part_index(rig)
    transforms = resolve_mascot_transforms(rig, pose, parts)
    transforms.update(resolve_scene_transforms(rig, pose, parts))
    parts_root = (base / rig["parts_root"]).resolve()

    output_path = (base / pose["output"]).resolve()
    output_path.parent.mkdir(parents=True, exist_ok=True)
    render_parts(rig, pose, parts, transforms, parts_root, output_path, draw_markers=False)

    marker_output_path = (base / pose["marker_output"]).resolve()
    render_parts(rig, pose, parts, transforms, parts_root, marker_output_path, draw_markers=True)

    print(output_path)
    print(marker_output_path)


def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: render_rig_pose.py <pose.json>")
    render(sys.argv[1])


if __name__ == "__main__":
    main()
