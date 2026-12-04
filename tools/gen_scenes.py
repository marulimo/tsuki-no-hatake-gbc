"""Compose the Web pixel art, then map each GBC tile to one four-color palette."""
import argparse
import os
import shutil
from collections import Counter, defaultdict
from functools import cache
from itertools import combinations
from pathlib import Path

from PIL import Image, ImageDraw, ImageOps

from gen_text import read_bdf, bdf_code

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "assets" / "scenes"
OUT = ROOT / "src" / "gen"
NEAREST = Image.Resampling.NEAREST
DARK = (16, 24, 40)
ITEMS = ("tank", "pump", "gold", "fan", "fert", "root", "spare", "dew", "basket",
         "jar", "lens", "silo", "pump2", "bee", "crow", "cart", "vane", "loam", "net", "stone")
SOURCES = (
    "title", "earth", "sprout", "op/bg", "op/dome", "op/pod-open",
    "op/pod-fall", "op/prop-0", "op/prop-1", "op/prop-2", "op/prop-3",
    *(f"op/hero-{n}" for n in (0, 1, 3, 4, 6, 7)),
    *(f"story/{stem}-{n}" for stem, nums in (
        ("antenna", range(1, 5)), ("robot", range(4)), ("soil", range(2)),
        ("till", range(2)), ("ship", range(3))) for n in nums),
    "story/ending", "story/farewell", "story/cat-sit", "story/cat-big",
    *(f"story/item-{item}" for item in ITEMS),
)
SIZE = (160, 88)
CROPS = ("lettuce0", "turnip1", "tomato0", "pumpkin0")


@cache
def asset(name):
    path = ASSETS / (name + ".png")
    if not path.exists() and "/" not in name:
        path = ROOT / "assets" / "crops" / (name + ".png")
    with Image.open(path) as im:
        return im.convert("RGBA")


def paste(canvas, name, x, y, scale=1, anchor=(0.5, 1), flip=False):
    im = asset(name)
    w, h = max(1, round(im.width * scale)), max(1, round(im.height * scale))
    im = im.resize((w, h), NEAREST)
    if flip:
        im = ImageOps.mirror(im)
    canvas.paste(im, (round(x - w * anchor[0]), round(y - h * anchor[1])), im)


def random_at(i):
    x = ((i + 1) * 2654435761) & 0xffffffff
    x = ((x ^ (x >> 15)) * 2246822519) & 0xffffffff
    return (x ^ (x >> 13)) / 4294967296


