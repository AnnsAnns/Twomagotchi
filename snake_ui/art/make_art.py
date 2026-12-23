#!/usr/bin/env python3
"""Draw all graphics and write them as C arrays for the microcontroller.

usage: make_art.py <art.c> [<preview.png>]

Sprites use 4 bit per pixel and palettes of 16 colors with opacity. Variants of
a sprite, e.g. the players, share the pixels and only differ in the palette.
"""

import math
import sys
from multiprocessing import Pool

import numpy as np
from PIL import Image

import sprites as art
from canvas import Canvas
from font import BASELINE, GLYPHS, draw_text, strokes

P = art.PLAYERS
FRUITS = ("apple", "orange", "pear", "peach", "cherry")
MOODS = ("open", "blink", "eat", "dizzy")

# name, position inside of the sprite, True if all pictures share one palette,
# pictures as lists of variants
SPRITES = [
    ("grass", (0, 0), True, [[(art.grass, k, b) for b in (0, 1)] for k in range(3)]),
    ("flower", (6, 8), False, [[(art.flower, *colors)] for colors in (
        ("#ffffff", "#ffc83d"), ("#ff8fb0",), ("#ffe36a",), ("#dcc6ff", "#ffd96a"))]),
    ("clover", (6, 5), True, [[(art.clover,)]]),
    ("bush", (13, 13), True, [[(art.bush, flowers)] for flowers in (False, True)]),
    ("tree", (26, 57), True, [[(art.tree, "#ea4a40")]]),
    ("house", (31, 53), True, [[(art.house, "#4aa7d8", "#d9713e")]]),
    ("balloon", (11, 22), True, [[(art.balloon,)]]),
    ("grove", (20, 14), True, [[(art.grove,)]]),
    ("cloud", (29, 12), True, [[(art.cloud,)]]),
    ("stump", (28, 9), True, [[(art.stump,)]]),
    ("shadow", (8, 3), True, [[(art.shadow,)]]),
    ("fruit", (9, 10), False, [[(art.fruit, kind)] for kind in FRUITS]),
    ("head", (13, 14), True, [[(art.head, look, mood, p) for p in P]
                              for look in ("down", "side") for mood in MOODS]),
    ("back", (13, 14), False, [[(art.back, i)] for i in range(len(P))]),
    ("face", (20, 21), True, [[(art.face, mood, p) for p in P] for mood in MOODS]),
    ("crown", (10, 12), True, [[(art.crown,)]]),
    ("petal", (4, 3), True, [[(art.petal, color) for color in (
        "#ffb7d3", "#ffe07a", "#bfe3ff", "#ffffff")]]),
    ("coil", (25, 34), False, [[(art.coil, i)] for i in range(len(P))]),
    ("tongue", (4, 4), True, [[(art.tongue, look)] for look in ("down", "side")]),
    ("puff", (14, 13), True, [[(art.puff, age)] for age in range(4)]),
    ("spark", (15, 15), True, [[(art.spark, age)] for age in range(4)]),
    ("logo", (30, 34), False, [[(art.logo, i)] for i in range(len(art.LOGO))]),
    ("count", (0, 0), False, [[(art.count, text)] for text in ("Go!", "1", "2", "3")]),
]


def render(job):
    result = job[0](*job[1:])
    return result.pixels() if isinstance(result, Canvas) else np.asarray(result) / 255


def quantize(pictures):
    """Common palettes for pictures[picture][variant] -> indexes, palettes"""
    count = len(pictures[0])
    # one row per pixel: premultiplied colors of all variants
    rows = np.concatenate([np.concatenate([v.reshape(-1, 4) for v in p], axis=1) for p in pictures])
    data = rows.copy()
    for i in range(count):
        data[:, 4 * i:4 * i + 3] *= rows[:, 4 * i + 3:4 * i + 4]

    values, inverse, weights = np.unique((data * 255).round().astype(int), axis=0,
                                         return_inverse=True, return_counts=True)
    values = values / 255
    weights = np.sqrt(weights)
    centers = [np.zeros(4 * count)] if (data[:, 3::4] < 0.02).all(axis=1).any() \
        else [values[weights.argmax()]]
    dist = ((values - centers[0]) ** 2).sum(axis=1)
    while len(centers) < min(16, len(values)):
        centers.append(values[(dist * weights).argmax()])
        dist = np.minimum(dist, ((values - centers[-1]) ** 2).sum(axis=1))
    centers = np.array(centers)
    for _ in range(30):
        labels = ((values[:, None] - centers[None]) ** 2).sum(axis=2).argmin(axis=1)
        for k in range(len(centers)):
            if (labels == k).any() and (k or centers[0].any()):
                centers[k] = np.average(values[labels == k], axis=0, weights=weights[labels == k])

    indexes, start = [], 0
    labels = labels[inverse.reshape(-1)]
    for p in pictures:
        h, w = p[0].shape[:2]
        indexes.append(labels[start:start + w * h].reshape(h, w))
        start += w * h
    palettes = np.zeros((count, 16, 4))
    for i in range(count):
        alpha = centers[:, 4 * i + 3:4 * i + 4]
        palettes[i, :len(centers), :3] = np.clip(centers[:, 4 * i:4 * i + 3] / np.maximum(alpha, 1e-6), 0, 1)
        palettes[i, :len(centers), 3:] = np.where(alpha > 0.96, 1, np.where(alpha < 0.04, 0, alpha))
    return indexes, palettes


