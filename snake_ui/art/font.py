"""Rounded font, defined by the center lines of its strokes.

A glyph is "width | stroke | stroke ...". Capital letters reach from y = 0 to the
baseline at y = 8, small letters start at y = 2, descenders end at y = 11.

A stroke is a list of points "x,y". Corners are rounded, "!" keeps them sharp.
"r1.5" sets the corner radius, "z" closes the stroke, "w0.6" makes it thinner. A
single point is a dot.
"e cx cy rx ry start end" is a part of an ellipse, clockwise from the right.
"""

import numpy as np

from canvas import arc

BASELINE = 8

GLYPHS = {
    "A": "6 | 0,8 3,0 6,8 r0.8 | 1.2,5.3 4.8,5.3",
    "B": "5 | 0,4 0,0! 4.6,0 4.6,3.9 0,3.9! | 0,3.9! 5,3.9 5,8 0,8! 0,3.9",
    "C": "5.4 | e 3 4 3 4 -42 -318",
    "D": "5.5 | 0,0! 5.5,0 5.5,8 0,8! 0,0 r3.6",
    "E": "4.4 | 4.4,0 0,0 0,8 4.4,8 r1 | 0,3.9 3.8,3.9",
    "F": "4.2 | 4.2,0 0,0 0,8 r1 | 0,4 3.6,4",
    "G": "6 | e 3 4 3 4 -42 -350 | 3.6,4.4 6,4.4 6,7.6 r0.6",
    "H": "5.5 | 0,0 0,8 | 5.5,0 5.5,8 | 0,3.9 5.5,3.9",
    "I": "0 | 0,0 0,8",
    "J": "3.8 | 3.8,0 3.8,8 0,8 0,6.6",
    "K": "5 | 0,0 0,8 | 4.8,0 0,4.8 | 1.8,3.4 5,8",
    "L": "4.2 | 0,0 0,8 4.2,8 r1",
    "M": "7 | 0,8 0,0 3.5,5 7,0 7,8 r0.5",
    "N": "5.6 | 0,8 0,0 5.6,8 5.6,0 r0.5",
    "O": "6.2 | e 3.1 4 3.1 4 0 360",
    "P": "5 | 0,8 0,0! 5,0 5,4.6 0,4.6",
    "Q": "6.2 | e 3.1 4 3.1 4 0 360 | 4,6 6.2,8.4",
    "R": "5.2 | 0,8 0,0! 5,0 5,4.5 0,4.5 | 2.6,4.5 5.2,8",
    "S": "5 | 4.7,0.6 4.3,0 0,0 0,3.9 5,3.9 5,8 0.5,8 0,7.4 r2",
    "T": "6 | 0,0 6,0 | 3,0 3,8",
    "U": "5.5 | 0,0 0,8 5.5,8 5.5,0 r2.8",
    "V": "6 | 0,0 3,8 6,0 r0.8",
    "W": "8.6 | 0,0 2.1,8 4.3,1.4 6.5,8 8.6,0 r0.6",
    "X": "5.4 | 0,0 5.4,8 | 5.4,0 0,8",
    "Y": "6 | 0,0 3,4.4 6,0 r0.4 | 3,4.4 3,8",
    "Z": "5.2 | 0,0 5.2,0 0,8 5.2,8 r0.6",
    "a": "4.6 | 4.6,2 4.6,8 | 4.6,2 0,2 0,8 4.6,8 z r2.3",
    "b": "4.6 | 0,0 0,8 | 0,2 4.6,2 4.6,8 0,8 z r2.3",
    "c": "4 | e 2.4 5 2.4 3 -48 -312",
    "d": "4.6 | 4.6,0 4.6,8 | 4.6,2 0,2 0,8 4.6,8 z r2.3",
    "e": "4.8 | 0,5 4.8,5! 4.8,2 0,2 0,8 4,8 4.4,7.4 r2.4",
    "f": "3 | 3.4,0 1.2,0 1.2,8 r1.8 | 0,2.6 3,2.6",
    "g": "4.6 | 4.6,2 0,2 0,8 4.6,8 z r2.3 | 4.6,2 4.6,11 0.4,11",
    "h": "4.5 | 0,0 0,8 | 0,5 0,2 4.5,2 4.5,8",
    "i": "0 | 0,2 0,8 | 0,-1",
    "j": "1.4 | 1.4,2 1.4,11 0,11 r1.4 | 1.4,-1",
    "k": "4.2 | 0,0 0,8 | 4,2.2 0,6 | 1.6,4.8 4.2,8",
    "l": "1.3 | 0,0 0,8 1.3,8 r1.3",
    "m": "7 | 0,2 0,8 | 0,5 0,2 3.5,2 3.5,8 r1.8 | 3.5,5 3.5,2 7,2 7,8 r1.8",
    "n": "4.5 | 0,2 0,8 | 0,5 0,2 4.5,2 4.5,8",
    "o": "4.8 | e 2.4 5 2.4 3 0 360",
    "p": "4.6 | 0,2 0,11 | 0,2 4.6,2 4.6,8 0,8 z r2.3",
    "q": "4.6 | 4.6,2 4.6,11 | 4.6,2 0,2 0,8 4.6,8 z r2.3",
    "r": "2.6 | 0,2 0,8 | 0,5 0,2 2.8,2 r2",
    "s": "4 | 3.7,2 0,2 0,5 4,5 4,8 0.2,8 r1.4",
    "t": "3.2 | 1.2,0 1.2,8 3.2,8 r1.8 | 0,2 3,2",
    "u": "4.5 | 4.5,2 4.5,8 | 0,2 0,8 4.5,8 4.5,6",
    "v": "4.6 | 0,2 2.3,8 4.6,2 r0.6",
    "w": "7 | 0,2 1.8,8 3.5,3 5.2,8 7,2 r0.5",
    "x": "4.4 | 0,2 4.4,8 | 4.4,2 0,8",
    "y": "4.5 | 0,2 0,8 4.5,8 4.5,6 | 4.5,2 4.5,11 0.4,11",
    "z": "4.2 | 0,2 4.2,2 0,8 4.2,8 r0.5",
    "0": "5 | e 2.5 4 2.5 4 0 360",
    "1": "5 | 0.8,1.6 2.8,0 2.8,8 r0.4 | 1,8 4.6,8",
    "2": "5 | 0,1.8 0,0 5,0 5,3.8 0,8 5,8 r2.4",
    "3": "5 | 0.2,0.6 0.8,0 4.8,0 4.8,3.8 2,3.8 r2 | 2,3.8 5,3.8 5,8 0.6,8 0,7.4 r2.1",
    "4": "5.4 | 4,8 4,0 0,5.6 5.4,5.6 r0.6",
    "5": "5 | 4.4,0 0.5,0 0.3,3.6 r0.5 | 0.3,3.6 5,3.4 5,8 0.6,8 0,7.4 r2.3",
    "6": "5 | 4.2,0 0,0 0,5.6 r3.6 | 0,3.6 5,3.6 5,8 0,8 z r2.2",
    "7": "5 | 0,0 5,0 2,8 r0.6",
    "8": "5 | 0.3,0 4.7,0 4.7,3.8 0.3,3.8 z r1.9 | 0,3.8 5,3.8 5,8 0,8 z r2.1",
    "9": "5 | 0.8,8 5,8 5,2.4 r3.6 | 0,0 5,0 5,4.4 0,4.4 z r2.2",
    ".": "0.2 | 0.1,7.9",
    ",": "0.8 | 0.7,7.8 0,10",
    ":": "0.2 | 0.1,3.8 | 0.1,7.9",
    ";": "0.8 | 0.7,3.8 | 0.7,7.8 0,10",
    "!": "0.2 | 0.1,0 0.1,4.8 | 0.1,7.9",
    "?": "4.4 | 0,1.6 0,0 4.4,0 4.4,3.8 2.2,3.8 2.2,5.2 r2 | 2.2,7.9",
    "'": "0.2 | 0.1,0 0.1,1.8",
    '"': "2.6 | 0,0 0,1.8 | 2.6,0 2.6,1.8",
    "-": "3 | 0,5.2 3,5.2",
    "+": "4.4 | 0,5 4.4,5 | 2.2,2.8 2.2,7.2",
    "=": "4.4 | 0,3.8 4.4,3.8 | 0,6.6 4.4,6.6",
    "/": "3.6 | 0,8.6 3.6,-0.6",
    "(": "1.8 | e 3 4 3 5.4 235 125",
    ")": "1.8 | e -1.2 4 3 5.4 -55 55",
    "<": "3.2 | 3.2,2.6 0,5.4 3.2,8.2 r0.4",
    ">": "3.2 | 0,2.6 3.2,5.4 0,8.2 r0.4",
    "_": "5 | 0,9.4 5,9.4",
    "*": "3 | 1.5,0 1.5,3.4 | 0,0.8 3,2.6 | 3,0.8 0,2.6",
    " ": "1 |",
    "Ä": "6 | 0,8 3,1.6 6,8 r0.8 | 1.2,5.8 4.8,5.8 | 1,-1 | 5,-1",
    "Ö": "6.2 | e 3.1 4.9 3.1 3.1 0 360 | 1.6,-1 | 4.6,-1",
    "Ü": "5.5 | 0,1.6 0,8 5.5,8 5.5,1.6 r2.8 | 1.3,-1 | 4.2,-1",
    "ß": "4.6 | 0,8 0,0 4.2,0 4.2,3.6 2.4,3.6 r2 | 2.4,3.6 4.8,3.6 4.8,8 2.2,8 r2",
    "ä": "4.6 | 4.6,2 4.6,8 | 4.6,2 0,2 0,8 4.6,8 z r2.3 | 0.9,-1 | 3.7,-1",
    "ö": "4.8 | e 2.4 5 2.4 3 0 360 | 1,-1 | 3.8,-1",
    "ü": "4.5 | 4.5,2 4.5,8 | 0,2 0,8 4.5,8 4.5,6 | 0.8,-1 | 3.7,-1",
    # only for the logo
    "マ": "7 | 0,0.6 7,0.6 3.2,5 r0.9 | 1.8,3.7 4.9,8",
    "ゴ": "7.4 | 0,1 6,1 6,7.6 r0.8 | 0,7.6 6.4,7.6 | 6.6,-0.4 7.2,0.8 w0.6 | 8.5,-1 9.1,0.2 w0.6",
    "ッ": "5.4 | 0,3.6 0.9,5.2 w0.84 | 2.3,3 3.1,4.6 w0.84 | 5.4,3.2 4.9,6 1.9,8.2 r3 w0.84",
    "チ": "7 | 5.9,0 1.4,1.2 | 0,3.9 7,3.9 | 3.9,1 3.9,5.2 1.5,8.2 r3.2",
}


