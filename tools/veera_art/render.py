import math
import numpy as np
from PIL import Image, ImageDraw
from pal import PAL, IDX, OUT, WHITE

S = 4  # supersampling factor

def ang(a):  # angle in degrees from straight down, positive toward +x -> unit vector
    r = math.radians(a)
    return (math.sin(r), math.cos(r))

def add(p, v, k=1.0):
    return (p[0] + v[0] * k, p[1] + v[1] * k)

class Cell:
    def __init__(s, w, h, ax, ay):
        s.w, s.h, s.ax, s.ay = w, h, ax, ay
        s.im = Image.new('L', (w * S, h * S), 0)
        s.d = ImageDraw.Draw(s.im)
        s.trail = Image.new('L', (w * S, h * S), 0)
        s.td = ImageDraw.Draw(s.trail)
    def P(s, p):
        return ((s.ax + p[0]) * S, (s.ay + p[1]) * S)
    def circle(s, p, r, c):
        x, y = s.P(p)
        s.d.ellipse([x - r * S, y - r * S, x + r * S, y + r * S], fill=c)
    def ellipse(s, p, rx, ry, c):
        x, y = s.P(p)
        s.d.ellipse([x - rx * S, y - ry * S, x + rx * S, y + ry * S], fill=c)
    def poly(s, pts, c):
        s.d.polygon([s.P(p) for p in pts], fill=c)
    def line(s, a, b, w, c):
        s.d.line([s.P(a), s.P(b)], fill=c, width=max(1, int(w * S)))
    def cap(s, a, b, ra, rb, c):
        dx, dy = b[0] - a[0], b[1] - a[1]
        L = math.hypot(dx, dy) or 1
        nx, ny = -dy / L, dx / L
        s.poly([(a[0] + nx * ra, a[1] + ny * ra), (b[0] + nx * rb, b[1] + ny * rb),
                (b[0] - nx * rb, b[1] - ny * rb), (a[0] - nx * ra, a[1] - ny * ra)], c)
        s.circle(a, ra, c); s.circle(b, rb, c)
    # shaded variants: light comes from the upper left
    def scap(s, a, b, ra, rb, ramp, hi=True):
        s.cap(a, b, ra, rb, ramp[0])
        o = (-0.35, -0.4)
        s.cap(add(a, o, ra * .6), add(b, o, rb * .6), ra * .82, rb * .82, ramp[1])
        if hi and len(ramp) > 2:
            s.cap(add(a, o, ra * 1.1), add(b, o, rb * 1.1), ra * .38, rb * .38, ramp[2])
    def scircle(s, p, r, ramp, hi=True):
        s.circle(p, r, ramp[0])
        s.circle(add(p, (-1, -1), r * .22), r * .82, ramp[1])
        if hi and len(ramp) > 2:
            s.circle(add(p, (-1, -1), r * .42), r * .4, ramp[2])
    def sellipse(s, p, rx, ry, ramp, hi=True):
        s.ellipse(p, rx, ry, ramp[0])
        s.ellipse(add(p, (-1, -1), 0.22), rx * .82, ry * .82, ramp[1])
        if hi and len(ramp) > 2:
            s.ellipse(add(p, (-1, -1), 0.42), rx * .4, ry * .4, ramp[2])
    def spoly(s, pts, ramp, shift=(0.9, 0.9)):
        """polygon with a shadow edge: dark base, lighter body shifted up-left."""
        s.poly(pts, ramp[0])
        s.poly([(x - shift[0] * .5, y - shift[1] * .5) for x, y in pts], ramp[1])
    def rotate(s, deg, about=(0, 0)):
        cx, cy = s.P(about)
        s.im = s.im.rotate(deg, resample=Image.NEAREST, center=(cx, cy))
        s.d = ImageDraw.Draw(s.im)

    def finish(s, outline=True, crop=True):
        a = np.array(s.im)
        h, w = s.h, s.w
        blk = a.reshape(h, S, w, S).transpose(0, 2, 1, 3).reshape(h, w, S * S)
        out = np.zeros((h, w), np.uint8)
        for y in range(h):
            for x in range(w):
                v = blk[y, x]
                solid = v[v != 0]
                if len(solid) * 2 >= S * S * 0.5 or len(solid) >= 7:
                    out[y, x] = np.bincount(solid).argmax()
        if outline:
            opq = out != 0
            pad = np.pad(opq, 1)
            nb = pad[:-2, 1:-1] | pad[2:, 1:-1] | pad[1:-1, :-2] | pad[1:-1, 2:]
            out[(~opq) & nb] = OUT
        # slash trail drawn on top, no outline
        t = np.array(s.trail).reshape(h, S, w, S).transpose(0, 2, 1, 3).reshape(h, w, S * S)
        tm = (t != 0).sum(axis=2) >= 6
        out[tm & (out == 0)] = WHITE
        return Sprite(out, s.ax, s.ay, crop)

class Sprite:
    def __init__(s, data, ax, ay, crop=True):
        if not crop:
            s.data, s.ox, s.oy = data, ax, ay
            return
        ys, xs = np.nonzero(data)
        if len(xs) == 0:
            s.data, s.ox, s.oy = np.zeros((1, 1), np.uint8), 0, 0
            return
        x0, x1, y0, y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
        s.data = data[y0:y1, x0:x1].copy()
        s.ox, s.oy = ax - x0, ay - y0     # anchor position inside the cropped sprite
    @property
    def w(s): return s.data.shape[1]
    @property
    def h(s): return s.data.shape[0]

def to_image(sp, scale=1):
    im = Image.new('RGBA', (sp.w, sp.h), (0, 0, 0, 0))
    px = im.load()
    for y in range(sp.h):
        for x in range(sp.w):
            v = sp.data[y, x]
            if v: px[x, y] = PAL[v] + (255,)
    return im.resize((sp.w * scale, sp.h * scale), Image.NEAREST) if scale != 1 else im
