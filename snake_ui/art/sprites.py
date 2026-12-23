"""All graphics of the snake game.

Each function draws one sprite in final pixels, see canvas.py. To use a picture
from a file instead, return Image.open("file.png").convert("RGBA").
"""

import math

from canvas import Canvas, arc, mix, spline
from font import strokes, text_width

INK = "#5a3a22"
CREAM = "#fff6dc"
GRASS = "#7cc650"
LEAF = "#52a83e"
LEAF_DARK = "#2b7a42"
LEAF_LIGHT = "#8fd154"
LEAF_LINE = "#27633a"
SHADOW = "#2f6b2c"
BARK = "#a87549"
BARK_DARK = "#6b4326"
EYE = "#2e1d1b"
BLUSH = "#ff8a94"

# different also for people who cannot tell red from green, see Brook and Plum
PLAYERS = [
    dict(base="#f2694f", light="#ffa587", dark="#c23c3a", accent="#fff0d2", line="#7a2430"),
    dict(base="#66c1f5", light="#b4e6ff", dark="#358fd6", accent="#ffffff", line="#1c4a83"),
    dict(base="#fcc93e", light="#ffe98e", dark="#e39a1c", accent="#f07f2e", line="#85500f"),
    dict(base="#8f59cc", light="#c29df0", dark="#6438a3", accent="#ffc4e1", line="#38205f"),
]

# ground ---------------------------------------------------------------------


def grass(shape, bright):
    """Meadow with a pattern of small triangles, circles or squares"""
    c = Canvas(16, 16)
    base = mix(GRASS, "#f2ffb0", 0.07 * bright)
    light, dark = mix(base, "#e6ff9a", 0.33), mix(base, "#2f8a3a", 0.20)
    c.poly([(0, 0), (16, 0), (16, 16), (0, 16)], base)
    for x, y, r, color in ((4, 4.4, 2.7, light), (12, 12.4, 2.7, light),
                           (12, 4.2, 1.4, dark), (4, 12.2, 1.4, dark)):
        if shape == 0:
            c.poly([(x, y - r), (x + r * 1.05, y + r * 0.8), (x - r * 1.05, y + r * 0.8)], color)
        elif shape == 1:
            c.ellipse(x, y, r * 0.9, r * 0.9, color)
        else:
            c.poly([(x - r * 0.8, y - r * 0.8), (x + r * 0.8, y - r * 0.8),
                    (x + r * 0.8, y + r * 0.8), (x - r * 0.8, y + r * 0.8)], color)
    return c


def flower(petal, heart=None):
    """Daisy with a heart, or a tulip. Narrower than a snake, which has to hide it."""
    c = Canvas(12, 15)
    c.stroke(spline([(6, 7), (6.3, 10), (6, 13.4)], False), 1.2, "#3f8a3c")
    c.ellipse(3.4, 11.8, 2.5, 1.2, "#4d9c40", angle=28)
    c.ellipse(8.8, 12, 2.5, 1.2, "#4d9c40", angle=-28)
    if heart:
        for a in range(5):
            c.ellipse(6 + 2.7 * math.cos(a * 1.2566 - 1.57), 5.6 + 2.7 * math.sin(a * 1.2566 - 1.57),
                      2, 2, petal)
        c.shade(0, 1.6, mix(petal, "#7a5a9a", 0.45), 0.5, 0.8)
        c.ellipse(6, 5.6, 1.7, 1.6, heart)
    else:
        c.blob([(2.6, 2.4), (4.6, 3.6), (6, 1.8), (7.4, 3.6), (9.4, 2.4), (9.6, 6.4), (6, 9.2),
                (2.4, 6.4)], petal)
        c.shade(0.6, 1.8, mix(petal, "#7a2a5a", 0.5), 0.55, 0.8)
        c.stroke([(6, 3), (6, 6)], 0.8, mix(petal, "#7a2a5a", 0.35), 0.6, True)
    return c.outline(0.6, "#2f6b35", 0.55)


