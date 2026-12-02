import math
from render import Cell, ang, add
from pal import IDX

RD, PU, ST, CR, GO, FI, WO, HA, SK = IDX['red'], IDX['purp'], IDX['steel'], IDX['cream'], IDX['gold'], IDX['fire'], IDX['wood'], IDX['hair'], IDX['skin']
CW, CH, AX, AY = 130, 120, 50, 108

def eyes(c, p, r=1.3, col=None):
    col = col or FI3
    c.ellipse(p, r * 1.3, r, col); c.circle(add(p, (.4, 0)), r * .45, HA[0])
FI3 = FI = IDX['fire'][3]

def imp(frame, k=0):
    """frame: 'walk' (k 0..3), 'wind', 'atk' (k 0..1)"""
    c = Cell(CW, CH, AX, AY)
    ph = 2 * math.pi * k / 4
    bob = -abs(math.sin(ph)) * 1.4 if frame == 'walk' else 0
    lean = 22 if frame != 'atk' else 38
    hip = (0, -12 + bob)
    up = ang(180 - lean)
    ch = add(hip, up, 6); hd = add(hip, up, 15)
    sw = math.sin(ph) * 34 if frame == 'walk' else 0
    # tail
    tp = add(hip, (-4, 0)); t1 = add(tp, (-8, 3 + math.sin(ph) * 2)); t2 = add(t1, (-6, -4)); 
    c.cap(tp, t1, 1.4, 1.1, RD[1]); c.cap(t1, t2, 1.1, .8, RD[1]); c.poly([add(t2, (0, -2.5)), add(t2, (3.2, 0)), add(t2, (0, 2.5)), add(t2, (-1.5, 0))], RD[2])
    def leg(a, back):
        k_ = add(hip, ang(a), 6.5); f = add(k_, ang(a - 40), 6.5)
        c.scap(hip, k_, 2.7, 2.2, RD); c.scap(k_, f, 2.2, 1.7, RD)
        c.cap(f, (f[0] + 3.4, f[1] + 0.6), 1.5, 1.2, RD[0]); 
        c.poly([(f[0] + 3.2, f[1] - .6), (f[0] + 5.6, f[1] + .8), (f[0] + 3.2, f[1] + 1.2)], CR[2])
    leg(-sw * .8 + 6, True)
    # arm back
    if frame == 'wind': aB = (-20, 5); aF = (150, 170)
    elif frame == 'atk': aB = (86, 90); aF = (96, 100)
    else: aB = (-30 + sw * .6, -20 + sw * .6); aF = (40 - sw * .6, 70 - sw * .6)
    sh = add(hip, up, 9)
    def arm(a, col, claw=True):
        e = add(sh, ang(a[0]), 6.5); h_ = add(e, ang(a[1]), 6.5)
        c.scap(sh, e, 2.3, 1.9, RD); c.scap(e, h_, 1.9, 1.5, RD)
        if claw:
            for q in (-1, 0, 1):
                c.poly([add(h_, ang(a[1] + q * 25), 1), add(h_, ang(a[1] + q * 25 + 12), 3), add(h_, ang(a[1] + q * 25), 5.4)], CR[2])
        c.circle(h_, 1.7, RD[1])
    arm(aB, RD)
    leg(sw * .8 - 4, False)
    # loincloth, body
    c.sellipse(add(hip, up, 4.5), 6.6, 8.4, RD)
    c.ellipse(add(add(hip, up, 3), (2.2, 1)), 3.4, 5, RD[2])
    c.poly([add(hip, (-5, 0)), add(hip, (5, 0)), add(hip, (6.5, 6.5)), add(hip, (0, 8.5)), add(hip, (-6.5, 6))], PU[1]); c.line(add(hip, (-5, 0.2)), add(hip, (5, 0.2)), 1, GO[2])
    # head
    c.poly([add(hd, (-4.5, -2)), add(hd, (-11, -5.5 + (sw * .03))), add(hd, (-4, 2))], RD[1])  # back ear
    c.sellipse(hd, 6.4, 5.8, RD)
    c.poly([add(hd, (-4, -4)), add(hd, (-6.4, -12)), add(hd, (-1.6, -5.4))], CR[1]); c.poly([add(hd, (1, -5)), add(hd, (2.6, -12.4)), add(hd, (4.4, -4))], CR[2])  # horns
    c.poly([add(hd, (-1.5, -1)), add(hd, (-7, -4.5)), add(hd, (-4, 1.5))], RD[2])
    eyes(c, add(hd, (2.6, -1.2)), 1.4)
    c.line(add(hd, (0.6, -3.4)), add(hd, (4.8, -2)), 1, HA[0])
    c.poly([add(hd, (0.5, 1.8)), add(hd, (6.2, 1.2)), add(hd, (5.2, 3.9)), add(hd, (1.4, 4.2))], HA[0])   # mouth
    c.poly([add(hd, (1.6, 1.8)), add(hd, (2.5, 1.8)), add(hd, (2.1, 3.2))], CR[3]); c.poly([add(hd, (4, 1.6)), add(hd, (5, 1.5)), add(hd, (4.6, 3))], CR[3])
    arm(aF, RD)
    return c.finish()