def _rounded(points, radius, closed):
    n = len(points)
    out = []
    for i, (x, y, sharp) in enumerate(points):
        p = np.array([x, y])
        if not closed and i in (0, n - 1):
            out.append(tuple(p))
            continue
        a, b = (np.array(points[(i + k) % n][:2]) for k in (-1, 1))
        # a line may be shared by two corners
        half_a = 1 if not closed and i == 1 else 0.5
        half_b = 1 if not closed and i == n - 2 else 0.5
        la, lb = np.hypot(*(a - p)), np.hypot(*(b - p))
        r = 0 if sharp else min(radius, la * half_a, lb * half_b)
        if r == 0:
            out.append(tuple(p))
            continue
        a, b = p + (a - p) / la * r, p + (b - p) / lb * r
        # conic section with a weight between circle and corner
        for t in np.linspace(0, 1, 9):
            w = 0.78
            k = (1 - t) ** 2 + 2 * w * t * (1 - t) + t ** 2
            out.append(tuple(((1 - t) ** 2 * a + 2 * w * t * (1 - t) * p + t ** 2 * b) / k))
    if closed:
        out.append(out[0])
    return out


def strokes(char):
    """(width, list of polylines with their relative weight) of a character"""
    width, *parts = [part.strip() for part in GLYPHS[char].split("|")]
    lines = []
    for part in filter(None, parts):
        if part.startswith("e"):
            lines.append((arc(*(float(v) for v in part.split()[1:])), 1))
            continue
        points, radius, weight, closed = [], 2.4, 1, False
        for token in part.split():
            if token == "z":
                closed = True
            elif token[0] == "r":
                radius = float(token[1:])
            elif token[0] == "w":
                weight = float(token[1:])
            else:
                x, y = token.rstrip("!").split(",")
                points.append((float(x), float(y), token.endswith("!")))
        lines.append((_rounded(points, radius, closed), weight))
    return float(width), lines


def draw_text(canvas, text, x, y, color, size=1.0, weight=2.0, gap=3.0, opacity=1.0, inside=False):
    """Draw with the top of the capital letters' center line at y, return the end"""
    for char in text:
        width, lines = strokes(char)
        for line, relative in lines:
            canvas.stroke([(x + px * size, y + py * size) for px, py in line],
                          weight * relative, color, opacity, inside)
        x += width * size + gap
    return x - gap


def text_width(text, size=1.0, gap=3.0):
    return sum(strokes(c)[0] * size + gap for c in text) - gap