def clover():
    c = Canvas(12, 10)
    for x, y in ((3.4, 5), (8.4, 4.2), (6, 7)):
        for a in (-90, 30, 150):
            c.ellipse(x + 1.1 * math.cos(math.radians(a)), y + 1.1 * math.sin(math.radians(a)),
                      1.15, 1.15, LEAF)
        c.ellipse(x, y, 0.5, 0.5, LEAF_LIGHT)
    return c.outline(0.5, LEAF_DARK, 0.5)


def leaves(c, lobes):
    """Puffy foliage of trees and bushes, the light comes from the upper left"""
    for x, y, rx, ry in lobes:
        c.ellipse(x, y, rx, ry, LEAF)
    c.shade(0, c.h * 0.17, LEAF_DARK, 0.72, 2.2)
    for x, y, rx, ry in lobes:
        c.ellipse(x - rx * 0.15, y - ry * 0.35, rx * 0.64, ry * 0.46, LEAF_LIGHT, 0.78, True, 1.2)
    for x, y, rx, ry in lobes[:3]:
        c.ellipse(x - rx * 0.32, y - ry * 0.53, rx * 0.26, ry * 0.18, "#d0f08c", 0.8, True, 0.5)
    return c


def bush(flowers):
    c = Canvas(26, 22)
    leaves(c, [(13, 9.6, 8.2, 7.4), (6.6, 13.4, 5.8, 5.8), (19.4, 13.4, 5.8, 5.8),
               (13, 14.6, 7, 5.6)])
    for x, y in ((7, 11.4), (18.6, 10.6), (13.4, 16.4)) if flowers else ():
        for a in range(5):
            c.ellipse(x + 1.35 * math.cos(a * 1.2566), y + 1.35 * math.sin(a * 1.2566), 1.05, 1.05,
                      "#ffd9e8")
        c.ellipse(x, y, 0.85, 0.85, "#ffb93d")
    return c.outline(0.9, LEAF_LINE)


def tree(fruit):
    c = Canvas(52, 62)
    c.ellipse(26, 57, 14, 3.6, SHADOW, 0.4, blur=0.3)
    c.poly(spline([(21.6, 38), (21, 48), (15.6, 56), (22, 55.4), (26, 57.6), (30, 55.4),
                   (36.4, 56), (31, 48), (30.4, 38)]), BARK)
    c.shade(3, 0, BARK_DARK, 0.6, 1)
    c.stroke([(24.6, 46), (24.2, 52)], 1, BARK_DARK, 0.6, True)
    lobes = [(26, 15, 14, 12), (13, 24, 11, 10), (39, 24, 11, 10), (26, 30, 15, 11)]
    crown = leaves(Canvas(52, 62), lobes)
    for (x, y, rx, ry), start, end in ((lobes[3], 205, 335), (lobes[1], 215, 290),
                                       (lobes[2], 250, 325)):
        crown.stroke(arc(x, y + 0.5, rx * 0.84, ry * 0.8, start, end, 14), 1.1, LEAF_DARK, 0.45,
                     True)
    for x, y in ((14, 28), (38, 26), (26, 35)):
        crown.ellipse(x, y + 0.8, 4, 3.8, LEAF_LINE, 0.6, True)
        crown.ellipse(x, y, 3.4, 3.4, fruit)
        crown.ellipse(x + 0.6, y + 1.2, 2.2, 1.7, "#a81f33", 0.5, True, 0.6)
        crown.ellipse(x - 1.1, y - 1.2, 1, 0.9, "#ffffff", 0.9)
        crown.stroke([(x, y - 3), (x + 0.9, y - 4.6)], 0.9, BARK_DARK)
    return c.put(crown.outline(0.9, LEAF_LINE))


