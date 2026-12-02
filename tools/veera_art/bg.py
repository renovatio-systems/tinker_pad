import math, random
import numpy as np
from render import Cell, ang, add, Sprite
from pal import IDX, PAL

W = 480
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
GROUND = 250

def sky_tile(ramp, h=GROUND):
    """4px wide, ordered-dither vertical gradient"""
    a = np.zeros((h, 4), np.uint8)
    n = len(ramp) - 1
    for y in range(h):
        t = y / (h - 1) * n * 0.999
        i = int(t); f = t - i
        for x in range(4):
            a[y, x] = ramp[i + 1] if BAYER[y % 4][x] / 16 < f else ramp[i]
    return a

def noise_ridge(seed, comps, base, amp):
    r = random.Random(seed)
    ph = [r.uniform(0, 6.28) for _ in comps]
    ys = []
    for x in range(W):
        v = sum(a * math.sin(2 * math.pi * k * x / W + p) for (k, a), p in zip(comps, ph))
        ys.append(base - v * amp)
    return ys

def far_layer(ramp, comps, seed, h=120, base=70, amp=1.0, bump=0, glow=None):
    a = np.zeros((h, W), np.uint8)
    ridge = noise_ridge(seed, comps, base, amp)
    r = random.Random(seed + 1)
    bumps = [r.uniform(0, 6.28) for _ in range(3)]
    for x in range(W):
        top = ridge[x] + (bump * (math.sin(2 * math.pi * 29 * x / W + bumps[0]) + math.sin(2 * math.pi * 47 * x / W + bumps[1])) if bump else 0)
        slope = ridge[(x - 3) % W] - ridge[(x + 3) % W]   # >0: rising to the right (left face lit)
        for y in range(int(top), h):
            d = y - top
            if d < 1.5: c = ramp[3]
            elif slope > 0.4 and d < 5 + slope * 2: c = ramp[2]
            elif d < 8 and BAYER[y % 4][x % 4] < 7: c = ramp[2] if slope > 0 else ramp[1]
            else:
                c = ramp[1] if (y - top) < (h - top) * 0.55 or BAYER[y % 4][x % 4] > (y - top) * 16 / (h - top) - 8 else ramp[0]
            a[y, x] = c
    return a

def mid_cell(h):
    return Cell(W, h, 0, h)

def wrap(draw, xs, h_unused=None):
    for x in xs:
        for off in (-W, 0, W):
            draw(x + off)

# ---------------------------------------------------------------- level objects
def tree(c, x, s=1.0, seed=0):
    r = random.Random(seed)
    L, Wd, ST_ = IDX['leaf'], IDX['wood'], IDX['stone']
    h = 150 * s
    # trunk with root flare
    c.poly([(x - 10 * s, 0), (x - 5 * s, -h * .55), (x - 4 * s, -h), (x + 4 * s, -h), (x + 6 * s, -h * .55), (x + 12 * s, 0)], Wd[0])
    c.poly([(x - 8 * s, 0), (x - 4 * s, -h * .55), (x - 3 * s, -h), (x + 1 * s, -h), (x + 2 * s, -h * .55), (x + 5 * s, 0)], Wd[1])
    for i in range(5):
        yy = -h * (0.1 + i * 0.17)
        c.line((x - 3 * s, yy), (x + 1 * s, yy - 4 * s), 0.9, Wd[0])
        c.line((x - 4 * s, yy - 2 * s), (x - 3.4 * s, yy - 6 * s), 0.7, Wd[2])
    # canopy clusters
    for i in range(9):
        cx = x + r.uniform(-34, 34) * s; cy = -h - r.uniform(-14, 22) * s; rr = r.uniform(14, 22) * s
        c.scircle((cx, cy), rr, L)
    for i in range(8):
        cx = x + r.uniform(-30, 30) * s; cy = -h - r.uniform(-4, 20) * s
        c.circle((cx - 2, cy - 4), 4 * s, L[3]) if i % 2 else c.circle((cx, cy), 5 * s, L[2])
    # hanging vines
    for i in range(5):
        vx = x + r.uniform(-28, 28) * s; vy = -h + 10 * s
        c.line((vx, vy), (vx + r.uniform(-2, 2), vy + r.uniform(20, 44) * s), 1.0, L[0])
        c.circle((vx, vy + 30 * s), 1.2, L[2])