def rgb565(color):
    """Closest color of the display as 0xRRGGBB"""
    r, g, b = (int(round(c * m)) for c, m in zip(color, (31, 63, 31)))
    return (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2)


def c_bytes(values, per_line=16, fmt="0x%02x"):
    values = [fmt % v for v in values]
    return "\n".join("    " + ", ".join(values[i:i + per_line]) + ","
                     for i in range(0, len(values), per_line))


def pack(indexes):
    """Two pixels per byte, every row starts with a new byte"""
    h, w = indexes.shape
    rows = np.zeros((h, (w + 1) // 2 * 2), int)
    rows[:, :w] = indexes
    return (rows[:, ::2] << 4 | rows[:, 1::2]).reshape(-1)


def c_palettes(name, palettes):
    out = ["static const art_palette_t _%s_palettes[] = {" % name]
    for palette in palettes:
        out += ["    {", "        .color = {"]
        colors = ["RGB(0x%06x)" % rgb565(c[:3]) for c in palette]
        out += ["            " + ", ".join(colors[i:i + 4]) + "," for i in range(0, 16, 4)]
        out += ["        },", "        .opa = { %s }," % ", ".join(
            "%d" % round(c[3] * 255) for c in palette), "    },"]
    return "\n".join(out + ["};"])


def crop(pictures):
    """Remove the empty border that all pictures have in common"""
    if len({v.shape for p in pictures for v in p}) > 1:
        return pictures, 0, 0
    alpha = np.max([v[..., 3] for p in pictures for v in p], axis=0) > 0.04
    ys, xs = np.nonzero(alpha)
    part = (slice(ys.min(), ys.max() + 1), slice(xs.min(), xs.max() + 1))
    return [[v[part] for v in p] for p in pictures], xs.min(), ys.min()


def export_sprite(entry):
    name, (x, y), shared, jobs = entry
    pictures, left, top = crop([[render(job) for job in variants] for variants in jobs])
    x, y = x - left, y - top
    groups = [pictures] if shared else [[p] for p in pictures]
    code, items, preview = [], [], []
    for g, group in enumerate(groups):
        indexes, palettes = quantize(group)
        base = name if shared else "%s%d" % (name, g)
        code.append(c_palettes(base, palettes))
        for i in indexes:
            h, w = i.shape
            n = len(items)
            code.append("static const uint8_t _%s_map%d[] = {\n%s\n};" % (name, n, c_bytes(pack(i))))
            items.append("    { .map = _%s_map%d, .palettes = _%s_palettes,\n"
                         "      .width = %d, .height = %d, .x = %d, .y = %d }," % (name, n, base, w, h, x, y))
            preview += [palette[i] for palette in palettes]
    code.append("const art_sprite_t art_%s[] = {\n%s\n};" % (name, "\n".join(items)))
    return "\n\n".join(code), preview


def export_skins():
    out = ["const lv_color_t art_skin[][ART_CELL][ART_CELL] = {"]
    for player in range(len(P)):
        out.append("    {")
        for row in render((art.skin, player)):
            colors = ["RGB(0x%06x)" % rgb565(c[:3]) for c in row]
            out += ["        {"] + ["            " + ", ".join(colors[i:i + 4]) + ","
                                    for i in range(0, 16, 4)] + ["        },"]
        out.append("    },")
    return "\n".join(out + ["};"])


def export_bend():
    """Position across (1/8 pixel) and along the body in a curve from the top to the left"""
    values = []
    for y in range(16):
        for x in range(16):
            values += [min(255, round(math.hypot(x + 0.5, y + 0.5) * 8)),
                       int(math.atan2(y + 0.5, x + 0.5) / (math.pi / 2) * 16)]
    rows = ["    { " + ", ".join("{ %d, %d }" % (values[i + 2 * k], values[i + 2 * k + 1])
                                 for k in range(16)) + " }," for i in range(0, len(values), 32)]
    rows = [r.replace("}, { ", "},\n      { ", 16) if len(r) > 100 else r for r in rows]
    out = []
    for i in range(0, len(values), 32):
        cells = ["{ %d, %d }" % (values[i + 2 * k], values[i + 2 * k + 1]) for k in range(16)]
        out.append("    {\n        %s,\n        %s,\n    }," % (", ".join(cells[:8]), ", ".join(cells[8:])))
    return "const uint8_t art_bend[ART_CELL][ART_CELL][2] = {\n%s\n};" % "\n".join(out)


def export_font(name, size=1.0, weight=2.0, gap=3.0, line=16, chars=None):
    """Font in the format of LVGL, unknown characters use the fallback font"""
    chars = sorted(set(chars or (c for c in GLYPHS if c < "\u0100")))      # Latin-1
    top = 1 + weight / 2
    bottom = int(round(top + BASELINE * size + weight / 2))     # lower end of the capital letters
    # LVGL also reads the entry behind the end of the range
    bits, glyphs, ids = [], ["    { 0 },"], [0] * (ord(chars[-1]) - ord(chars[0]) + 2)
    for n, char in enumerate(chars):
        width = strokes(char)[0] * size
        c = Canvas(int(width + weight * 2 + 8), line + 4)
        draw_text(c, char, 2 + weight / 2, top, "#ffffff", size, weight, gap)
        alpha = (c.pixels()[..., 3] * 15).round().astype(int)
        ys, xs = np.nonzero(alpha)
        x0, y0, x1, y1 = (xs.min(), ys.min(), xs.max() + 1, ys.max() + 1) if len(xs) else (2, 0, 2, 0)
        glyphs.append("    { .bitmap_index = %d, .adv_w = %d, .box_w = %d, .box_h = %d, .ofs_x = %d, .ofs_y = %d },"
                      % (len(bits) // 2, round((width + gap) * 16), x1 - x0, y1 - y0, x0 - 2, bottom - y1))
        bits += list(alpha[y0:y1, x0:x1].reshape(-1))
        bits += [0] * (len(bits) % 2)
        ids[ord(char) - ord(chars[0])] = n + 1
    data = [bits[i] << 4 | bits[i + 1] for i in range(0, len(bits), 2)]
    return """static const uint8_t _{0}_bitmap[] = {{
{1}
}};

static const lv_font_fmt_txt_glyph_dsc_t _{0}_glyphs[] = {{
{2}
}};

static const uint8_t _{0}_ids[] = {{
{3}
}};

static const lv_font_fmt_txt_cmap_t _{0}_cmaps[] = {{
    {{
        .range_start = {4}, .range_length = {5}, .glyph_id_start = 0,
        .glyph_id_ofs_list = _{0}_ids, .list_length = {5},
        .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_FULL,
    }},
}};

static lv_font_fmt_txt_glyph_cache_t _{0}_cache;

static const lv_font_fmt_txt_dsc_t _{0}_dsc = {{
    .glyph_bitmap = _{0}_bitmap, .glyph_dsc = _{0}_glyphs, .cmaps = _{0}_cmaps,
    .cmap_num = 1, .bpp = 4, .bitmap_format = LV_FONT_FMT_TXT_PLAIN,
    .cache = &_{0}_cache,
}};

const lv_font_t art_{0} = {{
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,
    .line_height = {6}, .base_line = {7},
    .dsc = &_{0}_dsc, .fallback = LV_FONT_DEFAULT,
}};""".format(name, c_bytes(data), "\n".join(glyphs), c_bytes(ids, fmt="%d"),
              ord(chars[0]), len(ids) - 1, line, line - bottom)


def preview_sheet(pictures, path, zoom=4, width=300):
    x = y = 2
    height, places = 0, []
    for p in pictures:
        h, w = p.shape[:2]
        if x + w + 2 > width:
            x, y, height = 2, y + height + 2, 0
        places.append((x, y))
        x, height = x + w + 2, max(height, h)
    sheet = Image.new("RGB", (width, y + height + 2), art.GRASS)
    for p, place in zip(pictures, places):
        img = Image.fromarray((p * 255).round().astype("uint8"), "RGBA")
        sheet.paste(img, place, img)
    sheet.resize((sheet.width * zoom, sheet.height * zoom), Image.NEAREST).save(path)


def main():
    with Pool() as pool:
        results = pool.map(export_sprite, SPRITES, chunksize=1)
    parts = ["""/**
 * @ingroup     snake_ui
 * @{
 *
 * @file
 * @brief       Graphics, generated by art/make_art.py, do not edit
 *
 * @}
 */

#include "art.h"

#define RGB ART_RGB"""]
    parts += [code for code, _ in results]
    parts += [export_skins(), export_bend(), export_font("font"),
              export_font("font_small", 0.75, 1.6, 2.4, 12, "0123456789abcdef:IPv6 waitng.")]
    with open(sys.argv[1], "w") as f:
        f.write("\n\n".join(parts) + "\n")
    if len(sys.argv) > 2:
        preview_sheet([p for _, pictures in results for p in pictures], sys.argv[2])


if __name__ == "__main__":
    main()