def house(roof, door):
    """Home of the snakes"""
    line = "#7a4a2a"
    c = Canvas(62, 58)
    c.ellipse(31, 53.4, 29, 4, SHADOW, 0.4, blur=0.4)
    walls = Canvas(62, 58)
    walls.blob([(9, 26), (10, 52), (31, 53.4), (52, 52), (53, 26), (31, 20)], "#fff1cf")
    walls.shade(4, 1, "#d8b27c", 0.55, 1.4)
    walls.poly([(8, 46.6), (54, 46.6), (54, 56), (8, 56)], "#c98f5b", 0.9, True)
    for x in range(11, 54, 6):
        walls.stroke([(x, 47), (x, 54)], 0.8, "#8f5d35", 0.6, True)
    c.put(walls.outline(0.9, line))
    entry = Canvas(62, 58)
    entry.blob([(24, 52.8), (24, 38), (27, 33.4), (31, 32), (35, 33.4), (38, 38), (38, 52.8)], door)
    entry.shade(2, 0, mix(door, "#5a2410", 0.5), 0.6, 0.8)
    entry.ellipse(31, 38.6, 2.6, 2.6, "#ffe9a8")
    entry.ellipse(35.6, 45, 0.9, 0.9, "#ffd75a")
    c.put(entry.outline(0.9, line))
    for x in (15.5, 46.5):
        window = Canvas(62, 58).poly([(x - 5, 33), (x + 5, 33), (x + 5, 43), (x - 5, 43)], "#ffffff")
        for left, up in ((-3.5, 34.5), (0.5, 34.5), (-3.5, 38.5), (0.5, 38.5)):
            window.poly([(x + left, up), (x + left + 3, up), (x + left + 3, up + 3),
                         (x + left, up + 3)], "#8fd6f2")
        c.put(window.outline(0.8, line))
    chimney = Canvas(62, 58).poly([(41, 4), (48, 4), (48, 20), (41, 20)], "#e8c49a")
    chimney.shade(2, 0, BARK, 0.6, 0.8)
    chimney.poly([(40, 3), (49, 3), (49, 6.4), (40, 6.4)], "#c98f5b")
    c.put(chimney.outline(0.8, line))
    top = Canvas(62, 58)
    top.blob([(3, 27), (8, 20), (16, 10), (24, 5.6), (38, 5.6), (46, 10), (54, 20), (59, 27),
              (52, 29.6), (31, 27.6), (10, 29.6)], roof)
    dark = mix(roof, "#1a2a5a", 0.5)
    for row, y in enumerate((11, 16, 21, 26)):
        for x in range(2 + 4 * (row % 2), 62, 8):
            top.stroke(arc(x, y - 2.4, 4, 3.4, 10, 170, 10), 0.9, dark, 0.6, True)
    top.shade(0, 4, dark, 0.5, 1.6)
    top.ellipse(24, 10, 11, 3, mix(roof, "#ffffff", 0.65), 0.6, True, 1.2)
    return c.put(top.outline(1, mix(roof, "#14203f", 0.7)))


def balloon():
    """Present that floats by"""
    c = Canvas(22, 44)
    c.stroke(spline([(11, 18), (10.4, 24), (11.4, 30)], False), 0.7, "#ffffff")
    ball = Canvas(22, 44)
    ball.blob([(11, 1.6), (17.4, 4.6), (18.6, 10), (15, 15.6), (11, 18), (7, 15.6), (3.4, 10),
               (4.6, 4.6)], "#f2694f")
    ball.shade(2, 3, "#b03040", 0.6, 1.4)
    ball.ellipse(8, 6.4, 2, 2.6, "#ffffff", 0.75, angle=25)
    ball.poly([(11, 17.4), (13, 20), (9, 20)], "#f2694f")
    c.put(ball.outline(0.8, "#7a2430"))
    box = Canvas(22, 44).poly([(4, 30), (18, 30), (18, 41.6), (4, 41.6)], "#fff0a8")
    box.shade(2, 2, "#e0a040", 0.6, 0.9)
    box.poly([(9.6, 30), (12.4, 30), (12.4, 41.6), (9.6, 41.6)], "#4cb4ea")
    box.poly([(4, 34.4), (18, 34.4), (18, 37), (4, 37)], "#4cb4ea")
    c.put(box.outline(0.8, "#8a5a20"))
    bow = Canvas(22, 44).ellipse(8.4, 28.6, 2.6, 1.6, "#4cb4ea", angle=25)
    bow.ellipse(13.6, 28.6, 2.6, 1.6, "#4cb4ea", angle=-25)
    return c.put(bow.outline(0.7, "#1f5a8a"))


