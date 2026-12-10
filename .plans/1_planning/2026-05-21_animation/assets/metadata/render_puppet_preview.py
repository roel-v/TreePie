import json
import math
import sys
from pathlib import Path

from PIL import Image


def hex_color(value):
    value = value.lstrip("#")
    if len(value) != 6:
        raise ValueError(f"expected #rrggbb color, got {value!r}")
    return tuple(int(value[i : i + 2], 16) for i in (0, 2, 4)) + (255,)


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
        return image, (pivot_x, pivot_y)

    diagonal = math.ceil(math.hypot(image.width, image.height))
    canvas_size = max(diagonal * 3, image.width * 3, image.height * 3)
    center = canvas_size // 2

    staging = Image.new("RGBA", (canvas_size, canvas_size), (0, 0, 0, 0))
    paste_x = round(center - pivot_x)
    paste_y = round(center - pivot_y)
    staging.alpha_composite(image, (paste_x, paste_y))

    rotated = staging.rotate(rotation_degrees, resample=Image.Resampling.BICUBIC, center=(center, center))
    bbox = rotated.getchannel("A").getbbox()
    if bbox is None:
        return rotated, (center, center)

    cropped = rotated.crop(bbox)
    return cropped, (center - bbox[0], center - bbox[1])


def render(layout_path):
    layout_path = Path(layout_path).resolve()
    layout = json.loads(layout_path.read_text(encoding="utf-8"))
    base = layout_path.parent

    canvas_config = layout["canvas"]
    canvas = Image.new(
        "RGBA",
        (int(canvas_config["width"]), int(canvas_config["height"])),
        hex_color(canvas_config.get("background", "#f7f5ee")),
    )

    parts_root = (base / layout["parts_root"]).resolve()
    for part in sorted(layout["parts"], key=lambda item: item["z_index"]):
        image = Image.open(parts_root / part["image"]).convert("RGBA")
        scale = float(part.get("scale", 1))
        rotation = float(part.get("rotation", 0))
        transformed, transformed_pivot = transform_about_pivot(image, part["pivot"], rotation, scale)

        x = round(part["position"][0] - transformed_pivot[0])
        y = round(part["position"][1] - transformed_pivot[1])
        canvas.alpha_composite(transformed, (x, y))

    output_path = (base / layout["output"]).resolve()
    output_path.parent.mkdir(parents=True, exist_ok=True)
    canvas.save(output_path)
    print(output_path)


def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: render_puppet_preview.py <layout.json>")
    render(sys.argv[1])


if __name__ == "__main__":
    main()
