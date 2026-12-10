import json
import sys
from pathlib import Path

from PIL import Image


def alpha_bbox(image):
    alpha = image.getchannel("A")
    return alpha.getbbox()


def crop_part(source, region, padding):
    left, top, right, bottom = region
    crop = source.crop((left, top, right, bottom))
    bbox = alpha_bbox(crop)
    if bbox is None:
        return None

    crop_left = max(0, bbox[0] - padding)
    crop_top = max(0, bbox[1] - padding)
    crop_right = min(crop.width, bbox[2] + padding)
    crop_bottom = min(crop.height, bbox[3] + padding)
    return crop.crop((crop_left, crop_top, crop_right, crop_bottom))


def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: split_source_sheet.py <manifest.json>")

    manifest_path = Path(sys.argv[1]).resolve()
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    base = manifest_path.parent
    source_path = (base / manifest["source"]).resolve()
    output_dir = (base / manifest["output_dir"]).resolve()
    padding = int(manifest.get("padding", 0))

    output_dir.mkdir(parents=True, exist_ok=True)
    source = Image.open(source_path).convert("RGBA")

    for part in manifest["parts"]:
        cropped = crop_part(source, part["box"], padding)
        if cropped is None:
            print(f"skipped empty crop: {part['name']}")
            continue

        out_path = output_dir / f"{part['name']}.png"
        cropped.save(out_path)
        print(out_path)


if __name__ == "__main__":
    main()