def brute(frame, k=0):
    c = Cell(CW, CH, AX, AY)
    ph = 2 * math.pi * k / 4
    bob = -abs(math.sin(ph)) * 1.2 if frame == 'walk' else 0
    hip = (0, -26 + bob); lean = 10
    up = ang(180 - lean); sh = add(hip, up, 18); hd = add(sh, up, 7); hd = (hd[0] + 4, hd[1] + 2)
    sw = math.sin(ph) * 28 if frame == 'walk' else 0
    def leg(a, back):
        kn = add(hip, ang(a), 11); fo = add(kn, ang(a - 15), 11)
        c.scap(hip, kn, 6, 5, PU); c.scap(kn, fo, 5, 4.2, PU)
        c.cap(fo, (fo[0] + 5, fo[1] + 1), 3, 2.4, PU[0]); c.line(add(fo, (-2, -4)), add(fo, (3, -4)), 1.4, ST[1])
    leg(-sw * .8 + 4, True)
    # club
    if frame == 'wind': wa, aF, cl = 215 + k * 22, (190 + k * 14, 210 + k * 18), 1
    elif frame == 'slam': wa, aF, cl = [120, 62][k], [(140, 120), (74, 56)][k], 1
    else: wa, aF, cl = 140, (50 + sw * .4, 90 + sw * .4), 1
    shF = add(sh, (5, 1)); e = add(shF, ang(aF[0]), 11); hF = add(e, ang(aF[1]), 10)
    shB = add(sh, (-6, 2)); eB = add(shB, ang(-30 - sw * .5), 10); hB = add(eB, ang(-10 - sw * .5), 9)
    c.scap(shB, eB, 4.4, 3.8, PU); c.scap(eB, hB, 3.8, 3.2, PU); c.scircle(hB, 3.4, PU)
    leg(sw * .8 - 2, False)
    # belly and torso
    c.sellipse(add(hip, up, 9), 12.5, 12.5, PU)
    c.ellipse(add(add(hip, up, 7), (3, 1)), 6.5, 8, PU[2]); c.line(add(hip, (-2, -6)), add(hip, (-2, -12)), 1, PU[0])
    c.poly([add(hip, (-9, -1)), add(hip, (9, -1)), add(hip, (10, 8)), add(hip, (-10, 8))], WO[1]); c.line(add(hip, (-9, -.5)), add(hip, (9, -.5)), 1.6, GO[2])
    for i in range(4): c.poly([add(hip, (-9 + i * 5.6, 8)), add(hip, (-5 + i * 5.6, 8)), add(hip, (-7 + i * 5.6, 12))], WO[2])
    c.sellipse(add(sh, (-6, -1)), 6, 5.4, ST); c.poly([add(sh, (-9, -4)), add(sh, (-8, -12)), add(sh, (-5, -5))], ST[2])   # shoulder pauldron
    # head
    c.sellipse(hd, 7.6, 7, PU)
    c.poly([add(hd, (-5, -4)), add(hd, (-8, -12)), add(hd, (-2, -6))], CR[1]); c.poly([add(hd, (1, -6)), add(hd, (3, -13)), add(hd, (5, -5))], CR[2])
    c.poly([add(hd, (2, 2)), add(hd, (8.4, 5)), add(hd, (3.5, 7))], PU[1])
    c.poly([add(hd, (1.4, 3)), add(hd, (3, -3)), add(hd, (4, 3.2))], CR[2]); c.poly([add(hd, (5.4, 3.4)), add(hd, (6.8, -2)), add(hd, (7.8, 3.6))], CR[2])  # tusks
    eyes(c, add(hd, (3.2, -1.4)), 1.5, IDX['red'][3]); c.line(add(hd, (0.6, -4)), add(hd, (6, -2.4)), 1.3, HA[0])
    c.line(add(hd, (2, 4.6)), add(hd, (6.4, 4.8)), 1, HA[0])
    # front arm + club
    d = ang(wa); n = (-d[1], d[0])
    c.cap(add(hF, d, -6), add(hF, d, 26), 2.3, 3.6, WO[1]); c.cap(add(hF, d, -6), add(hF, d, 26), 1, 1.6, WO[2])
    hd_ = add(hF, d, 29)
    c.scircle(hd_, 7.5, WO)
    for q in range(8):
        a = q * 45 + wa; c.poly([add(hd_, ang(a - 12), 7), add(hd_, ang(a), 11.5), add(hd_, ang(a + 12), 7)], ST[2])
    c.scap(shF, e, 4.8, 4, PU); c.scap(e, hF, 4, 3.4, PU); c.scircle(hF, 3.8, PU)
    return c.finish()