def grove():
    """Trees far away, pale because of the air in between"""
    c = Canvas(40, 18)
    for x, y, r in ((9, 9, 6.4), (20, 7.4, 7), (31, 9.6, 6)):
        c.ellipse(x, y, r, r * 0.95, "#86c777")
        c.ellipse(x - r * 0.2, y - r * 0.3, r * 0.55, r * 0.45, "#a9dc8f", inside=True, blur=0.8)
    c.poly([(3, 10), (37, 10), (37, 18), (3, 18)], "#86c777")
    return c.shade(0, 3, "#6cb06a", 0.5, 1.5)


def cloud():
    c = Canvas(58, 24)
    for x, y, rx, ry in ((29, 12, 14, 10), (16, 15, 10, 7), (43, 15, 11, 7), (29, 17, 24, 5)):
        c.ellipse(x, y, rx, ry, "#ffffff")
    return c.shade(0, 5, "#b9def5", 0.9, 1.6)


# things ---------------------------------------------------------------------


def shadow():
    return Canvas(16, 7).ellipse(8, 3.5, 6.2, 2.3, SHADOW, 0.42, blur=0.3)


def leaf(c, x, y, angle, size=1.0):
    c.ellipse(x, y, 2.5 * size, 1.3 * size, "#6cbf47", angle=angle)
    a = math.radians(angle)
    c.stroke([(x - 1.6 * size * math.cos(a), y - 1.6 * size * math.sin(a)),
              (x + 1.6 * size * math.cos(a), y + 1.6 * size * math.sin(a))], 0.5, LEAF_DARK, 0.7)


def fruit(kind):
    c = Canvas(18, 18)
    if kind == "apple":
        c.blob([(9, 6), (12.4, 5), (15, 8), (14, 13), (10.8, 15.6), (9, 15), (7.2, 15.6),
                (4, 13), (3, 8), (5.6, 5)], "#ea4a40")
        c.shade(1.5, 3, "#a81f33", 0.75, 1.3)
        line = "#7d1a2a"
    elif kind == "orange":
        c.ellipse(9, 10, 6, 5.7, "#ff9d2c")
        c.shade(1.5, 3, "#d9600f", 0.7, 1.3)
        for x, y in ((7, 12.6), (10, 13.4), (12.2, 11.2)):
            c.ellipse(x, y, 0.4, 0.4, "#c8560d", 0.8)
        line = "#9c4a0c"
    elif kind == "pear":
        c.blob([(9, 3.6), (11.2, 5.4), (12, 8.4), (14.4, 11.6), (12.6, 15.4), (9, 16),
                (5.4, 15.4), (3.6, 11.6), (6, 8.4), (6.8, 5.4)], "#f4e34f")
        c.shade(1.5, 3, "#c3a424", 0.8, 1.3)
        line = "#7a6512"
    elif kind == "peach":
        c.blob([(9, 5.4), (13, 5.2), (15.2, 9), (13, 13.6), (9, 16), (5, 13.6), (2.8, 9),
                (5, 5.2)], "#ffb99a")
        c.ellipse(12, 11.4, 4.6, 4.6, "#f9708c", 0.8, True, 1.2)
        c.stroke(spline([(9.2, 5.4), (7.6, 9), (8.6, 13)], False), 0.8, "#d9566f", 0.8, True)
        line = "#a83f5a"
    else:
        c.stroke(spline([(6, 11), (7, 6.4), (11, 2.6)], False), 1.1, "#5f8f35")
        c.stroke(spline([(12.6, 11.4), (12.4, 6.6), (11, 2.6)], False), 1.1, "#5f8f35")
        for x, y in ((5.8, 12), (12.6, 12.6)):
            c.ellipse(x, y, 3.5, 3.4, "#e6304f")
            c.ellipse(x + 0.8, y + 1.4, 2.4, 1.8, "#9c1238", 0.6, True, 0.7)
        line = "#74102e"
    c.outline(0.8, line)
    if kind == "cherry":
        c.ellipse(4.6, 10.8, 1, 0.9, "#ffffff", 0.9)
        c.ellipse(11.4, 11.4, 1, 0.9, "#ffffff", 0.9)
        leaf(c, 12.8, 3, 20)
    else:
        c.ellipse(6.2, 8.4 if kind != "pear" else 10.6, 1.5, 1.8, "#ffffff", 0.8, angle=25)
        c.stroke([(9, 5.2 if kind != "pear" else 4), (9.6, 2.6 if kind != "pear" else 1.6)],
                 1.1, BARK_DARK)
        leaf(c, 12, 3.2 if kind != "pear" else 2.4, -18)
    return c


