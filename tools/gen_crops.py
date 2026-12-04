"""Convert the twelve Web crop sprites to both field cell sizes."""
import argparse
import os
import shutil
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "assets" / "crops"
OUT = ROOT / "src" / "gen"
CROPS = ("lettuce0", "turnip1", "tomato0", "pumpkin0")
STAGES = ("young", "unripe", "ripe")


def ink(color, crop, stage):
    r, g, b, a = color
    if a < 80:
        return 0
    if crop == "turnip1" and min(r, g, b) >= 128 and max(r, g, b) - min(r, g, b) < 88:
        return 3
    if stage == "ripe" and crop in ("tomato0", "pumpkin0"):
        if r > g * 1.12 and r > b * 1.25:
            return 2
        return 1 if g >= 95 else 0
    return 2 if g >= 155 else 1


def sprite(path, crop, stage, compact):
    with Image.open(path) as source:
        art = source.convert("RGBA")
    art = art.crop(art.getbbox())
    width, height = (16, 9) if compact else (24, 16)
    if crop in ("tomato0", "turnip1") and art.height > height + 6:
        # Keep the fruit and its nearest leaves, at their native horizontal scale.
        last = art.height - (2 if crop == "tomato0" else 0)
        art = art.crop((0, last - height - 3, art.width, last))
    # The wide cell preserves the original width. Squash the tall pumpkin
    # slightly, which keeps its round silhouette and leaves room for the frame.
    w = min(width - 3, art.width)
    h = min(height, art.height)
    canvas = Image.new("RGBA", (width, 16))
    canvas.paste(art.resize((w, h), Image.Resampling.BOX), ((width - w) // 2, height - h))
    result = []
    for ty in (0, 8):
        for tx in range(0, width, 8):
            for py in range(ty, ty + 8):
                low = high = 0
                for px in range(tx, tx + 8):
                    shade = ink(canvas.getpixel((px, py)), crop, stage)
                    if compact and py >= 8 and shade:
                        shade = 3
                    low = (low << 1) | (shade & 1)
                    high = (high << 1) | (shade >> 1)
                result.extend((low, high))
    return result


def generate(copy):
    SOURCE.mkdir(parents=True, exist_ok=True)
    OUT.mkdir(exist_ok=True)
    if copy:
        for crop in CROPS:
            for stage in STAGES:
                file = f"{crop}-{stage}.png"
                shutil.copyfile(Path(os.environ["WEB_SRC"]) / "img" / file, SOURCE / file)
    header = '#ifndef CROP_DATA_H\n#define CROP_DATA_H\n#include <gb/gb.h>\nBANKREF_EXTERN(crop_data)\n'
    code = '#pragma bank 255\n#include "crop_data.h"\nBANKREF(crop_data)\n\n'
    for compact, name, size in ((False, "wide", 96), (True, "compact", 64)):
        header += f"extern const uint8_t crop_{name}[12][{size}];\n"
        code += f"const uint8_t crop_{name}[12][{size}] = {{\n"
        for crop in CROPS:
            for stage in STAGES:
                tiles = sprite(SOURCE / f"{crop}-{stage}.png", crop, stage, compact)
                code += "    {\n"
                for offset in range(0, size, 16):
                    code += "        " + ", ".join(f"0x{b:02x}" for b in tiles[offset:offset + 16]) + ",\n"
                code += "    },\n"
        code += "};\n"
    (OUT / "crop_data.h").write_text(header + "#endif\n", encoding="utf-8", newline="\n")
    (OUT / "crop_data.c").write_text(code, encoding="utf-8", newline="\n")
    print("Generated crop tiles: 4 crops x 3 stages x 2 sizes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--copy", action="store_true", help="copy the twelve source PNGs from WEB_SRC")
    generate(parser.parse_args().copy)