def bat(k):
    c = Cell(CW, CH, AX, 60)
    up = [-40, -10, 25, 8][k]    # wing tip angle: flapping
    body = (0, -2)
    def wing(sg):
        root = add(body, (sg * 2, -2))
        tip = add(root, (sg * 22, up * 0.9 - 4)); mid = add(root, (sg * 14, up * 0.5 - 8)); tail = add(root, (sg * 12, 6 + up * 0.1))
        c.poly([root, mid, tip, add(tip, (-sg * 6, 8)), add(tail, (-sg * 2, 1))], PU[0])
        c.poly([root, add(mid, (0, 1)), add(tip, (-sg * 1, 2)), add(tip, (-sg * 7, 7)), add(tail, (-sg * 3, 0))], PU[1])
        for f in (tip, mid, add(tip, (-sg * 7, 8))):
            c.line(root, f, 1.0, PU[3])
        c.poly([root, add(mid, (-sg * 2, 4)), add(root, (sg * 5, 5))], PU[2])
    wing(-1)
    c.sellipse(body, 5.2, 6, PU)
    c.poly([add(body, (-4, -4)), add(body, (-6, -11)), add(body, (-1, -6))], PU[1]); c.poly([add(body, (1, -6)), add(body, (4, -11)), add(body, (5, -4))], PU[1])
    c.sellipse(add(body, (0.5, -3)), 4.4, 4, PU)
    eyes(c, add(body, (1.6, -3.5)), 1.1, RD[3]); c.circle(add(body, (3.4, -2)), 0.7, RD[3])
    c.poly([add(body, (1.8, -0.6)), add(body, (2.6, 2.4)), add(body, (3.4, -0.4))], CR[3])
    wing(1)
    return c.finish()