# snakes ---------------------------------------------------------------------


def _eye(c, x, y, mood, side=1):
    if mood == "blink":
        c.stroke(arc(x, y - 0.4, 1.9, 1.7, 25, 155, 8), 1.0, EYE)
    elif mood == "dizzy":
        c.stroke([(x - 1.6, y - 1.6), (x + 1.6, y + 1.6)], 1.0, EYE)
        c.stroke([(x + 1.6, y - 1.6), (x - 1.6, y + 1.6)], 1.0, EYE)
    else:
        c.ellipse(x, y, 1.9, 2.8, EYE)
        c.ellipse(x - 0.6 * side, y - 1.1, 0.85, 0.95, "#ffffff")
        c.ellipse(x + 0.6 * side, y + 1.3, 0.45, 0.45, "#ffffff", 0.7)


def _skull(look, p):
    """Shape of a head without a face"""
    c = Canvas(26, 26)
    if look == "side":
        c.blob([(13, 4), (19, 5.4), (23.4, 10), (24.4, 14.6), (21.4, 19.6), (14, 21.6),
                (6, 20.4), (2.4, 14.4), (4.6, 7.6)], p["base"])
    else:
        c.blob([(13, 4), (19.4, 5.6), (23, 11), (22.8, 16.4), (18.6, 20.8), (13, 22),
                (7.4, 20.8), (3.2, 16.4), (3, 11), (6.6, 5.6)], p["base"])
    c.shade(0, 3.6, p["dark"], 0.55, 1.6)
    return c.ellipse(12 if look == "side" else 13, 8, 6.4, 2.9, p["light"], 0.85, True, 1.0)


def head(look, mood, p):
    """look: down (to the viewer) or side (to the right)"""
    c = _skull(look, p)
    if look == "down":
        c.ellipse(13, 18.6, 6.6, 3.9, mix(p["light"], "#fffaf0", 0.6), 0.9, True, 0.4)
        _eye(c, 8.2, 13, mood)
        _eye(c, 17.8, 13, mood)
        for x in (5.6, 20.4):
            c.ellipse(x, 17.2, 1.9, 1.25, BLUSH, 0.85, True)
        for x in (11.5, 14.5):
            c.ellipse(x, 16.5, 0.5, 0.5, p["line"], 0.8)
        if mood == "eat":
            c.ellipse(13, 19.2, 2.7, 2.1, "#7c2333")
            c.ellipse(13, 20.2, 1.6, 0.9, "#ff8f9f")
        elif mood == "dizzy":
            c.stroke([(11.2, 19.4), (12.2, 18.6), (13.6, 19.6), (14.8, 18.8)], 0.9, p["line"])
        else:
            c.stroke(arc(13, 17.6, 2.2, 1.9, 25, 155, 10), 0.9, p["line"])
    else:
        c.ellipse(19.4, 18.6, 6.2, 3.6, mix(p["light"], "#fffaf0", 0.6), 0.9, True, 0.4)
        _eye(c, 16.8, 12, mood, -1)
        c.ellipse(13, 16.8, 2, 1.3, BLUSH, 0.85, True)
        c.ellipse(22.6, 13.6, 0.5, 0.5, p["line"])
        if mood == "eat":
            c.poly([(25, 13.6), (17.6, 17.4), (22.6, 21.4)], "#7c2333", inside=True)
            c.ellipse(21, 18.6, 1.8, 0.8, "#ff8f9f", inside=True, angle=20)
        else:
            c.stroke(spline([(23.8, 16.4), (21, 18), (18, 17.6)], False), 0.9, p["line"])
    return c.outline(0.9, p["line"])