def pillar(c, x, hgt=70, broken=True):
    S_ = IDX['stone']; L = IDX['leaf']
    c.poly([(x - 9, 0), (x + 9, 0), (x + 7, -10), (x - 7, -10)], S_[0]); c.poly([(x - 8, 0), (x + 5, 0), (x + 5, -9), (x - 6, -9)], S_[1])
    top = -hgt
    c.poly([(x - 6, -10), (x + 6, -10), (x + 5.5, top), (x - 5.5, top + (6 if broken else 0))], S_[0])
    c.poly([(x - 5, -10), (x + 2, -10), (x + 2, top), (x - 5, top + (6 if broken else 0))], S_[1])
    c.line((x - 3, -12), (x - 3, top + 8), 0.8, S_[2])
    for i in range(3): c.line((x - 5.5, -hgt * (.2 + i * .25)), (x + 5.5, -hgt * (.2 + i * .25) + 1), 0.8, S_[0])
    if broken: c.poly([(x - 6, top + 6), (x - 1, top + 2), (x + 2, top + 8), (x + 5.5, top)], 0)
    for i in range(4): c.circle((x - 5 + i * 3, top + 8 + i % 2 * 5), 2.6, L[1]); c.circle((x - 5 + i * 3 - .6, top + 7 + i % 2 * 5), 1.2, L[2])

def bush(c, x, s=1.0, seed=0):
    r = random.Random(seed); L = IDX['leaf']
    for i in range(6):
        a = -80 + i * 32 + r.uniform(-8, 8); d = ang(a + 180)
        c.poly([(x, 0), add((x, 0), d, 12 * s + r.uniform(0, 8)), add((x, 0), ang(a + 180 + 14), 7 * s)], L[1 + i % 2])

def gopuram(c, x, s=1.0):
    S_, SA, GO = IDX['stone'], IDX['sand'], IDX['gold']
    w = 64 * s; y = 0
    for t in range(6):
        tw = w * (1 - t * .14); th = 22 * s
        c.poly([(x - tw / 2, y), (x + tw / 2, y), (x + tw / 2 - 2, y - th), (x - tw / 2 + 2, y - th)], SA[0])
        c.poly([(x - tw / 2 + 1, y), (x + tw * .1, y), (x + tw * .1, y - th), (x - tw / 2 + 3, y - th)], SA[1])
        c.line((x - tw / 2, y - th), (x + tw / 2, y - th), 2.0, SA[3]); c.line((x - tw / 2 + 2, y - th + 2), (x + tw / 2 - 2, y - th + 2), 0.8, SA[0])
        for k in range(-1, 2):
            c.poly([(x + k * tw * .26 - 2.4, y - 3), (x + k * tw * .26 + 2.4, y - 3), (x + k * tw * .26 + 2.4, y - th + 7), (x + k * tw * .26, y - th + 4.4), (x + k * tw * .26 - 2.4, y - th + 7)], S_[0])
        y -= th
    c.poly([(x - 6, y), (x + 6, y), (x, y - 14)], GO[1]); c.poly([(x - 5, y), (x + 1, y), (x, y - 12)], GO[2])
    c.line((x, y - 14), (x, y - 24), 1.2, GO[2]); c.circle((x, y - 26), 2.6, GO[3])

def arcade(c, x0, n=4, w=40, h=70):
    SA, S_ = IDX['sand'], IDX['stone']
    for i in range(n):
        x = x0 + i * w
        c.poly([(x, 0), (x + 10, 0), (x + 10, -h), (x, -h)], SA[0]); c.poly([(x + 1, 0), (x + 7, 0), (x + 7, -h), (x + 1, -h)], SA[1])
        c.poly([(x, -h), (x + w, -h), (x + w, -h - 14), (x, -h - 14)], SA[1]); c.line((x, -h - 12), (x + w, -h - 12), 1.4, SA[2])
        c.poly([(x + 10, -h), (x + w, -h), (x + w - 2, -h + 8), (x + 22, -h + 22), (x + 10 + 4, -h + 8)], S_[0]) if False else None
        pts = [(x + 10 + (w - 10) * t / 12, -h + 4 + math.sin(math.pi * t / 12) * -0 - 22 * (1 - abs(t - 6) / 6) ** .5 * 0) for t in range(13)]
        c.poly([(x + 10, -h), (x + w, -h), (x + w, -h + 30), (x + w - 4, -h + 24), (x + (10 + w) / 2, -h + 20 + 14), (x + 14, -h + 24), (x + 10, -h + 30)], 0) if False else None