def moon(hero=None, robot=None, ant=0, soil=None, *, till=None, sow=None,
         storm=False, opening=None, night=False):
    # Web world: 192 x 288. The view is anchored to the lower end of the world,
    # with the same dome, plot quadrilateral, actors and radio coordinates.
    im = Image.new("RGB", SIZE, (18, 19, 29))
    scale = 0.72
    top = 135 if opening != "quiet" else 109
    def xy(x, y):
        return 6 + .76 * x, (y - top) * .59
    def at(name, x, y, k=1, anchor=(0.5, 1), flip=False):
        paste(im, name, *xy(x, y), scale * k, anchor, flip)

    bg = asset("op/bg").resize((146, 170), NEAREST)
    y = round(-top * .59) + 15
    im.paste(bg.crop((0, 0, 1, 170)).resize((6, 170)), (0, y))
    im.paste(bg.crop((145, 0, 146, 170)).resize((8, 170)), (152, y))
    im.paste(bg, (6, y))
    draw = ImageDraw.Draw(im)
    for i in range(18):
        draw.point((round(random_at(i) * 159), round(random_at(i + 50) * 27)), fill="#c8c3ad")
    paste(im, "earth", 132, 3, 1, (0.5, 0))

    if opening == "quiet":
        return im
    if opening == "fall":
        at("op/pod-fall", 103, 209, 1.2)
        for i in range(10):
            x, y = xy(106 + i * 5, 186 - i * 2)
            draw.point((round(x), round(y)), fill="#ffd585")
        return im
    at("op/pod-open", 24, 204)
    if opening == "seed":
        at("op/hero-0", 72, 235, 1.45)
        for i, name in enumerate(("prop-0", "prop-1", "prop-2", "prop-3")):
            at("op/" + name, 102 + i * 17, 235 + i % 2 * 9, 1.45)
        return im
    at("op/dome", 100, 250)
    tilled = till if till is not None else (0 if soil == "hard" else 16)
    sown = sow if sow is not None else (16 if soil in ("sprout", "young", "ripe") else 0)
    for i in range(16):
        v = (i // 4 + .5) / 4
        left, right = -23 - 13 * v, 41 + 13 * v
        width = (right - left) / 4
        x = 100 + left + (i % 4 + .5) * width
        y = 250 - 57 + 41 * v
        a, b = xy(x - width * .46, y - 4.7)
        tile = asset("story/soil-" + str(int(i < tilled)))
        tile = tile.resize((round(width * .92 * scale), 7), NEAREST)
        im.paste(tile, (round(a), round(b)), tile)
        if i < sown:
            if soil in ("young", "ripe"):
                crop = CROPS[int(random_at(i + 7) * 4)]
                at(crop + ("-ripe" if soil == "ripe" else "-unripe"), x, y + 4, .56 + v * .13)
            else:
                at("sprout", x, y + 4)
    if ant:
        at(f"story/antenna-{ant}", 178, 244, 1, (.417, 1))
    if robot is not None:
        at(f"story/robot-{robot}", 170, 281, 1.18)
    if till is not None:
        at(f"story/till-{int(till > 8)}", 101, 278, 1.15)
    elif sow is not None:
        at("op/hero-4", 101, 278, 1.15, flip=True)
    elif hero is not None:
        at(f"op/hero-{hero}", 64 if opening == "dome" else 145, 279, 1.12)
    if storm:
        for i in range(45):
            x, y = round(random_at(i + 3) * 155), round(random_at(i + 90) * 87)
            c = im.getpixel((x, y))
            draw.line((x, y, x + 1, y), fill=tuple((v * 2 + dust) // 3 for v, dust in zip(c, (169, 164, 161))))
    if night:
        im = Image.blend(im, Image.new("RGB", SIZE, (10, 12, 25)), .46)
        paste(im, "earth", 132, 3, 1, (0.5, 0))
    return im


def ending(farewell=False, ship=None):
    artwork = asset("story/farewell" if farewell else "story/ending").copy()
    earth = artwork.crop((89, 3, 127, 41))
    ImageDraw.Draw(artwork).rectangle((89, 3, 126, 40), fill=artwork.getpixel((126, 1)))
    if farewell:
        paste(artwork, "story/cat-sit", 100, 128, anchor=(0, 1))
    art = artwork.crop((0, 6, 128, 137)).resize(SIZE, NEAREST).convert("RGB")
    art.paste(earth.resize((31, 31), NEAREST), (125, 0))
    if ship is not None:
        paste(art, f"story/ship-{ship % 2}", 44, (7, 21, 40)[ship], .78)
    return art


def flight(step):
    im = Image.new("RGB", SIZE, (18, 19, 29))
    draw = ImageDraw.Draw(im)
    for i in range(45):
        x = round(random_at(i) * 158 - step * 9) % 160
        y = round(random_at(i + 81) * 86)
        draw.point((x, y), fill=("#635e69", "#dad4af")[i % 3 == 0])
    if step < 2:
        draw.ellipse((-28, 65 + step * 13, 107, 142), fill="#85869b", outline="#b3acaf")
    paste(im, "earth", 113, 8, (1.75, 2.35, 3.15)[step], (0.5, 0))
    paste(im, "story/ship-2", 57 + step * 17, 62 - step * 6, (1.0, .8, .55)[step])
    return im


def title():
    im = Image.new("RGB", (160, 144), DARK)
    # The source contains the dome and Earth, with no title lettering.
    im.paste(asset("title").resize((160, 92), NEAREST).convert("RGB"), (0, 0))
    font, unicode = read_bdf(Path(os.environ["MISAKI_BDF"]))
    draw = ImageDraw.Draw(im)
    x = 15
    for letter in "つきの はたけ":
        if letter != " ":
            for y, row in enumerate(font[bdf_code(letter, unicode)]):
                for px in range(8):
                    if row & (128 >> px):
                        left, top = x + px * 2, 2 + y * 2
                        draw.rectangle((left, top, left + 1, top + 1), fill="#fff3bf")
        x += 16 if letter != " " else 8
    return im


def example(kind):
    if kind == "shop":
        im = moon(0, 1, 1, "ripe")
        for i, name in enumerate(("tank", "pump", "gold", "fan")):
            paste(im, f"story/item-{name}", 44 + i * 24, 85, .63)
        return im
    im = Image.new("RGB", SIZE, DARK)
    draw = ImageDraw.Draw(im)
    coords = ((57, 17), (93, 17), (57, 52), (93, 52))
    if kind == "water":
        coords = ((62, 30), (100, 30))
    for i, (x, y) in enumerate(coords):
        draw.rounded_rectangle((x - 13, y - 7, x + 13, y + 22), radius=3,
                               fill="#4d382d", outline="#c2ac75" if i in (0, 1) else "#776652")
        paste(im, "lettuce0-" + ("ripe" if i else "unripe"), x, y + 12)
        for j in range(2):
            draw.ellipse((x - 6 + j * 7, y + 14, x - 2 + j * 7, y + 18),
                         outline="#7ae8ff", fill="#7ae8ff" if j == 0 or i == 1 else None)
    if kind == "water":
        draw.polygon(((100, 9), (96, 17), (99, 20), (103, 20), (105, 17)), fill="#7ae8ff")
    else:
        for x, y, dx, dy in ((73, 20, 1, 0), (57, 41, 0, 1), (93, 41, 0, 1)):
            if kind == "spread" and x == 93:
                continue
            draw.line((x, y, x + dx * 7, y + dy * 7), fill="#7ae8ff", width=2)
            draw.polygon(((x + dx * 8, y + dy * 8), (x + dx * 4 + dy * 3, y + dy * 4 + dx * 3),
                          (x + dx * 4 - dy * 3, y + dy * 4 - dx * 3)), fill="#7ae8ff")
    return im


def score_example():
    im = Image.new("RGB", SIZE, DARK)
    draw = ImageDraw.Draw(im)
    font, unicode = read_bdf(Path(os.environ["MISAKI_BDF"]))

    def label(text, x, y, scale=1):
        for char in text:
            source = chr(ord(char) + 0xfee0) if char.isascii() and char.isdigit() else char
            for dy, row in enumerate(font[bdf_code(source, unicode)]):
                for dx in range(8):
                    if row & (128 >> dx):
                        left, top = x + dx * scale, y + dy * scale
                        draw.rectangle((left, top, left + scale - 1, top + scale - 1), fill="#fff3bf")
            x += 8 * scale

    for crop, x, dots, name in (("turnip1", 44, 3, "カブ"), ("lettuce0", 108, 2, "レタス")):
        draw.rounded_rectangle((x - 18, 4, x + 18, 36), radius=3, fill="#4d382d", outline="#c2ac75")
        paste(im, crop + "-ripe", x, 24, .75)
        for i in range(dots):
            left = x - dots * 4 + i * 8 + 1
            draw.ellipse((left, 26, left + 5, 31), fill="#7ae8ff")
        label(name, x - len(name) * 4, 40)
    label("+", 72, 20, 2)
    label("3+2=5", 26, 53)
    label("2かぶ", 102, 53)
    label("5×2×10=100", 40, 72)
    return im


def pictures():
    days = [(0, 2, 1, "young"), (6, 0, 2, "ripe"), (0, 0, 3, "ripe"),
            (3, 3, 3, "ripe"), (7, 0, 4, "ripe"), (0, 2, 4, "ripe")]
    cat = flight(2)
    paste(cat, "story/cat-big", 58, 83, .95)
    return {
        "title": title(),
        **{f"op_{name}": moon(7 if name in ("radio", "night") else 3, ant=1, soil="hard",
                              opening=name, night=name == "night")
           for name in ("quiet", "fall", "seed", "dome", "radio", "night")},
        "intro": moon(0, ant=1, soil="hard"), "intro_hoe": moon(3, ant=1, soil="hard"),
        "intro_till": moon(ant=1, soil="hard", till=5), "intro_till2": moon(ant=1, soil="hard", till=14),
        "intro_tilled": moon(0, ant=1, soil="tilled"),
        "intro_sow": moon(ant=1, soil="tilled", sow=4), "intro_sow2": moon(ant=1, soil="tilled", sow=13),
        "intro_sprout": moon(1, ant=1, soil="sprout"),
        "robot_box": moon(3, 3, 1, "young"), "robot_welcome": moon(3, 1, 1, "young"),
        "robot_hero": moon(0, 1, 1, "young"), "robot": moon(0, 2, 1, "young"),
        **{f"day{i}": moon(*args, storm=i == 5) for i, args in enumerate(days, 2)},
        "ending": ending(), "ship_high": ending(ship=0), "ship_mid": ending(ship=1),
        "ship_low": ending(ship=2), "farewell": ending(farewell=True),
        **{f"flight{i + 1}": flight(i) for i in range(3)}, "cat": cat,
        **{f"help_{kind}": example(kind) for kind in ("water", "spread", "chain", "shop")},
        "help_score": score_example(),
    }


def rgb15(color):
    r, g, b = (round(c * 31 / 255) for c in color)
    return r | (g << 5) | (b << 10)


def rgb24(value):
    return tuple((value >> n & 31) * 255 // 31 for n in (0, 5, 10))


def distance(a, b):
    return sum(w * (x - y) ** 2 for x, y, w in zip(a, b, (2, 3, 2)))


def quantize(colors, slots):
    sample = Image.new("RGB", (sum(colors.values()), 1))
    sample.putdata([c for c, n in colors.items() for _ in range(n)])
    q = sample.quantize(colors=slots, method=Image.Quantize.MEDIANCUT)
    p = q.getpalette()
    result = [rgb24(rgb15(tuple(p[i * 3:i * 3 + 3]))) for _, i in q.getcolors()]
    return tuple((result + [result[-1]] * slots)[:slots])


def assign(histograms, count, background=None):
    def with_background(histogram):
        foreground = Counter({c: n for c, n in histogram.items() if c != background})
        return (*quantize(foreground or histogram, 3), background)

    if background is not None:
        local = [with_background(h) for h in histograms]
    else:
        local = [quantize(h, 4) for h in histograms]
    all_colors = set().union(*histograms)
    @cache
    def best(color, palette):
        return min(range(4), key=lambda i: distance(color, palette[i]))
    @cache
    def errors(palette):
        distances = {c: distance(c, palette[best(c, palette)]) for c in all_colors}
        return tuple(sum(n * distances[c] for c, n in h.items()) for h in histograms)
    unique = sorted(set(local))
    scores = [float("inf")] * len(histograms)
    palettes = []
    for _ in range(count):
        palette = min(unique, key=lambda p: sum(min(a, b) for a, b in zip(scores, errors(p))))
        palettes.append(palette)
        scores = [min(a, b) for a, b in zip(scores, errors(palette))]
    for _ in range(4):
        score = [errors(p) for p in palettes]
        groups = [Counter() for _ in palettes]
        for i, h in enumerate(histograms):
            groups[min(range(count), key=lambda j: score[j][i])].update(h)
        for i, h in enumerate(groups):
            if h:
                palettes[i] = quantize(h, 4) if background is None else with_background(h)
    scores = [errors(p) for p in palettes]
    choice = [min(range(count), key=lambda j: scores[j][i]) for i in range(len(histograms))]
    return palettes, choice, best


def representative_tiles(im, count):
    palette = tuple(dict.fromkeys(quantize(Counter(pixels(im)), count)))

    @cache
    def representative(color):
        return min(palette, key=lambda c: distance(color, c))

    return palette, [tuple(map(representative, tile)) for tile in tiles(im)]


def pack_scene(palette, source):
    # Select only from the shared colors. Score omissions in pixels, giving
    # colors that fill most of a tile extra weight to protect continuous surfaces.
    indexed = {color: i for i, color in enumerate(palette)}
    histograms = [Counter(indexed[c] for c in tile) for tile in source]
    signatures = Counter(tuple(sorted(h.items())) for h in histograms)
    weights = list(signatures.values())
    candidates = set()
    for h in histograms:
        colors = [i for i, _ in h.most_common(6)]
        for group in combinations(colors, min(4, len(colors))):
            candidates.add(tuple(sorted(group)))
    # Combine the small palettes too, so single-color and two-color tiles
    # don't use a hardware palette on their own.
    small = sorted(candidates, key=lambda p: (len(p), p))
    for i, a in enumerate(small):
        if len(a) >= 4:
            break
        for b in small[i + 1:]:
            combined = tuple(sorted(set(a) | set(b)))
            if len(combined) <= 4:
                candidates.add(combined)
    candidates = sorted(candidates)
    costs = []
    for group in candidates:
        substitutions = [
            0 if i in group else 1 + min(distance(c, palette[j]) for j in group) / 12000
            for i, c in enumerate(palette)
        ]
        costs.append([sum(n * (3 if n >= 32 else 1) * substitutions[i] for i, n in h)
                      for h in signatures])

    def select(current):
        return min(range(len(candidates)), key=lambda index: sum(
            n * min(a, b) for n, a, b in zip(weights, current, costs[index])))

    selected = []
    current = [float("inf")] * len(signatures)
    for _ in range(7):
        best = select(current)
        selected.append(best)
        current = list(map(min, current, costs[best]))
    for _ in range(2):
        for i in range(7):
            others = selected[:i] + selected[i + 1:]
            selected[i] = select(list(map(min, *(costs[j] for j in others))))

    choices = {h: min(range(7), key=lambda p: costs[selected[p]][i])
               for i, h in enumerate(signatures)}
    groups = [tuple(palette[j] for j in candidates[i]) for i in selected]
    attrs = [choices[tuple(sorted(h.items()))] for h in histograms]
    return [g + (g[-1],) * (4 - len(g)) for g in groups], attrs


@cache
def nearest_color(color, palette):
    return min(range(4), key=lambda i: distance(color, palette[i]))


def decode(tile, palette):
    return [palette[(tile[y * 2] >> x & 1) | ((tile[y * 2 + 1] >> x & 1) << 1)]
            for y in range(8) for x in range(7, -1, -1)]


def fit_scene(colors, source):
    groups, attrs = pack_scene(colors, source)
    omissions = Counter((c, groups[j][nearest_color(c, groups[j])])
                        for tile, j in zip(source, attrs) for c in tile if c not in groups[j])
    return groups, attrs, omissions


def scene_tiles(im, *, keep_accents=True):
    raw = tiles(im)
    colors, source = representative_tiles(im, 24)
    total = im.width * im.height
    colors = tuple(c for c in colors if any(c in tile for tile in source))
    fit = fit_scene(colors, source)
    if sum(fit[2].values()) > .02 * total:
        initial = colors, source, fit
        colors, source, fit = refine_colors(raw, colors, source, fit, total, keep_accents)
        if keep_accents and len(colors) < 16:
            alternative = refine_colors(raw, *initial, total, False)
            if len(alternative[0]) > len(colors) and sum(alternative[2][2].values()) <= .02 * total:
                colors, source, fit = alternative
    palettes, attrs, _ = fit
    encoded = [encode(tile, palettes[group], nearest_color) for tile, group in zip(source, attrs)]
    different = sum(a != b for tile, data, group in zip(source, encoded, attrs)
                    for a, b in zip(tile, decode(data, palettes[group])))
    return colors, palettes, attrs, encoded, different


def refine_colors(raw, colors, source, fit, total, keep_accents):
    # Refine the image-wide mapping before encoding. A merge or a promoted
    # shade applies to every occurrence of a source RGB value in the picture.
    original = colors
    mapping = {a: b for tile, ref in zip(raw, source) for a, b in zip(tile, ref)}
    raw_counts = Counter(c for tile in raw for c in tile)
    initial_counts = Counter(c for tile in source for c in tile)
    anchors = {c for c, _ in initial_counts.most_common(2)} if keep_accents else set()
    # Keep the dominant shade of recognizable accents through the global
    # reduction: foliage, glass/water, warm props, and light markings.
    accent_tests = (
        lambda r, g, b: g >= r + 24 and g >= b + 24,
        lambda r, g, b: b >= r + 48 and g >= r + 24,
        lambda r, g, b: r >= g + 32 and r >= b + 56 and r >= 150,
        lambda r, g, b: min(r, g, b) >= 160,
    )
    for is_accent in accent_tests if keep_accents else ():
        accent = next((c for c, n in initial_counts.most_common() if n >= 24 and is_accent(*c)), None)
        if accent is not None:
            anchors.add(accent)

    def merge_cost(a, b):
        saturation = max(a) - min(a)
        into_saturation = max(b) - min(b)
        # Gray shadows in the soil and craters should stay gray even when
        # many of their tiles also contain a green or blue object.
        tint = 8 if saturation < 42 and into_saturation > 65 else 1
        return tint * (1 + distance(a, b) / 1000)

    while sum(fit[2].values()) > .004 * total:
        omissions = fit[2]
        freq = Counter(c for tile in source for c in tile)
        if keep_accents:
            eligible = {(a, b) for pair in omissions for a, b in (pair, pair[::-1])
                        if a not in anchors}
            if not eligible:
                break
            a, b = max(eligible, key=lambda pair: (
                (omissions[pair] + omissions[pair[::-1]]) /
                merge_cost(*pair) / (1 + freq[pair[0]] / 600), pair))
        else:
            a, b = max(omissions, key=lambda pair:
                       (omissions[pair] + omissions[pair[::-1]]) / (1 + distance(*pair) / 2200))
            if freq[a] > freq[b]:
                a, b = b, a
        mapping = {c: b if d == a else d for c, d in mapping.items()}
        colors = tuple(c for c in colors if c != a)
        source = [tuple(b if c == a else c for c in tile) for tile in source]
        fit = fit_scene(colors, source)

    # Restore finer shades where their occurrences can share a palette. Use
    # both the initial representatives and RGB555 shades seen in the source.
    candidates = tuple(dict.fromkeys((*original, *(rgb24(rgb15(c)) for c in raw_counts))))
    while len(colors) < 16:
        allowed = defaultdict(set)
        for tile, group, ref in zip(raw, fit[1], source):
            if len(set(ref)) > 2:
                for c in set(tile):
                    allowed[c].add(group)
        target = (.02 * total - sum(fit[2].values())) / (16 - len(colors))
        proposals = {}
        for c in candidates:
            if c in colors:
                continue
            gains = {d: (distance(d, mapping[d]) - distance(d, c)) * n
                     for d, n in raw_counts.items()}
            for group in range(7):
                moved = frozenset(d for d, gain in gains.items() if gain > 0 and allowed[d] <= {group})
                if moved:
                    proposals[c, moved] = sum(gains[d] for d in moved)
            for d, gain in sorted(gains.items(), key=lambda pair: -pair[1])[:3]:
                if gain > 0:
                    proposals[c, frozenset((d,))] = gain
        def order(pair):
            pixels = sum(raw_counts[d] for d in pair[1])
            return pixels > max(5, target), -proposals[pair], pair[0], sorted(pair[1])

        ranked = sorted(proposals, key=order)[:48]
        # Restore an isolated original shade if the shared approximations
        # above all use the remaining pixel budget.
        for d, n in raw_counts.items():
            c = rgb24(rgb15(d))
            if n <= max(2, target) and c not in colors and distance(d, c) < distance(d, mapping[d]):
                ranked.append((c, frozenset((d,))))
        for c, moved in ranked:
            new_map = mapping | dict.fromkeys(moved, c)
            new_colors = tuple(d for d in (*colors, c) if d in set(new_map.values()))
            if len(new_colors) <= len(colors):
                continue
            refined = [tuple(new_map[d] for d in tile) for tile in raw]
            new_fit = fit_scene(new_colors, refined)
            if sum(new_fit[2].values()) <= min(.02 * total, sum(fit[2].values()) + max(target * 2, 6)):
                colors, source, fit, mapping = new_colors, refined, new_fit, new_map
                break
        else:
            break
    return colors, source, fit


def tiles(im):
    return [pixels(im.crop((x, y, x + 8, y + 8)))
            for y in range(0, im.height, 8) for x in range(0, im.width, 8)]


def pixels(im):
    return im.get_flattened_data() if hasattr(im, "get_flattened_data") else list(im.getdata())


def encode(pixels, palette, nearest):
    out = []
    indexes = [nearest(c, palette) for c in pixels]
    for y in range(0, 64, 8):
        for plane in (0, 1):
            out.append(sum(((n >> plane) & 1) << (7 - x) for x, n in enumerate(indexes[y:y + 8])))
    return tuple(out)


def array(name, data, ctype="uint8_t", width=16):
    body = "\n".join("    " + ", ".join(f"0x{v:02x}" for v in data[i:i + width]) + ","
                     for i in range(0, len(data), width))
    return f"const {ctype} {name}[] = {{\n{body}\n}};\n"


def write(name, code):
    (OUT / name).write_text(code, encoding="utf-8", newline="\n")


def generate(copy, report=False):
    if copy:
        for name in SOURCES:
            dest = ASSETS / (name + ".png")
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(Path(os.environ["WEB_SRC"]) / "img" / (name + ".png"), dest)
    images = pictures()
    report_only = report and not copy
    header = '#ifndef SCENE_DATA_H\n#define SCENE_DATA_H\n#include <gb/gb.h>\n#include <gb/cgb.h>\n'
    header += "enum { ART_NONE, " + ", ".join("ART_" + n.upper() for n in images) + ", ART_COUNT };\n"
    header += "enum { " + ", ".join("ICON_" + n.upper() for n in ITEMS) + " };\n"
    header += ("typedef struct { uint8_t bank, count, rows; const uint8_t *data, *map, *attrs; "
               "const palette_color_t *palette; } Picture;\n"
               "extern const Picture pictures[ART_COUNT];\n"
               "BANKREF_EXTERN(icon_data)\n"
               "extern const uint8_t icon_tiles[], icon_palettes[];\n"
               "extern const palette_color_t icon_colors[];\n#endif\n")
    fixed = '#include "scene_data.h"\n'
    descriptors = ["    { 0 },"]

    over = []
    for index, (name, im) in enumerate(images.items()):
        # The title has larger areas of the same neutral soil and uses the
        # unanchored reduction to keep saturated accents out of its shadows.
        shared, palettes, attrs, encoded, different = scene_tiles(im, keep_accents=name != "title")
        ratio = different / (im.width * im.height)
        if report:
            print(f"{name}: {different}/{im.width * im.height} pixels ({ratio:.2%}), {len(shared)} colors")
        if ratio > .02:
            over.append(name)
        if report_only:
            continue
        unique = {}
        ids = []
        for bytecode in encoded:
            ids.append(unique.setdefault(bytecode, len(unique)))
        if len(unique) > 256:
            raise SystemExit(f"{name}: {len(unique)} unique tiles exceeds one VRAM bank")
        # Group consecutive images, staying below a single 16 KiB bank.
        if index % 3 == 0:
            bank = f"art_{index // 3:02d}"
            fixed += f"BANKREF_EXTERN({bank})\n"
            code = f'#pragma bank 255\n#include "scene_data.h"\nBANKREF({bank})\n'
        code += array(name + "_tiles", [n for tile in unique for n in tile])
        code += array(name + "_map", ids)
        code += array(name + "_attrs", [p + 1 for p in attrs])
        code += array(name + "_palette", [rgb15(c) for p in palettes for c in p], "palette_color_t", 4)
        for suffix in ("tiles", "map", "attrs", "palette"):
            ctype = "palette_color_t" if suffix == "palette" else "uint8_t"
            fixed += f"extern const {ctype} {name}_{suffix}[];\n"
        descriptors.append(f"    {{ BANK({bank}), {len(unique) % 256}, {im.height // 8}, {name}_tiles, "
                           f"{name}_map, {name}_attrs, {name}_palette }},")
        if index % 3 == 2 or index == len(images) - 1:
            write(bank + ".c", code)

    if report_only:
        print(f"Checked {len(images)} scene pictures")
        if over:
            raise SystemExit("Over 2%: " + ", ".join(over))
        return

    icons = []
    bg = rgb24(rgb15(DARK))
    for item in ITEMS:
        im = Image.new("RGB", (16, 16), bg)
        thumb = asset("story/item-" + item).resize((16, 16), NEAREST)
        im.paste(thumb, (0, 0), thumb)
        icons.append(im)
    palettes, attrs, nearest = assign([Counter(pixels(im)) for im in icons], 5, bg)
    code = '#pragma bank 255\n#include "scene_data.h"\nBANKREF(icon_data)\n'
    code += array("icon_tiles", [b for im, p in zip(icons, attrs)
                                for tile in tiles(im) for b in encode(tile, palettes[p], nearest)])
    code += array("icon_palettes", [p + 3 for p in attrs])
    code += array("icon_colors", [rgb15(c) for p in palettes for c in p], "palette_color_t", 4)
    write("icon_data.c", code)
    write("scene_data.h", header)
    write("scene_data.c", fixed + "const Picture pictures[ART_COUNT] = {\n" + "\n".join(descriptors) + "\n};\n")
    print(f"Generated {len(images)} scene pictures and {len(icons)} shop icons")
    if over:
        raise SystemExit("Over 2%: " + ", ".join(over))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--copy", action="store_true", help="copy the source PNGs from WEB_SRC")
    parser.add_argument("--report", action="store_true", help="report differing pixels for every picture")
    args = parser.parse_args()
    generate(args.copy, args.report)
