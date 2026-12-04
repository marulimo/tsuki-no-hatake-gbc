"""Convert the twelve Web crop sprites to two GBC tile sizes."""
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


def ink(color, crop):
    r, g, b, a = color
    if a < 88:
        return 0
    if min(r, g, b) > 140 and max(r, g, b) - min(r, g, b) < 105:
        return 3
    if crop in ("tomato0", "pumpkin0"):
        if r > g * 1.12 and r > b * 1.30:
            return 2
        return 1 if max(r, g, b) > 55 else 0
    if crop == "turnip1" and r >= g and r > 100:
        return 3
    return 2 if g >= 110 else 1


def sprite(path, crop, compact):
    with Image.open(path) as source:
        art = source.convert("RGBA")
    art = art.crop(art.getbbox())
    # Fit to cell height, keeping the relative width and visual weight of the source.
    height = 11 if compact else 16
    target_height = height - (1 if compact else 0)
    factor = min(14 / art.width, target_height / art.height)
    width = min(14, max(1, round(art.width * factor)))
    scaled_height = max(1, round(art.height * factor))
    y = height - scaled_height - (1 if compact else 0)
    canvas = Image.new("RGBA", (16, 16))
    canvas.paste(art.resize((width, scaled_height), Image.Resampling.BOX), ((16 - width) // 2, y))
    result = []
    for ty in (0, 8):
        for tx in (0, 8):
            for py in range(ty, ty + 8):
                low = high = 0
                for px in range(tx, tx + 8):
                    shade = ink(canvas.getpixel((px, py)), crop)
                    # The lower tiles share the blue air palette.
                    if compact and py >= 8 and shade:
                        shade = 3
                    low = (low << 1) | (shade & 1)
                    high = (high << 1) | (shade >> 1)
                result.extend((low, high))
    return result


def generate(copy):
    SOURCE.mkdir(parents=True, exist_ok=True)
    OUT.mkdir(exist_ok=True)
    data = []
    for crop in CROPS:
        for stage in STAGES:
            file = f"{crop}-{stage}.png"
            if copy:
                shutil.copyfile(Path(os.environ["WEB_SRC"]) / "img" / file, SOURCE / file)
            for compact in (False, True):
                data.append(sprite(SOURCE / file, crop, compact))
    header = (
        '#ifndef CROP_DATA_H\n#define CROP_DATA_H\n#include <gb/gb.h>\n'
        'BANKREF_EXTERN(crop_data)\nextern const uint8_t crop_tiles[24][64];\n#endif\n'
    )
    code = '#pragma bank 255\n#include "crop_data.h"\nBANKREF(crop_data)\n\n'
    code += 'const uint8_t crop_tiles[24][64] = {\n'
    for tiles in data:
        code += "    {\n"
        for offset in range(0, 64, 16):
            code += "        " + ", ".join(f"0x{b:02x}" for b in tiles[offset:offset + 16]) + ",\n"
        code += "    },\n"
    (OUT / "crop_data.h").write_text(header, encoding="utf-8", newline="\n")
    (OUT / "crop_data.c").write_text(code + "};\n", encoding="utf-8", newline="\n")
    print("Generated crop tiles: 4 crops x 3 stages x 2 sizes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--copy", action="store_true", help="copy the twelve source PNGs from WEB_SRC")
    generate(parser.parse_args().copy)
