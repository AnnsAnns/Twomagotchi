"""Small drawing toolkit: smooth shapes at 8x resolution, scaled down to pixels.

All coordinates are given in pixels of the final sprite.
"""

import math

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

S = 8   # supersampling factor


def rgb(color):
    """'#rrggbb' -> array of floats"""
    return np.array([int(color[i:i + 2], 16) / 255 for i in (1, 3, 5)])


def mix(a, b, t):
    """Color between a (t = 0) and b (t = 1)"""
    c = rgb(a) * (1 - t) + rgb(b) * t
    return "#%02x%02x%02x" % tuple(int(round(v * 255)) for v in c)


def spline(points, closed=True, steps=12):
    """Smooth curve through all points (Catmull-Rom)"""
    n = len(points)
    out = []
    for i in range(n if closed else n - 1):
        p = [np.array(points[(i + k) % n] if closed
                      else points[min(max(i + k, 0), n - 1)], float)
             for k in (-1, 0, 1, 2)]
        for t in np.linspace(0, 1, steps, endpoint=False):
            out.append(tuple(0.5 * (2 * p[1] + (p[2] - p[0]) * t
                                    + (2 * p[0] - 5 * p[1] + 4 * p[2] - p[3]) * t ** 2
                                    + (3 * p[1] - p[0] - 3 * p[2] + p[3]) * t ** 3)))
    if not closed:
        out.append(tuple(points[-1]))
    return out


def arc(cx, cy, rx, ry, start, end, steps=24):
    """Points on an ellipse, angles in degrees, clockwise from the right"""
    return [(cx + rx * math.cos(math.radians(a)), cy + ry * math.sin(math.radians(a)))
            for a in np.linspace(start, end, steps + 1)]


