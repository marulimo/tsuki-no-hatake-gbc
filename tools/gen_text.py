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
    "。、！？「」・ー…＋−×＝+-.=:/◆▼"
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


def wrap(words):
    rows = []
    for word in words:
        if rows and len(rows[-1]) + 1 + len(word) <= 18:
            rows[-1] += " " + word
        else:
            rows.append(word)
    return rows


def paginate(words, name, allow_split):
    rows = wrap(words)
    if len(rows) <= 3:
        return [rows]
    if not allow_split:
        raise SystemExit(f"Text exceeds three rows: {name}: {rows!r}")
    for i in range(len(words) - 1, 0, -1):
        if words[i - 1].endswith(tuple("。！？")) and len(wrap(words[:i])) <= 3:
            return [wrap(words[:i]), *paginate(words[i:], name, True)]
    raise SystemExit(f"Add a sentence break within three rows: {name}: {rows!r}")


def values(row):
    return ", ".join([*(str(GLYPH[ch]) for ch in row), "0"])


def row_arrays(declarations, name, rows):
    refs = []
    for i, row in enumerate(rows):
        symbol = f"msg_{name}" + (f"_{i + 1}" if len(rows) > 1 else "")
        declarations.append(f"static const uint8_t {symbol}[] = {{ {values(row)} }};")
        refs.append(symbol)
    return "{ " + ", ".join(refs + ["0"] * (3 - len(refs))) + " }"


def write_pages(file, include, declarations, tables):
    guard = file.removesuffix(".h").upper() + "_H"
    content = f'#ifndef {guard}\n#define {guard}\n{include}\n'
    content += "\n".join(declarations + tables)
    (OUT / file).write_text(content + "\n#endif\n", encoding="utf-8", newline="\n")


def generate(check):
    font, unicode = read_bdf(Path(os.environ["MISAKI_BDF"]))
    tiles = []
    # Some proportional/glyph aliases have the same intended gameplay shape.
    aliases = {"−": "－"}
    for ch in ALPHABET:
        # Keep one tile per digit while using the full Japanese font body.
        source = chr(ord(ch) + 0xfee0) if "0" <= ch <= "9" else ch
        code = bdf_code(source, unicode)
        if code not in font and ch in aliases:
            code = bdf_code(aliases[ch], unicode)
        if code not in font:
            raise SystemExit(f"Glyph missing from Misaki Gothic: {ch} U+{ord(ch):04X}")
        tiles.append(font[code])
    if len(tiles) > 256:
        raise SystemExit("Font exceeds CGB VRAM bank 1")

    entries = json.loads((ROOT / "data" / "text.json").read_text(encoding="utf-8"))
    declarations, art_text, shop_text = [], [], []
    scenes, shop_says, items, names = {}, [], {}, []
    seen = set()
    for entry in entries:
        name, kana = entry["id"], entry["kana"]
        if name in seen or not re.fullmatch(r"[a-z][a-z0-9_]*", name):
            raise SystemExit(f"Invalid or duplicate text ID: {name}")
        seen.add(name)
        group = entry.get("group")
        words = kana.split()
        if not words:
            raise SystemExit(f"Empty text: {name}")
        for word in words:
            if len(word) > 18 or any(ch not in GLYPH or ch in "!?()" for ch in word):
                raise SystemExit(f"Invalid text {name}: {word!r}")
        art = entry.get("art")
        if group == "shop_say" or "\n" in kana:
            rows = kana.splitlines()
            if len(rows) > 3 or any(not row or len(row) > 18 for row in rows):
                raise SystemExit(f"Explicit rows exceed three by eighteen glyphs: {name}")
            pages = [rows]
        else:
            pages = paginate(words, name, bool(art) or group == "item_info")
        for index, rows in enumerate(pages):
            page_name = name if index == 0 else f"{name}_part{index + 1}"
            if art:
                who = entry.get("speaker")
                speaker = f"msg_speaker_{who}" if who else "0"
                frames = [art, *entry.get("frames", [])]
                art_ids = [f"ART_{frame.upper()}" for frame in frames] + ["ART_NONE"] * (3 - len(frames))
                refs = row_arrays(art_text, page_name, rows)
                scenes.setdefault(group, []).append(f"    {{ {speaker}, {refs}, {{ {', '.join(art_ids)} }} }},")
            elif group == "shop_say":
                shop_says.append("    " + row_arrays(shop_text, page_name, rows) + ",")
            elif group == "item_info":
                items.setdefault(entry["item"], []).append(row_arrays(shop_text, page_name, rows))
            elif group == "item_names":
                if len(rows) != 1 or len(rows[0]) > 16:
                    raise SystemExit(f"Item name exceeds the shop row: {name}")
                row_arrays(shop_text, page_name, rows)
                names.append((name.removeprefix("name_"), "msg_" + page_name))
            else:
                row_arrays(declarations, page_name, rows)

    print(f"PASS text: {len(entries)} entries, up to 3 x 18 glyphs; Misaki Gothic {len(tiles)} tiles")
    if any(len(pages) > 2 for pages in items.values()):
        raise SystemExit("An item description exceeds two shop pages")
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
        "TIMES": "×", "EQUALS": "=", "DIAMOND": "◆", "BANG": "！",
        "DOWN": "▼", "SLASH": "/",
    }
    messages = "#ifndef MESSAGES_H\n#define MESSAGES_H\n#include <stdint.h>\n"
    messages += "".join(f"#define GL_{key} {GLYPH[ch]}\n" for key, ch in macros.items())
    messages += "\n" + "\n".join(declarations) + "\n#endif\n"
    for name, content in [("font_data.h", header), ("font_data.c", code + "};\n"), ("messages.h", messages)]:
        (OUT / name).write_text(content, encoding="utf-8", newline="\n")
    scene_tables = [
        f"static const ScenePage pages_{name}[] = {{\n" + "\n".join(pages) + "\n};"
        for name, pages in scenes.items()
    ]
    write_pages("scene_text.h", '#include "messages.h"', art_text, scene_tables)
    shop_tables = [
        "static const uint8_t *const shop_say[][3] = {\n" + "\n".join(shop_says) + "\n};",
        "static const uint8_t *const item_names[ITEM_COUNT] = {\n" +
        "\n".join(f"    [ITEM_{item.upper()}] = {name}," for item, name in names) + "\n};",
        "static const uint8_t *const item_info[ITEM_COUNT][2][3] = {\n" +
        "\n".join(f"    [ITEM_{item.upper()}] = {{ {', '.join(pages)} }}," for item, pages in items.items()) + "\n};",
    ]
    write_pages("shop_text.h", "#include <stdint.h>", shop_text, shop_tables)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    generate(parser.parse_args().check)