def back(player):
    """Head that looks away from the viewer, with the pattern of the body"""
    p = PLAYERS[player]
    c = _skull("up", p)
    if player == 0:
        c.stroke(arc(13, 8, 14, 6, 20, 160), 3.6, p["accent"], 1, True)
    elif player == 1:
        for x, y in ((8.5, 13.5), (17.5, 13.5), (13, 17.5)):
            c.ellipse(x, y, 1.6, 1.6, p["accent"], 1, True)
    elif player == 2:
        for y in (12, 16.6):
            c.stroke([(7.5, y + 2.6), (13, y), (18.5, y + 2.6)], 1.9, p["accent"], 1, True)
    else:
        c.poly([(13, 10), (16.2, 14.2), (13, 18.4), (9.8, 14.2)], p["accent"], 1, True)
    for x in (7.8, 18.2):
        c.ellipse(x, 7, 1.8, 1.5, EYE, 1, True)
        c.ellipse(x - 0.6, 6.4, 0.6, 0.5, "#ffffff", 0.9, True)
    return c.outline(0.9, p["line"])


def face(mood, p):
    """Head of a resting snake, larger than on the field"""
    return head("down", mood, p).scaled(1.5)


def crown():
    """For the winner"""
    c = Canvas(20, 14)
    c.poly([(3, 11.6), (2, 4), (6.4, 7.4), (10, 2), (13.6, 7.4), (18, 4), (17, 11.6)], "#ffd23f")
    c.shade(0.6, 2, "#ee9a1c", 0.8, 0.8)
    for x, y in ((2.2, 3.6), (10, 2), (17.8, 3.6)):
        c.ellipse(x, y, 1.2, 1.2, "#ffe98e")
    c.ellipse(10, 9, 1.3, 1.3, "#f2694f")
    return c.outline(0.9, "#85500f")


def petal(color):
    c = Canvas(8, 7)
    c.blob([(1, 3), (3, 1), (6.4, 2), (7, 4), (4, 6), (2, 5.4)], color)
    return c.shade(0.5, 1.2, mix(color, "#8a3a5a", 0.5), 0.6, 0.5)


def coil(player):
    """Body of a resting snake, the head is a separate sprite"""
    p = PLAYERS[player]
    c = Canvas(54, 41).ellipse(26, 36, 23, 3.8, "#2c4a22", 0.35, blur=0.3)
    tail = Canvas(54, 41)
    tail.poly(spline([(38, 30), (44, 31), (48, 27.4), (48.6, 22.6), (46.6, 23), (44.6, 25.6),
                      (40, 24.6)]), p["base"])
    tail.shade(1, 2, p["dark"], 0.6, 1).outline(0.9, p["line"])
    c.put(tail)
    for n, (cx, cy, rx, ry, h) in enumerate(((25, 28, 20.6, 7, 9), (25, 19, 14.6, 5.4, 8))):
        ring = Canvas(54, 41)
        ring.blob([(cx - rx, cy), (cx - rx * 0.72, cy - h * 0.62), (cx, cy - h * 0.8),
                   (cx + rx * 0.72, cy - h * 0.62), (cx + rx, cy), (cx + rx * 0.8, cy + h * 0.66),
                   (cx, cy + h), (cx - rx * 0.8, cy + h * 0.66)], p["base"])
        for i in range(-3, 4):
            a = math.radians(90 + i * (24 if n else 20) + (10 if n else 0))
            x, y = cx + rx * 0.98 * math.cos(a), cy + h * 0.42 * math.sin(a) - 0.6
            lean = -math.cos(a)
            if player == 0:
                if i % 2:
                    ring.stroke([(x + lean * 1.6, y - h), (x, y), (x - lean * 1.6, y + h)], 4,
                                p["accent"], 1, True)
            elif player == 1:
                ring.ellipse(x, y + (1.6 if i % 2 else -1.8), 1.7, 1.6, p["accent"], 1, True)
            elif player == 2:
                ring.stroke([(x - 1.8, y - 5), (x + 1.4, y), (x - 1.8, y + 5)], 2, p["accent"], 1,
                            True)
            else:
                ring.poly([(x, y - 2.8), (x + 2.2, y), (x, y + 2.8), (x - 2.2, y)], p["accent"], 1,
                          True)
        ring.shade(0, 3, p["dark"], 0.7, 1.2)
        ring.ellipse(cx - rx * 0.1, cy - h * 0.45, rx * 0.7, 1.7, "#ffffff", 0.35, True, 0.6)
        c.put(ring.outline(0.9, p["line"]))
    return c