def boss(frame, k=0):
    c = Cell(200, 160, 85, 150)
    ph = 2 * math.pi * k / 4
    bob = -abs(math.sin(ph)) * 1.4 if frame == 'walk' else 0
    lean = 10 if frame != 'dash' else 24
    hip = (0, -40 + bob); up = ang(180 - lean); sh = add(hip, up, 26)
    sw = math.sin(ph) * 22 if frame == 'walk' else 0
    def leg(a):
        kn = add(hip, ang(a), 16); fo = add(kn, ang(a - 12), 16)
        c.scap(hip, kn, 8, 6.4, RD); c.scap(kn, fo, 6.4, 5.4, RD)
        c.cap(fo, (fo[0] + 8, fo[1] + 1), 4, 3.2, RD[0]); c.cap(add(fo, (0, -4.6)), add(fo, (0, -3.6)), 5.6, 5.6, GO[1])
    leg(-sw + 6)
    # back arms (two), then torso, then front arms
    def blade(h, a, big=1.0):
        d = ang(a); n = (-d[1], d[0])
        c.cap(add(h, d, -4), add(h, d, 3), 1.8, 1.8, WO[1]); c.cap(add(h, n, 4.5), add(h, n, -4.5), 1.3, 1.3, GO[2])
        c.spoly([add(h, d, 4), add(add(h, d, 18), n, 3.4), add(h, d, 36 * big), add(add(h, d, 18), n, -3.4)], ST)
        c.line(add(h, d, 5), add(h, d, 26 * big), 0.9, ST[3])
    arms = {'walk': [(-20 - sw * .4, -4, 60), (30 + sw * .4, 60, 70), (-45, -30, 40), (60, 80, 130)],
            'wind': [(170, 190, 210), (190, 205, 230), (150, 170, 190), (205, 215, 245)],
            'dash': [(80, 90, 84), (96, 100, 90), (60, 70, 74), (110, 110, 100)],
            'cast': [(80, 90, 90), (110, 100, 90), (50, 80, 70), (130, 100, 100)]}[frame]
    if frame == 'cast' and k == 1: arms = [(90, 95, 90), (110, 105, 90), (70, 80, 80), (130, 110, 100)]
    pts = [add(sh, (-6, 3)), add(sh, (4, 6)), add(sh, (-9, 11)), add(sh, (7, 12))]
    order = [2, 0, 3, 1]
    def arm(i, back):
        s_ = pts[i]; ua, fa, wa = arms[i]
        e = add(s_, ang(ua), 11); h_ = add(e, ang(fa), 10)
        if frame == 'cast' and i >= 2:
            # open palms with a fireball
            c.scap(s_, e, 4.6, 3.8, RD); c.scap(e, h_, 3.8, 3.2, RD)
            if i == 3: c.scircle(add(h_, (6, 0)), 7 + k * 2, FIRE := IDX['fire'])
            c.circle(h_, 3.4, RD[1]); return
        blade(h_, wa); c.scap(s_, e, 4.6, 3.8, RD); c.scap(e, h_, 3.8, 3.2, RD); c.cap(add(e, (0, 0)), add(e, ang(fa), 3), 4.2, 4.2, GO[1]); c.scircle(h_, 3.6, RD)
    arm(0, True); arm(2, True)
    leg(sw - 6)
    c.sellipse(add(hip, up, 13), 17, 19, RD)
    c.ellipse(add(add(hip, up, 12), (4, 1)), 8, 12, RD[2])
    c.poly([add(hip, (-14, 0)), add(hip, (14, 0)), add(hip, (16, 12)), add(hip, (-16, 12))], PU[1]); c.line(add(hip, (-14, .5)), add(hip, (14, .5)), 2.4, GO[2])
    for i in range(5): c.poly([add(hip, (-14 + i * 6.4, 12)), add(hip, (-9 + i * 6.4, 12)), add(hip, (-11.6 + i * 6.4, 18))], GO[1])
    c.sellipse(add(sh, (0, 6)), 14, 5.4, GO)       # gold collar plate
    for q in (-8, 0, 8): c.circle(add(sh, (q, 7)), 1.6, RD[3])
    # three heads
    for hx, hy, sc in ((-14, -3, .82), (14, -3, .82), (0, -12, 1.0)):
        hc = add(sh, (hx, hy + ((ticks_bob(k) + hx) % 2 if frame == 'walk' else 0)))
        c.cap(add(sh, (hx * .5, 3)), add(hc, (0, 6)), 3.4, 3.4, RD[1])
        c.sellipse(hc, 8 * sc, 8.6 * sc, RD)
        c.poly([add(hc, (-7 * sc, -3)), add(hc, (-9 * sc, -15 * sc)), add(hc, (-2, -7))], CR[1]); c.poly([add(hc, (2, -7)), add(hc, (9 * sc, -15 * sc)), add(hc, (7 * sc, -3))], CR[2])
        c.poly([add(hc, (-6 * sc, -6 * sc)), add(hc, (-4 * sc, -13 * sc)), add(hc, (-1.5, -8 * sc)), add(hc, (1, -14 * sc)), add(hc, (3.5 * sc, -8 * sc)), add(hc, (6 * sc, -12 * sc)), add(hc, (7 * sc, -5 * sc))], GO[2])
        c.line(add(hc, (-6 * sc, -6 * sc)), add(hc, (7 * sc, -5 * sc)), 1.4, GO[1])
        eyes(c, add(hc, (3 * sc, -1.4)), 1.7 * sc, FI3); eyes(c, add(hc, (-2.4 * sc, -1.4)), 1.3 * sc, FI3)
        c.line(add(hc, (-4.5 * sc, -3.6 * sc)), add(hc, (6 * sc, -2.4 * sc)), 1.5, HA[0])
        c.poly([add(hc, (-3 * sc, 3.2 * sc)), add(hc, (6 * sc, 3 * sc)), add(hc, (4.5 * sc, 6.8 * sc)), add(hc, (-2 * sc, 6.8 * sc))], HA[0])
        for q in (-1.5, 1.2, 3.8): c.poly([add(hc, (q * sc, 3.2 * sc)), add(hc, ((q + 1.3) * sc, 3.2 * sc)), add(hc, ((q + .65) * sc, 5.4 * sc))], CR[3])
    arm(1, False); arm(3, False)
    return c.finish()