class Canvas:
    """RGBA image with premultiplied alpha"""

    def __init__(self, w, h):
        self.w, self.h = w, h
        self.px = np.zeros((h * S, w * S, 4))

    # masks -----------------------------------------------------------------
    # A mask is a tuple of the covered part of the canvas and its opacity. It is
    # limited to the bounding box to keep small shapes on large canvases fast.

    def _mask(self, points, pad, draw, blur=0):
        pad = int((pad + 3 * blur + 1) * S)
        pts = np.array(points, float) * S
        x0, y0 = np.maximum(pts.min(axis=0).astype(int) - pad, 0)
        x1, y1 = np.minimum(pts.max(axis=0).astype(int) + pad, (self.w * S, self.h * S))
        if x1 <= x0 or y1 <= y0:
            return (slice(0, 0), slice(0, 0)), np.zeros((0, 0))
        img = Image.new("L", (int(x1 - x0), int(y1 - y0)))
        draw(ImageDraw.Draw(img), [tuple(p) for p in pts - (x0, y0)])
        if blur:
            img = img.filter(ImageFilter.GaussianBlur(blur * S))
        return (slice(y0, y1), slice(x0, x1)), np.asarray(img) / 255

    def m_poly(self, points, blur=0):
        return self._mask(points, 0, lambda d, pts: d.polygon(pts, fill=255), blur)

    def m_ellipse(self, cx, cy, rx, ry, blur=0, angle=0):
        c, s = math.cos(math.radians(angle)), math.sin(math.radians(angle))
        return self.m_poly([(cx + x * c - y * s, cy + x * s + y * c)
                            for x, y in arc(0, 0, rx, ry, 0, 360, 72)], blur)

    def m_stroke(self, points, width, blur=0):
        r = width * S / 2

        def draw(d, pts):
            for a, b in zip(pts, pts[1:]):
                n = np.array([a[1] - b[1], b[0] - a[0]], float)
                n *= r / (np.hypot(*n) or 1)
                d.polygon([tuple(a + n), tuple(b + n), tuple(b - n), tuple(a - n)], fill=255)
            for x, y in pts:
                d.ellipse((x - r, y - r, x + r, y + r), fill=255)
        return self._mask(points, width / 2, draw, blur)

    # painting --------------------------------------------------------------

    def paint(self, mask, color, opacity=1.0, inside=False):
        """Paint a mask; inside=True keeps the current silhouette"""
        where, a = mask
        a = (a * opacity)[..., None]
        px = self.px[where]
        if inside:
            px[..., :3] += (rgb(color) * px[..., 3:] - px[..., :3]) * a
        else:
            px *= 1 - a
            px[..., :3] += rgb(color) * a
            px[..., 3:] += a
        return self

    def ellipse(self, cx, cy, rx, ry, color, opacity=1.0, inside=False, blur=0, angle=0):
        return self.paint(self.m_ellipse(cx, cy, rx, ry, blur, angle), color, opacity, inside)

    def poly(self, points, color, opacity=1.0, inside=False, blur=0):
        return self.paint(self.m_poly(points, blur), color, opacity, inside)

    def blob(self, points, color, opacity=1.0, inside=False, blur=0):
        return self.poly(spline(points), color, opacity, inside, blur)

    def stroke(self, points, width, color, opacity=1.0, inside=False, blur=0):
        return self.paint(self.m_stroke(points, width, blur), color, opacity, inside)

    def put(self, other, x=0, y=0, opacity=1.0):
        """Draw another canvas on top, x and y may be fractions"""
        dx, dy = int(round(x * S)), int(round(y * S))
        src = np.zeros_like(self.px)
        h, w = self.px.shape[:2]
        oh, ow = other.px.shape[:2]
        x0, y0, x1, y1 = max(dx, 0), max(dy, 0), min(dx + ow, w), min(dy + oh, h)
        src[y0:y1, x0:x1] = other.px[y0 - dy:y1 - dy, x0 - dx:x1 - dx] * opacity
        self.px = src + self.px * (1 - src[..., 3:])
        return self

    # effects on the silhouette ---------------------------------------------

    def grown(self, width):
        """Alpha of the silhouette, extended by width in all directions"""
        a = self.px[..., 3]
        out = a.copy()
        for ring in (1, 0.5):
            for i in range(24):
                dx = int(round(math.cos(i * math.pi / 12) * width * ring * S))
                dy = int(round(math.sin(i * math.pi / 12) * width * ring * S))
                out = np.maximum(out, np.roll(np.roll(a, dx, 1), dy, 0))
        return out

    def outline(self, width, color, opacity=1.0):
        """Put a line around the silhouette"""
        a = self.grown(width) * opacity
        under = np.concatenate([a[..., None] * rgb(color), a[..., None]], axis=2)
        self.px = self.px + under * (1 - self.px[..., 3:])
        return self

    def shade(self, dx, dy, color, opacity, blur=1.0):
        """Darken the side that points to (dx, dy), as if it were round"""
        a = Image.fromarray((self.px[..., 3] * 255).astype("uint8"))
        a = np.asarray(a.filter(ImageFilter.GaussianBlur(blur * S))) / 255
        dx, dy = int(dx * S), int(dy * S)
        # nothing comes back in from the other side of the canvas
        a = np.pad(a, ((0, dy), (0, dx)))[dy:, dx:]
        return self.paint((slice(None), 1 - a), color, opacity, inside=True)

    def scaled(self, zoom):
        """The same picture with a different number of pixels"""
        out = Canvas(round(self.w * zoom), round(self.h * zoom))
        for i in range(4):
            channel = Image.fromarray(self.px[..., i].astype("float32"))
            out.px[..., i] = np.asarray(channel.resize((out.w * S, out.h * S), Image.BILINEAR))
        return out

    def rotated(self, angle):
        img = Image.fromarray((self.px * 255).round().astype("uint8"), "RGBA")
        out = Canvas(self.w, self.h)
        out.px = np.asarray(img.rotate(angle, Image.BICUBIC)) / 255
        return out

    # result ----------------------------------------------------------------

    def pixels(self):
        """Final RGBA pixels, not premultiplied, values from 0 to 1"""
        px = self.px.reshape(self.h, S, self.w, S, 4).mean(axis=(1, 3))
        alpha = np.maximum(px[..., 3:], 1e-6)
        return np.concatenate([np.clip(px[..., :3] / alpha, 0, 1), px[..., 3:]], axis=2)