def stump():
    c = Canvas(56, 28)
    c.ellipse(28, 22.4, 27, 5, SHADOW, 0.4, blur=0.3)
    s = Canvas(56, 28)
    s.blob([(5, 9), (5.4, 16), (2.6, 21.6), (11, 22), (17, 24.6), (28, 23.4), (39, 24.6), (45, 22),
            (53.4, 21.6), (50.6, 16), (51, 9), (28, 5)], BARK)
    s.shade(3, 2, BARK_DARK, 0.6, 1.4)
    for x, y in ((12, 17), (22, 19.6), (35, 19.4), (45, 16.6)):
        s.stroke([(x, y - 2.6), (x + 0.4, y + 2.4)], 1, BARK_DARK, 0.55, True)
    s.ellipse(28, 9, 23.4, 7, "#f3d9a4")
    s.stroke(arc(28, 9, 23, 6.6, 0, 360, 60), 1.2, "#c99a5f")
    for r in (0.72, 0.44, 0.18):
        s.stroke(arc(28, 9, 23 * r, 6.6 * r, 0, 360, 48), 0.8, "#d3a86c", 0.8)
    return c.put(s.outline(0.9, "#4d2f1a"))


def tongue(look):
    c = Canvas(8, 8)
    if look == "side":
        c.stroke([(0, 4), (3.6, 4)], 1.2, "#ef4c6b")
        c.stroke([(3.6, 4), (6, 2.6)], 1, "#ef4c6b")
        c.stroke([(3.6, 4), (6, 5.4)], 1, "#ef4c6b")
    else:
        c.stroke([(4, 0), (4, 3.6)], 1.2, "#ef4c6b")
        c.stroke([(4, 3.6), (2.6, 6)], 1, "#ef4c6b")
        c.stroke([(4, 3.6), (5.4, 6)], 1, "#ef4c6b")
    return c


def skin(player):
    """Texture of the body: x across, y along from tail to head"""
    p = PLAYERS[player]
    c = Canvas(16, 16)
    c.poly([(0, 0), (16, 0), (16, 16), (0, 16)], p["base"])
    if player == 0:
        c.poly([(0, 5), (16, 5), (16, 10), (0, 10)], p["accent"])
    elif player == 1:
        for y in (-4, 12):
            c.ellipse(5, y, 1.8, 1.8, p["accent"])
        c.ellipse(11, 4, 1.8, 1.8, p["accent"])
        c.ellipse(5, 12, 1.8, 1.8, p["accent"])
    elif player == 2:
        for y in (-8, 0, 8, 16):
            c.stroke([(1, y + 1), (8, y + 6), (15, y + 1)], 2.4, p["accent"])
    else:
        for y in (0, 8, 16):
            c.poly([(8, y - 3.4), (11, y), (8, y + 3.4), (5, y)], p["accent"])
    # round shape: bright in the middle, dark at both sides
    c.poly([(0, 0), (4.4, 0), (4.4, 16), (0, 16)], p["dark"], 0.55, blur=0.7)
    c.poly([(16, 0), (11.6, 0), (11.6, 16), (16, 16)], p["dark"], 0.55, blur=0.7)
    c.poly([(6.4, -4), (8.6, -4), (8.6, 20), (6.4, 20)], "#ffffff", 0.28, blur=0.6)
    for x in (0, 13.6):
        c.poly([(x, 0), (x + 2.4, 0), (x + 2.4, 16), (x, 16)], p["line"])
    return c


# effects --------------------------------------------------------------------


def puff(age):
    """Cloud of dust that gets larger and thinner, age from 0 to 3"""
    c = Canvas(28, 26)
    spread, size = (3, 6, 8, 9.4)[age], (5.4, 5.2, 3.9, 2.2)[age]
    for i in range(6):
        a = i * math.pi / 3 + 0.4
        c.ellipse(14 + spread * math.cos(a), 13 + spread * 0.85 * math.sin(a), size, size, "#ffffff")
    if age < 2:
        c.ellipse(14, 13, 5, 4.6, "#ffffff")
    c.shade(1, 3, "#cfe0c4", 0.9, 1)
    c.outline(0.7, "#8fb184")
    c.px *= (1, 1, 0.9, 0.7)[age]
    return c