def stalactite(c, x, ln, wd, ramp):
    c.poly([(x - wd, 0), (x + wd, 0), (x + wd * .3, ln * .7), (x, ln)], ramp[0])
    c.poly([(x - wd + 1, 0), (x + wd * .3, 0), (x + 0.1, ln * .72), (x - .5, ln - 1)], ramp[1])
    c.line((x - wd * .5, 2), (x - 0.6, ln * .6), 0.8, ramp[2])

def crystal(c, x, s=1.0, seed=0):
    r = random.Random(seed); C = IDX['crys']
    for i in range(5):
        a = -30 + i * 15 + r.uniform(-4, 4); ln = r.uniform(16, 34) * s; wd = r.uniform(3.2, 5) * s
        d = ang(180 + a); n = (-d[1], d[0]); b0 = (x + (i - 2) * 3.4 * s, 0)
        tip = add(b0, d, ln); m = add(b0, d, ln * .72)
        c.poly([add(b0, n, wd), add(m, n, wd), tip, add(m, n, -wd), add(b0, n, -wd)], C[0])
        c.poly([add(b0, n, wd * .8), add(m, n, wd * .7), add(tip, n, .4), add(tip, d, -4), add(b0, n, -wd * .1)], C[1] if i % 2 else C[2])
        c.line(add(b0, n, wd * .4), add(m, n, wd * .3), 0.8, C[3])

def court_pillar(c, x, h=200):
    S_ = IDX['stone']; R = IDX['red']; G = IDX['gold']
    c.poly([(x - 14, 0), (x + 14, 0), (x + 11, -12), (x - 11, -12)], R[0]); c.poly([(x - 13, 0), (x + 8, 0), (x + 8, -11), (x - 10, -11)], R[1])
    c.poly([(x - 9, -12), (x + 9, -12), (x + 8, -h), (x - 8, -h)], R[0]); c.poly([(x - 8, -12), (x + 3, -12), (x + 3, -h), (x - 7, -h)], R[1])
    c.line((x - 5, -14), (x - 5, -h + 6), 1.0, R[2])
    for i in range(6): c.line((x - 8, -h * (.12 + i * .13)), (x + 8, -h * (.12 + i * .13)), 1.0, R[0])
    c.poly([(x - 13, -h), (x + 13, -h), (x + 10, -h - 10), (x - 10, -h - 10)], G[1]); c.poly([(x - 12, -h), (x + 6, -h), (x + 6, -h - 9), (x - 9, -h - 9)], G[2])
    for i in range(5): c.circle((x - 9 + i * 4.5, -h - 5), 1.4, R[2])

def brazier(c, x, t):
    S_, FI, G = IDX['stone'], IDX['fire'], IDX['gold']
    c.poly([(x - 2, 0), (x + 2, 0), (x + 1.6, -22), (x - 1.6, -22)], S_[1]); c.poly([(x - 7, 0), (x + 7, 0), (x + 4, -5), (x - 4, -5)], S_[0])
    c.poly([(x - 8, -22), (x + 8, -22), (x + 5, -30), (x - 5, -30)], G[1]); c.poly([(x - 7, -22), (x + 4, -22), (x + 3, -29), (x - 4, -29)], G[2])
    c.poly([(x - 5, -30), (x + 5, -30), (x + 2 + t, -46), (x - 1, -54 - t), (x - 3, -44)], FI[1]); c.poly([(x - 3, -30), (x + 3, -30), (x + 1, -42), (x - 1, -48 - t)], FI[2]); c.poly([(x - 1.4, -30), (x + 1.4, -30), (x, -38)], FI[3])

