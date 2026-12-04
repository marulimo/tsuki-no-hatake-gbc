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
# Redrawn from the source silhouettes at cell scale. The two colors above row 8
# preserve leaf/fruit detail. The lower three rows share the indicator palette;
# its light ink is reserved for the rim of a leaf or the tip of a root.
COMPACT = {
    "lettuce0": (
        ("....22....", "...2222...", "..222222..", "..222221..",
         "..222221..", "...22211..", "....11....", ".........."),
        ("....222....", "..222222...", ".22222221..", ".222222211.",
         ".222222211.", ".122222211.", "..1122211..", "...11111..."),
        ("....2222....", "..22222222..", ".2222222221.", ".22222221211",
         ".22222221111", "222222221121", "122222211111", ".1122211111.",
         "..33333333.."),
    ),
    "turnip1": (
        (".....2.....", "..2..2..2..", "..22.2.22..", "...22122...",
         "....212....", "....222....", ".....1.....", ".....1....."),
        (".....2.....", "....222....", "..2.222.2..", ".222212222.",
         ".222212222.", "..1112111..", "...22222...", "...22221..."),
        (".....2.....", "....222....", "..2.222.2..", ".222212222.",
         ".222212222.", "..1112111..", "....333....", "...33333...",
         "...33333...", "....333....", ".....3....."),
    ),
    "tomato0": (
        ("..........", ".....122..", ".....22...", "...121....",
         "..2221....", ".....122..", ".....22...", ".....1...."),
        (".....122...", "..2..22....", ".22211.....", "..2121222..",
         "...21122...", ".22221.....", "..22.1222..", ".....122..."),
        ("........111.", "...221..11..", "..222111....", "..222.11222.",
         "...22.122222", ".11..1122222", "2222..12222.", "2222..11....",
         ".33........."),
    ),
    "pumpkin0": (
        ("..........", "..22..22..", ".22211222.", "..221122..",
         "....22....", "...2222...", "...2221...", "....11...."),
        ("..22...22..", ".2222.2222.", "..2221222..", ".....1.....",
         "...22222...", "..2222221..", "..2222211..", "...11111..."),
        ("..11....11..", ".1111..1111.", "..11.11111..", "...222222...",
         "..22222222..", ".2222222222.", ".2222222222.", ".2222222222.",
         "..33333333..", "...333333..."),
    ),
}
PALETTES = (
    ((65, 41, 41), (57, 115, 49), (148, 222, 90), (255, 255, 222)),
    ((65, 41, 41), (57, 115, 49), (148, 222, 90), (255, 255, 222)),
    ((65, 41, 41), (90, 164, 65), (246, 65, 65), (255, 239, 172)),
    ((65, 41, 41), (98, 156, 65), (255, 156, 41), (255, 239, 172)),
)
AIR = ((49, 41, 32), (82, 115, 148), (106, 222, 255), (255, 239, 172))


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


def wide_sprite(path, crop, stage):
    with Image.open(path) as source:
        art = source.convert("RGBA")
    art = art.crop(art.getbbox())
    width, height = 24, 16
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
    return encode([[ink(canvas.getpixel((px, py)), crop, stage) for px in range(width)]
                   for py in range(16)], width)


def compact_sprite(crop, stage):
    rows = [[0] * 16 for _ in range(16)]
    for y, line in enumerate(COMPACT[crop][STAGES.index(stage)]):
        x = (15 - len(line)) // 2
        rows[y][x:x + len(line)] = [int(ch) if ch != "." else 0 for ch in line]
    return rows


def encode(rows, width):
    result = []
    for ty in range(0, len(rows), 8):
        for tx in range(0, width, 8):
            for py in range(ty, ty + 8):
                low = high = 0
                for px in range(tx, tx + 8):
                    shade = rows[py][px]
                    low = (low << 1) | (shade & 1)
                    high = (high << 1) | (shade >> 1)
                result.extend((low, high))
    return result


def dot_patterns(compact):
    for need in range(1, 6):
        for fill in range(need + 1):
            width = 16 if compact else 24
            rows = [[0] * width for _ in range(8)]
            if compact:
                start = (15 - need * 3) // 2
                for i in range(need):
                    x = start + i * 3
                    if i < fill:
                        for row in rows[3:6]:
                            row[x:x + 3] = [2] * 3
                    else:
                        rows[4][x + 1] = 1
            else:
                step = 4 if need == 5 else 5
                start = (23 - (need - 1) * step) // 2 - 2
                for i in range(need):
                    x = start + i * step
                    y = 1 + (i % 2 if step == 4 else 0)
                    stamp = ("02220", "22222", "22222", "22222", "02220") if i < fill else (
                        "01110", "10001", "10001", "10001", "01110")
                    for j, line in enumerate(stamp):
                        for k, pixel in enumerate(line):
                            if pixel != "0":
                                rows[y + j][x + k] = int(pixel)
            yield encode(rows, width)


def preview():
    image = Image.new("RGB", (12 * 20, 15), (16, 24, 40))
    for i, crop in enumerate(CROPS):
        for j, stage in enumerate(STAGES):
            rows = compact_sprite(crop, stage)
            for y in range(11):
                palette = AIR if y >= 8 else PALETTES[i if j == 2 else 0]
                for x, color in enumerate(rows[y]):
                    image.putpixel(((i * 3 + j) * 20 + x + 2, y + 2), palette[color])
    out = ROOT / "evidence" / "shots" / "crops-small.png"
    image.resize((image.width * 4, image.height * 4), Image.Resampling.NEAREST).save(out)
    print(f"WROTE {out.relative_to(ROOT).as_posix()} ({image.width * 4}x{image.height * 4})")


def generate(copy, show_preview=False):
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
                tiles = (encode(compact_sprite(crop, stage), 16) if compact
                         else wide_sprite(SOURCE / f"{crop}-{stage}.png", crop, stage))
                code += "    {\n"
                for offset in range(0, size, 16):
                    code += "        " + ", ".join(f"0x{b:02x}" for b in tiles[offset:offset + 16]) + ",\n"
                code += "    },\n"
        code += "};\n"
        dot_size = 32 if compact else 48
        header += f"extern const uint8_t dots_{name}[20][{dot_size}];\n"
        code += f"const uint8_t dots_{name}[20][{dot_size}] = {{\n"
        for pattern in dot_patterns(compact):
            code += "    { " + ", ".join(f"0x{b:02x}" for b in pattern) + " },\n"
        code += "};\n"
    (OUT / "crop_data.h").write_text(header + "#endif\n", encoding="utf-8", newline="\n")
    (OUT / "crop_data.c").write_text(code, encoding="utf-8", newline="\n")
    print("Generated crop tiles: 4 crops x 3 stages x 2 sizes")
    if show_preview:
        preview()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--copy", action="store_true", help="copy the twelve source PNGs from WEB_SRC")
    parser.add_argument("--preview", action="store_true", help="write the 4x compact crop contact sheet")
    args = parser.parse_args()
    generate(args.copy, args.preview)
