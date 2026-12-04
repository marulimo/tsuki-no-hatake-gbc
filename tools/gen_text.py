"""Generate Misaki Gothic tiles and wrap encoded text at word boundaries."""
import argparse
import json
import os
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "src" / "gen"
ALPHABET = (
    " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    "。、！？「」・ー…＋−×＝+-.=:◆▼"
    + "".join(map(chr, range(0x3041, 0x3094)))
    + "".join(map(chr, range(0x30A1, 0x30F5)))
)
# Glyph zero is blank; zero also terminates strings, so their spaces use SP.
ALPHABET = ALPHABET.replace(" ", "  ", 1)
GLYPH = {ch: i for i, ch in enumerate(ALPHABET)}


def read_bdf(path):
    source = path.read_text(encoding="ascii")
    ascent = int(re.search(r"^FONT_ASCENT (\d+)$", source, re.M)[1])
    unicode = 'CHARSET_REGISTRY "ISO10646"' in source
    blocks = {}
    for block in re.findall(r"^STARTCHAR .*?^ENDCHAR", source, re.M | re.S):
        code = int(re.search(r"^ENCODING (\d+)$", block, re.M)[1])
        w, h, x, y = map(int, re.search(r"^BBX ([\d -]+)$", block, re.M)[1].split())
        bitmap = block.split("BITMAP\n")[1].splitlines()[:-1]
        tile = [0] * 8
        # Center proportional ASCII glyphs in their eight-pixel tile.
        if unicode and 32 < code < 127:
            x = (8 - w) // 2
        for row, bits in enumerate(bitmap):
            ty = ascent - y - h + row
            if 0 <= ty < 8:
                tile[ty] = (int(bits, 16) >> x) & 255 if x >= 0 else (int(bits, 16) << -x) & 255
        blocks[code] = tile
    return blocks, unicode


def bdf_code(ch, unicode):
    if unicode or ord(ch) <= 127:
        return ord(ch)
    jis = ch.encode("euc_jp")
    return ((jis[0] & 127) << 8) | (jis[1] & 127)


def generate(check):
    font, unicode = read_bdf(Path(os.environ["MISAKI_BDF"]))
    tiles = []
    # Some proportional/glyph aliases have the same intended gameplay shape.
    aliases = {"−": "－"}
    for ch in ALPHABET:
        code = bdf_code(ch, unicode)
        if code not in font and ch in aliases:
            code = bdf_code(aliases[ch], unicode)
        if code not in font:
            raise SystemExit(f"Glyph missing from Misaki Gothic: {ch} U+{ord(ch):04X}")
        tiles.append(font[code])
    if len(tiles) > 256:
        raise SystemExit("Font exceeds CGB VRAM bank 1")

    entries = json.loads((ROOT / "data" / "text.json").read_text(encoding="utf-8"))
    declarations = []
    seen = set()
    for entry in entries:
        name, kana = entry["id"], entry["kana"]
        if name in seen or not re.fullmatch(r"[a-z][a-z0-9_]*", name):
            raise SystemExit(f"Invalid or duplicate text ID: {name}")
        seen.add(name)
        rows = [""]
        for word in kana.split():
            if not word or len(word) > 18 or any(ch not in GLYPH or ch in "!?()" for ch in word):
                raise SystemExit(f"Invalid text {name}: {word!r}")
            if len(rows[-1]) + 1 + len(word) > 18:
                rows.append(word)
            else:
                rows[-1] = (rows[-1] + " " + word).lstrip()
        if not rows[0] or len(rows) > 3:
            raise SystemExit(f"Text exceeds three rows: {name}: {rows!r}")
        for i, row in enumerate(rows):
            suffix = f"_{i + 1}" if len(rows) > 1 else ""
            values = ", ".join(str(GLYPH[ch]) for ch in row)
            declarations.append(f"static const uint8_t msg_{name}{suffix}[] = {{ {values}, 0 }};")

    print(f"PASS text: {len(entries)} entries, up to 3 x 18 glyphs; Misaki Gothic {len(tiles)} tiles")
    if check:
        return
    OUT.mkdir(exist_ok=True)
    header = (
        '#ifndef FONT_DATA_H\n#define FONT_DATA_H\n#include <gb/gb.h>\n'
        f'#define FONT_COUNT {len(tiles)}\nBANKREF_EXTERN(font_data)\n'
        'extern const uint8_t font_tiles[FONT_COUNT * 16];\n#endif\n'
    )
    code = '#pragma bank 255\n#include "font_data.h"\nBANKREF(font_data)\n\n'
    code += 'const uint8_t font_tiles[FONT_COUNT * 16] = {\n'
    for tile in tiles:
        code += "    " + ", ".join(f"0x{row:02x}, 0x{row:02x}" for row in tile) + ",\n"
    macros = {
        "SPACE": " ", "ZERO": "0", "A": "A", "PLUS": "+", "DOT": ".",
        "TIMES": "×", "EQUALS": "=", "DIAMOND": "◆",
    }
    messages = "#ifndef MESSAGES_H\n#define MESSAGES_H\n#include <stdint.h>\n"
    messages += "".join(f"#define GL_{key} {GLYPH[ch]}\n" for key, ch in macros.items())
    messages += "\n" + "\n".join(declarations) + "\n#endif\n"
    for name, content in [("font_data.h", header), ("font_data.c", code + "};\n"), ("messages.h", messages)]:
        (OUT / name).write_text(content, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    generate(parser.parse_args().check)