def spark(age):
    """Ring of small stars, age from 0 to 3"""
    c = Canvas(30, 30)
    spread, size = (5, 8.4, 11, 12.4)[age], (2.4, 3.4, 2.8, 1.5)[age]
    for i in range(6):
        a = i * math.pi / 3 + 0.26 + age * 0.12
        x, y = 15 + spread * math.cos(a), 15 + spread * math.sin(a)
        points = []
        for k in range(8):
            r = size if k % 2 == 0 else size * 0.38
            points.append((x + r * math.cos(k * math.pi / 4), y + r * math.sin(k * math.pi / 4)))
        c.poly(points, "#fffbe0" if i % 2 else "#ffe05e")
    return c.outline(0.6, "#e08a1e", 0.9)


# letters --------------------------------------------------------------------


def _sticker(lines, weight, color, angle, w, h):
    """Fat letters with a white and a brown border"""
    c = Canvas(w, h)
    for border, layer, dy in ((7, INK, 2.4), (7, INK, 0), (3.6, "#ffffff", 0)):
        for line, relative in lines:
            c.stroke([(x, y + dy) for x, y in line], weight * relative + border, layer)
    fill = Canvas(w, h)
    for line, relative in lines:
        fill.stroke(line, weight * relative, color)
    fill.shade(0, weight * 0.34, mix(color, "#5a2440", 0.4), 0.65, weight * 0.09)
    for line, relative in lines:
        fill.stroke([(x - weight * 0.13, y - weight * 0.2) for x, y in line],
                    weight * relative * 0.2, "#ffffff", 0.5, True, 0.4)
    return c.put(fill).rotated(angle)


def _placed(text, size, x, y, gap):
    lines = []
    for char in text:
        width, glyph = strokes(char)
        lines += [([(x + px * size, y + py * size) for px, py in line], relative)
                  for line, relative in glyph]
        x += width * size + gap
    return lines


# "Twomagotchi" in Japanese, it starts with the kanji for 2
LOGO = (("二", None, 0), ("マ", "#fcb92e", -3), ("ゴ", "#4cb4ea", 3), ("ッ", "#8fcf4a", -4),
        ("チ", "#b184e2", 4))


def logo(index):
    """Letter of the title, the two strokes of the kanji are snakes"""
    char, color, angle = LOGO[index]
    if color:
        size = 4.6
        return _sticker(_placed(char, size, 30 - strokes(char)[0] * size / 2, 14, 0), 10, color,
                        angle, 60, 68)
    c = Canvas(60, 68)
    for player, tail, x, y in ((1, 47, 21, 19), (0, 11, 45, 47)):
        p = PLAYERS[player]
        snake = Canvas(60, 68).stroke([(tail, y), (x, y)], 9.4, p["base"])
        for i in range(2):
            if player:
                snake.ellipse(tail - 3 - 8 * i, y + 2 - 3 * i, 1.7, 1.7, p["accent"], 1, True)
            else:
                snake.stroke([(tail + 5 + 10 * i, y - 6), (tail + 5 + 10 * i, y + 6)], 4,
                             p["accent"], 1, True)
        snake.shade(0, 3.4, p["dark"], 0.65, 0.9)
        snake.stroke([(tail - 1, y - 2), (x - 1, y - 2)], 2, "#ffffff", 0.5, True, 0.4)
        snake.outline(0.9, p["line"]).put(head("down", "open", p), x - 13, y - 13)
        snake.outline(1.8, "#ffffff").outline(1.7, INK)
        edge = Canvas(60, 68).put(snake, 0, 2.4)
        c.put(edge.poly([(0, 0), (60, 0), (60, 68), (0, 68)], INK, inside=True)).put(snake)
    return c


def count(text):
    """Large characters of the countdown"""
    color = {"3": "#f2694f", "2": "#fcb92e", "1": "#4cb4ea"}.get(text, "#7ccf45")
    size, weight, gap = 4, 9, 11
    w = int(text_width(text, size, gap) + 30)
    return _sticker(_placed(text, size, 15, 12, gap), weight, color, 0, w, 60)