def banner(c, x, y0, w=16, ln=70):
    R, G = IDX['red'], IDX['gold']
    c.line((x - w / 2 - 3, y0), (x + w / 2 + 3, y0), 2, G[1])
    c.poly([(x - w / 2, y0), (x + w / 2, y0), (x + w / 2, y0 + ln), (x, y0 + ln - 9), (x - w / 2, y0 + ln)], R[1]); c.poly([(x - w / 2, y0), (x - 2, y0), (x - 2, y0 + ln - 6), (x - w / 2, y0 + ln)], R[2])
    c.circle((x, y0 + ln * .35), 4, G[2]); c.circle((x - .6, y0 + ln * .35 - .6), 1.8, G[3])

def mid_layer(level):
    if level == 0:
        c = mid_cell(250)
        for x, s, sd in ((40, 1.0, 1), (190, 1.2, 2), (330, 0.9, 3), (430, 1.1, 4)): wrap(lambda xx: tree(c, xx, s, sd), [x])
        wrap(lambda xx: pillar(c, xx, 74), [118]); wrap(lambda xx: pillar(c, xx, 56), [268]); wrap(lambda xx: pillar(c, xx, 82, False), [392])
        for x in (10, 90, 160, 240, 300, 360, 460): wrap(lambda xx: bush(c, xx, 1.0, x), [x])
        return c.finish(outline=False, crop=False)
    if level == 1:
        c = mid_cell(250)
        wrap(lambda xx: gopuram(c, xx, 1.2), [90]); wrap(lambda xx: gopuram(c, xx, 0.8), [420])
        wrap(lambda xx: arcade(c, xx, 3), [190])
        return c.finish(outline=False, crop=False)
    if level == 2:
        c = mid_cell(250)
        r = random.Random(7)
        S2 = IDX['purp']
        for i in range(14):
            x = i * 36 + r.uniform(-8, 8); wrap(lambda xx: stalactite_at(c, xx, r.uniform(26, 78), r.uniform(5, 10), S2), [x])
        for x, s, sd in ((60, 1.2, 1), (180, 0.9, 2), (300, 1.4, 3), (420, 1.0, 4)): wrap(lambda xx: crystal(c.moved(), xx, s, sd) if False else crystal(c, xx, s, sd), [x])
        return c.finish(outline=False, crop=False)
    c = mid_cell(250)
    for x in (30, 190, 350): wrap(lambda xx: court_pillar(c, xx, 190), [x])
    for x in (110, 270, 430): wrap(lambda xx: banner(c, xx, -170), [x])
    for x in (110, 270, 430): wrap(lambda xx: brazier(c, xx, 0), [x])
    return c.finish(outline=False, crop=False)

def stalactite_at(c, x, ln, wd, ramp):  # hangs from the top of a 250px cell, which has its anchor at the bottom
    c.poly([(x - wd, -250), (x + wd, -250), (x + wd * .3, -250 + ln * .7), (x, -250 + ln)], ramp[0])
    c.poly([(x - wd + 1, -250), (x + wd * .3, -250), (x + .1, -250 + ln * .72), (x - .5, -250 + ln - 1)], ramp[1])
    c.line((x - wd * .5, -248), (x - .6, -250 + ln * .6), 0.8, ramp[2])

def ground_tile(level):
    w, h = 64, 70
    ramps = [(IDX['wood'], IDX['leaf']), (IDX['sand'], IDX['gold']), (IDX['purp'], IDX['crys']), (IDX['red'], IDX['fire'])][level]
    body, top = ramps
    a = np.zeros((h, w), np.uint8)
    r = random.Random(level * 11)
    for y in range(h):
        for x in range(w):
            if y < 3: c = top[3] if y == 0 else top[2]
            elif y < 7: c = top[1] if BAYER[y % 4][x % 4] > 3 else top[0] if y > 5 else top[1]
            else:
                c = body[1] if (y - 7) % 16 < 14 else body[0]
                brick_x = (x + (8 if ((y - 7) // 16) % 2 else 0)) % 32
                if brick_x in (0, 1): c = body[0]
                elif (y - 7) % 16 < 2: c = body[2]
                elif r.random() < 0.04: c = body[2]
                if y > 40 and BAYER[y % 4][x % 4] < (y - 40) / 3: c = body[0]
            a[y, x] = c
    return a
