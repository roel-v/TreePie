import json
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


MARKER_COLORS = {
    "pivot": "#e53935",
    "root": "#8e24aa",
    "socket": "#1e88e5",
    "attach": "#43a047",
    "grip": "#fb8c00",
    "contact": "#fdd835",
    "guide": "#757575",
}


def hex_color(value):
    value = value.lstrip("#")
    if len(value) != 6:
        raise ValueError(f"expected #rrggbb color, got {value!r}")
    return tuple(int(value[i : i + 2], 16) for i in (0, 2, 4)) + (255,)


def text_size(draw, text, font):
    bbox = draw.textbbox((0, 0), text, font=font)
    return bbox[2] - bbox[0], bbox[3] - bbox[1]


def draw_label(draw, xy, text, font, fill="#171717"):
    x, y = xy
    width, height = text_size(draw, text, font)
    padding = 3
    draw.rectangle(
        [x - padding, y - padding, x + width + padding, y + height + padding],
        fill=(255, 255, 248, 232),
        outline=(30, 30, 30, 90),
    )
    draw.text((x, y), text, fill=fill, font=font)


def draw_cross(draw, x, y, color, radius=6, width=2):
    draw.line([(x - radius, y), (x + radius, y)], fill=color, width=width)
    draw.line([(x, y - radius), (x, y + radius)], fill=color, width=width)


def draw_attachment(draw, x, y, color, review=False):
    radius = 5
    if review:
        draw.ellipse([x - radius, y - radius, x + radius, y + radius], outline=color, width=3)
        draw.line([(x - radius, y - radius), (x + radius, y + radius)], fill=color, width=2)
    else:
        draw.ellipse([x - radius, y - radius, x + radius, y + radius], fill=color, outline="#111111", width=1)


def paste_image(canvas, image, origin):
    backdrop = Image.new("RGBA", image.size, (255, 255, 255, 0))
    square = 16
    draw = ImageDraw.Draw(backdrop)
    for y in range(0, image.height, square):
        for x in range(0, image.width, square):
            color = (238, 238, 232, 255) if (x // square + y // square) % 2 == 0 else (248, 248, 242, 255)
            draw.rectangle([x, y, min(x + square, image.width), min(y + square, image.height)], fill=color)
    backdrop.alpha_composite(image)
    canvas.alpha_composite(backdrop, origin)


def attachment_point(value):
    if isinstance(value, list):
        return value, "socket", False
    return value["point"], value.get("kind", "socket"), bool(value.get("review", False))


def entries_from_rig(rig):
    entries = []
    for part in rig.get("parts", []):
        item = dict(part)
        item["group"] = "mascot"
        entries.append(item)
    for part in rig.get("scene_parts", []):
        item = dict(part)
        item["group"] = "scene"
        entries.append(item)
    return entries


def render(rig_path):
    rig_path = Path(rig_path).resolve()
    rig = json.loads(rig_path.read_text(encoding="utf-8"))
    base = rig_path.parent
    parts_root = (base / rig["parts_root"]).resolve()
    output_path = (base / rig.get("marker_output", "../rendered_previews/attachment-markers.png")).resolve()

    font = ImageFont.load_default()
    title_font = ImageFont.load_default()
    entries = entries_from_rig(rig)

    loaded = []
    for entry in entries:
        image = Image.open(parts_root / entry["image"]).convert("RGBA")
        cell_width = max(280, image.width + 220)
        cell_height = max(210, image.height + 150)
        loaded.append((entry, image, cell_width, cell_height))

    max_width = max(1800, int(rig.get("canvas", {}).get("width", 1536)))
    margin = 24
    gutter = 18
    x = margin
    y = margin + 72
    row_height = 0
    placements = []

    for entry, image, cell_width, cell_height in loaded:
        if x + cell_width + margin > max_width and x > margin:
            x = margin
            y += row_height + gutter
            row_height = 0
        placements.append((entry, image, x, y, cell_width, cell_height))
        x += cell_width + gutter
        row_height = max(row_height, cell_height)

    canvas_height = y + row_height + margin
    canvas = Image.new("RGBA", (max_width, canvas_height), hex_color("#f7f5ee"))
    draw = ImageDraw.Draw(canvas)

    draw.text((margin, 18), "source-03-hybrid rig attachment markers", fill="#111111", font=title_font)
    legend_x = margin
    legend_y = 42
    for kind in ["pivot", "root", "socket", "attach", "grip", "contact", "guide"]:
        color = MARKER_COLORS[kind]
        draw_attachment(draw, legend_x + 5, legend_y + 6, color)
        draw.text((legend_x + 16, legend_y), kind, fill="#111111", font=font)
        legend_x += 92

    for entry, image, cell_x, cell_y, cell_width, cell_height in placements:
        draw.rectangle(
            [cell_x, cell_y, cell_x + cell_width, cell_y + cell_height],
            fill="#fffffa",
            outline="#d5d2c8",
        )
        draw.text(
            (cell_x + 12, cell_y + 10),
            f"{entry['group']}: {entry['name']}",
            fill="#111111",
            font=font,
        )

        image_x = cell_x + 48
        image_y = cell_y + 56
        paste_image(canvas, image, (image_x, image_y))

        pivot = entry["pivot"]
        pivot_x = image_x + pivot[0]
        pivot_y = image_y + pivot[1]
        draw_cross(draw, pivot_x, pivot_y, MARKER_COLORS["pivot"], radius=8, width=3)
        draw_label(draw, (pivot_x + 9, pivot_y - 9), "pivot", font)

        attachments = entry.get("attachments", {})
        for index, (name, value) in enumerate(attachments.items()):
            point, kind, review = attachment_point(value)
            color = MARKER_COLORS.get(kind, MARKER_COLORS["socket"])
            marker_x = image_x + point[0]
            marker_y = image_y + point[1]
            draw_attachment(draw, marker_x, marker_y, color, review=review)
            label_x = marker_x + 8
            label_y = marker_y + 8 + (index % 3) * 10
            draw_label(draw, (label_x, label_y), name, font)

    output_path.parent.mkdir(parents=True, exist_ok=True)
    canvas.convert("RGB").save(output_path)
    print(output_path)


def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: render_rig_markers.py <rig.json>")
    render(sys.argv[1])


if __name__ == "__main__":
    main()