def ticks_bob(k): return k

def pickups():
    out = {}
    c = Cell(30, 30, 15, 26)   # laddu (heart pickup)
    c.scircle((0, -9), 7.5, IDX['saff']); c.circle((0, -16), 1.4, IDX['leaf'][2])
    for q in range(6): c.circle(add((0, -9), ang(q * 60 + 20), 4.2), .8, IDX['saff'][3])
    c.circle((0, -9), 7.5 + 0, 0) if False else None
    out['laddu'] = c.finish()
    c = Cell(30, 30, 15, 26)   # arrows bundle
    for i, dy in enumerate((-4, -7, -10)):
        c.line((-9, dy + 4), (9, dy - 3), 1.1, WO[2]); c.poly([(8.6, dy - 5), (12, dy - 3.4), (8, dy - 1.4)], ST[2]); c.poly([(-9, dy + 2.6), (-6, dy + 3.6), (-9, dy + 5.6)], CR[2])
    c.line((-3, -2), (3, -9), 1.6, GO[1])
    out['arrows'] = c.finish()
    c = Cell(40, 20, 28, 10)  # arrow projectile
    c.line((-24, 0), (8, 0), 1.2, WO[2]); c.poly([(8, -2.2), (14, 0), (8, 2.2)], ST[2]); c.poly([(-24, -2.4), (-19, 0), (-24, 2.4)], CR[2]); c.poly([(-21, -2), (-16, 0), (-21, 2)], CR[1])
    out['arrow'] = c.finish()
    for i in range(3):
        c = Cell(40, 40, 20, 20)
        r = 8 + i
        c.scircle((0, 0), r, IDX['fire']); c.poly([(-r, 0), (-r - 8 - i * 2, -3 + i), (-r - 4, 0), (-r - 9 - i * 2, 3 - i)], IDX['fire'][1])
        c.circle((1, 0), r * .5, IDX['fire'][3])
        out['fireball%d' % i] = c.finish()
    return out
