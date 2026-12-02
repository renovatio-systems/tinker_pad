import math
from render import Cell, ang, add, S
from pal import IDX

SK, SF, GO, CR, HA, ST, WO = IDX['skin'], IDX['saff'], IDX['gold'], IDX['cream'], IDX['hair'], IDX['steel'], IDX['wood']
CW, CH, AX, AY = 140, 100, 50, 88   # cell size and feet anchor

def ik(sh, target, l1, l2, flip=1):
    dx, dy = target[0] - sh[0], target[1] - sh[1]
    d = min(math.hypot(dx, dy), l1 + l2 - 0.01)
    a = math.atan2(dy, dx)
    cosb = (l1 * l1 + d * d - l2 * l2) / (2 * l1 * d)
    b = math.acos(max(-1, min(1, cosb)))
    t = a + flip * b
    return (sh[0] + math.cos(t) * l1, sh[1] + math.sin(t) * l1)

def weapon(c, kind, hand, wa, pull=0, nocked=False):
    if kind == 'none': return
    d = ang(wa); n = (-d[1], d[0])
    if kind == 'khanda':
        b = add(hand, d, 3); mid = add(hand, d, 17); tip = add(hand, d, 28)
        c.spoly([add(b, n, 1.5), add(mid, n, 2.7), tip, add(mid, n, -2.7), add(b, n, -1.5)], ST)
        c.line(add(b, d, 1), add(mid, d, 5), 0.7, ST[3])
        c.cap(add(hand, d, -3.5), add(hand, d, 2), 1.3, 1.3, WO[1])
        c.cap(add(hand, d, 2.4, ), add(hand, d, 2.4), 0.1, 0.1, GO[2])
        c.cap(add(add(hand, d, 2.6), n, 3.8), add(add(hand, d, 2.6), n, -3.8), 1.1, 1.1, GO[2])
        c.circle(add(hand, d, -4), 1.6, GO[2])
    elif kind == 'gada':
        c.cap(add(hand, d, -5), add(hand, d, 21), 1.5, 1.7, WO[1]); c.cap(add(hand, d, -5), add(hand, d, 21), .6, .6, WO[2])
        c.cap(add(hand, d, 4), add(hand, d, 6), 2, 2, GO[1])
        h = add(hand, d, 26)
        c.scircle(h, 7, ST)
        for k in range(8):
            a = k * 45
            c.circle(add(h, ang(a), 7.2), 1.5, GO[2])
        c.circle(h, 2.4, GO[2]); c.circle(add(h, (-.5, -.5), 1), 1, GO[3])
        c.poly([add(h, d, 6), add(add(h, d, 12), n, 0), add(h, n, 2), add(h, n, -2)], ST[2])
    elif kind == 'trishul':
        base = add(hand, d, -10); head = add(hand, d, 34)
        c.cap(base, head, 1.3, 1.3, WO[1]); c.cap(base, head, .5, .5, WO[2])
        c.cap(add(hand, d, 4), add(hand, d, 6), 1.9, 1.9, GO[2])
        c.cap(add(hand, d, 31), add(hand, d, 34), 2.2, 2.2, GO[2])
        for s_ in (-1, 0, 1):
            off = add(head, n, 5 * s_)
            c.poly([add(off, d, 0), add(add(off, d, 5), n, 1.8 * (1 if s_ >= 0 else -1) * 0), add(off, d, 14 if s_ == 0 else 10), add(add(off, d, 5), n, -1.8)], ST[1] if s_ else ST[2])
            c.poly([add(off, d, 3), add(off, n, 1.6), add(off, d, 15 if s_ == 0 else 11), add(off, n, -1.6)], ST[2])
        c.line(add(head, n, -5), add(head, n, 5), 1.6, ST[1]); c.line(add(head, n, -5), add(head, n, 5), 0.6, ST[3])
        c.circle(add(head, d, -2.5), 1.4, GO[3])
    else:  # bow, held with its middle at `hand`
        pts = []
        for i in range(21):
            u = -1 + i / 10
            pts.append((hand[0] + 5 * (1 - u * u) - 1, hand[1] + 17 * u))
        for a, b in zip(pts, pts[1:]):
            c.line(a, b, 2.0, WO[0]); c.line(add(a, (-.3, -.3)), add(b, (-.3, -.3)), 1.1, WO[2])
        c.circle(pts[0], 1.3, GO[2]); c.circle(pts[-1], 1.3, GO[2])
        nock = (hand[0] - pull, hand[1])
        c.line(pts[0], nock, 0.7, CR[2]); c.line(nock, pts[-1], 0.7, CR[2])
        if nocked:
            c.line(nock, (hand[0] + 17, hand[1]), 1.0, WO[2])
            c.poly([(hand[0] + 17, hand[1] - 2), (hand[0] + 22, hand[1]), (hand[0] + 17, hand[1] + 2)], ST[2])
            c.poly([(nock[0] - 1, hand[1] - 2), (nock[0] + 3, hand[1]), (nock[0] - 1, hand[1] + 2)], CR[1])

def hero(c, p, kind='khanda'):
    bob, lean = p.get('bob', 0), p.get('lean', 6)
    hx = p.get('hx', 0)
    hip = (hx, -22 + bob)
    up = ang(180 - lean); right = (math.cos(math.radians(lean)), math.sin(math.radians(lean)))
    sh = add(hip, up, 14)
    hc = add(hip, up, 23); hc = (hc[0] + p.get('hdx', 0), hc[1] + p.get('hdy', 0))
    legF, legB = p.get('legF', (8, 2)), p.get('legB', (-6, -8))
    def leg(l):
        knee = add(hip, ang(l[0]), 11); ank = add(knee, ang(l[1]), 10.5)
        return knee, ank
    kF, aF = leg(legF); kB, aB = leg(legB)
    def drawleg(k, a, ramp, back=False):
        c.scap(hip, k, 3.6, 3.0, ramp)
        c.scap(k, a, 3.0, 2.2, ramp)
        c.cap(add(a, (0, -2.2)), add(a, (0, -1.4)), 2.3, 2.3, GO[1])           # anklet
        f = ang(180 - 90 + p.get('foot', 0))
        toe = (a[0] + 4.2, a[1] + 1.4)
        c.cap(a, toe, 1.9, 1.5, SK[1] if back else SK[2]); c.line(add(a, (0, .8)), toe, 0.8, WO[1])
    # back arm (free arm, or string arm for the bow)
    shB = add(sh, right, -2.2); shB = (shB[0], shB[1] + 0.8)
    if p.get('stringhand'):
        hB = p['stringhand']; eB = ik(shB, hB, 8, 7.5, -1)
    else:
        uaB, faB = p.get('armB', (-25, 5))
        eB = add(shB, ang(uaB), 8); hB = add(eB, ang(faB), 7.5)
    c.scap(shB, eB, 2.7, 2.3, SK); c.scap(eB, hB, 2.3, 2.0, SK)
    pass
    c.scircle(hB, 2.1, SK)
    drawleg(kB, aB, SK, True)
    drawleg(kF, aF, SK)
    # dhoti
    sway = p.get('sway', 0)
    skirt = [add(hip, right, -6), add(hip, right, 6), (kF[0] + 3.6 + sway, kF[1] + 3.2), (kB[0] - 3.4 + sway * 0.5, kB[1] + 3.2)]
    c.spoly(skirt, SF)
    mid = ((hip[0] + (kF[0] + kB[0]) / 2) / 2, hip[1] + 8)
    c.line(add(hip, right, 1.5), (mid[0] + 1 + sway * .4, mid[1] + 5), 0.8, SF[0])
    c.line(add(hip, right, -2.5), (mid[0] - 3 + sway * .3, mid[1] + 5), 0.8, SF[0])
    c.line((skirt[3][0] + 0.5, skirt[3][1] - .5), (skirt[2][0] - 0.5, skirt[2][1] - .5), 0.9, GO[2])
    # torso
    tor = [add(sh, right, -6.4), add(sh, right, 6.4), add(hip, right, 4.6), add(hip, right, -4.6)]
    c.spoly(tor, SK)
    c.poly([add(sh, right, -6.4), add(sh, right, -2), add(add(sh, up, -4), right, -2.5), add(add(sh, up, -3), right, -6)], SK[1])
    chest = add(sh, up, -4.5)
    c.line(add(chest, right, -5), add(chest, right, 0), 0.9, SK[0]); c.line(add(chest, right, 0.5), add(chest, right, 5.4), 0.9, SK[0])
    c.line(add(chest, up, -4.5), add(add(chest, up, -4.5), right, 0.1), 0.8, SK[0])
    c.line(add(sh, right, -5.5), add(hip, right, 4.2), 1.1, CR[2])                      # sacred thread
    c.line(add(add(sh, up, -1.2), right, -4), add(add(sh, up, -1.5), right, 4.5), 0.9, GO[2]) # collar
    belt = [add(hip, right, -5.2), add(hip, right, 5.2), add(add(hip, up, -3), right, 5), add(add(hip, up, -3), right, -5)]
    c.spoly(belt, GO); c.line(add(add(hip, up, -1.5), right, -5), add(add(hip, up, -1.5), right, 5), 0.8, GO[3])
    c.circle(add(add(hip, up, -1.5), right, 0.5), 1.4, SF[3])
    # head
    nk = add(sh, up, 2)
    c.cap(nk, add(hc, (0, 2)), 2.5, 2.5, SK[1])
    hb = (hc[0] - 3.0, hc[1] - 3.2)
    c.sellipse(add(hc, (-2.4, -4), 1), 4.2, 3.6, HA)                  # back hair mass
    c.sellipse(hc, 5.0, 5.7, SK)
    c.ellipse(add(hc, (-1.6, -2.6)), 5.5, 3.6, HA[0]); c.ellipse(add(hc, (-1.9, -3.0)), 5.0, 3.1, HA[1])   # hairline
    c.circle(add(hc, (-2.6, -8.6)), 2.8, HA[0]); c.circle(add(hc, (-2.9, -8.9)), 2.3, HA[1]); c.circle(add(hc, (-3.4, -9.4)), 1, HA[2])  # topknot
    c.line(add(hc, (-5.2, -2.7)), add(hc, (5.1, -3.4)), 1.7, SF[2]); c.line(add(hc, (-5.2, -2.0)), add(hc, (5.1, -2.7)), 0.6, SF[1])  # headband
    tail = p.get('tail', 0)
    c.poly([add(hc, (-5, -3.2)), add(hc, (-11, -2 + tail)), add(hc, (-10, 0.6 + tail)), add(hc, (-5, -1.8))], SF[1])
    c.ellipse(add(hc, (-2.2, 0.8)), 1.3, 1.7, SK[0]); c.circle(add(hc, (-2.2, 3.1)), 1.0, GO[3])  # ear + ring
    c.ellipse(add(hc, (2.6, 0.2)), 1.5, 1.1, 1 and CR[3]); c.circle(add(hc, (3.1, 0.3)), 0.8, HA[0])  # eye
    c.line(add(hc, (1.2, -1.6)), add(hc, (4.4, -1.4)), 0.8, HA[0])      # brow
    c.circle(add(hc, (5.0, 1.6)), 0.9, SK[3]); c.line(add(hc, (3.0, 3.6)), add(hc, (4.4, 3.4)), 0.6, SK[0])
    # front arm + weapon
    shF = add(sh, right, 2.2)
    uaF, faF = p.get('armF', (30, 60))
    eF = add(shF, ang(uaF), 8); hF = add(eF, ang(faF), 7.5)
    if 'handF' in p:
        hF = p['handF']; eF = ik(shF, hF, 8, 7.5, 1)
    wa = p.get('wa', 140)
    weapon(c, kind, hF, wa, pull=p.get('pull', 0), nocked=p.get('nocked', False))
    c.scap(shF, eF, 2.8, 2.4, SK); c.scap(eF, hF, 2.4, 2.1, SK)
    mid_u = add(shF, ang(uaF), 3.6); c.cap(add(mid_u, ang(uaF), -.6), add(mid_u, ang(uaF), .6), 2.75, 2.75, GO[1])
    wr = add(eF, ang(faF if 'handF' not in p else 90), 4); c.cap(add(eF, (0, 0), 0), wr, 2.7, 2.7, GO[1]) if False else None
    c.scircle(hF, 2.4, SK)
    c.circle(add(hF, (0, 0), 0), 1.6, SK[1])
    return hF

def trail(c, center, r, a0, a1, w=2.6, steps=14):
    """crescent swish drawn on the trail layer (angles from-down convention)."""
    pts_o, pts_i = [], []
    for i in range(steps + 1):
        a = a0 + (a1 - a0) * i / steps
        wd = w * math.sin(math.pi * (i / steps)) * 1.1 + 0.3
        pts_o.append(add(center, ang(a), r + wd)); pts_i.append(add(center, ang(a), r - wd))
    c.td.polygon([c.P(p) for p in pts_o + pts_i[::-1]], fill=255)

def runpose(k, n=6):
    ph = 2 * math.pi * k / n
    t = 42 * math.sin(ph)
    tb = -42 * math.sin(ph)
    def shin(th, ph_):
        return th - 28 - 26 * max(0, math.cos(ph_))
    return dict(bob=-abs(math.sin(ph)) * 1.6, lean=12, legF=(t, shin(t, ph)), legB=(tb, shin(tb, ph + math.pi)),
                armF=(-34 * math.sin(ph) + 15, -34 * math.sin(ph) + 70), armB=(34 * math.sin(ph) - 10, 34 * math.sin(ph) + 45),
                wa=150 - 8 * math.sin(ph), sway=-2.5, tail=-3 + 2 * math.cos(ph), foot=0)

def frames(kind):
    """returns dict name -> list of poses (and optional post-processing)"""
    F = {}
    F['idle'] = [dict(bob=0, legF=(9, 3), legB=(-6, -9), armF=(32, 66), armB=(-18, 8), wa=145, sway=-1, tail=1),
                 dict(bob=1, lean=5, legF=(9, 3), legB=(-6, -9), armF=(30, 64), armB=(-20, 6), wa=142, sway=-1.3, tail=2, hdy=0.4)]
    F['run'] = [runpose(k) for k in range(6)]
    F['jump'] = [dict(bob=-2, lean=4, legF=(58, -4), legB=(14, -50), armF=(150, 170), armB=(-70, -100), wa=175, sway=-3, tail=-5),
                 dict(bob=0, lean=0, legF=(30, 6), legB=(-18, -34), armF=(62, 104), armB=(-60, -30), wa=130, sway=-4, tail=-7)]
    F['hurt'] = [dict(bob=1, lean=-14, hdx=-1.5, legF=(14, 6), legB=(-14, -14), armF=(-20, 30), armB=(-50, -10), wa=215, sway=3, tail=4)]
    return F

def render(kind, p, extra=None):
    c = Cell(CW, CH, AX, AY)
    hero(c, p, kind)
    if extra: extra(c, p)
    return c


def stance(lean=8, f=(22, 8), b=(-20, -14), **kw):
    d = dict(lean=lean, legF=f, legB=b, sway=-2, tail=-2)
    d.update(kw); return d

def attack_frames(kind):
    out = []   # list of (pose, trail-or-None)
    if kind == 'khanda':
        T = lambda a0, a1: (lambda c, p: trail(c, add(add(c_sh(p), (0, 0)), (0, 0)), 27, a0, a1))
        out = [
            (stance(-2, armF=(192, 214), armB=(-40, -10), wa=232), None),
            (stance(-6, f=(26, 12), b=(-26, -16), armF=(200, 226), armB=(-50, -20), wa=246), None),
            (stance(6, armF=(150, 140), wa=158), (232, 150)),
            (stance(12, f=(34, 12), b=(-24, -26), armF=(108, 96), wa=104), (180, 90)),
            (stance(16, f=(44, 14), b=(-26, -34), armF=(76, 70), armB=(-30, -40), wa=62), (130, 40)),
            (stance(10, f=(28, 10), b=(-18, -16), armF=(48, 66), wa=96), None),
        ]
    elif kind == 'gada':
        out = [
            (stance(-2, armF=(172, 182), armB=(-30, 40), wa=208), None),
            (stance(-8, f=(26, 14), b=(-26, -18), armF=(196, 214), armB=(-70, -50), wa=240), None),
            (stance(-10, f=(28, 14), b=(-28, -20), armF=(200, 222), armB=(-70, -50), wa=250), None),
            (stance(10, f=(30, 10), armF=(128, 112), wa=130), (250, 140)),
            (stance(22, f=(46, 16), b=(-28, -40), armF=(70, 58), armB=(-30, 10), wa=52), (140, 40)),
            (stance(18, f=(40, 14), b=(-24, -36), armF=(66, 54), wa=50), None),
        ]
    elif kind == 'trishul':
        out = [
            (stance(-2, armF=(54, 96), wa=90, handF=(8, -34)), None),
            (stance(-6, f=(24, 10), b=(-26, -16), armF=(40, 80), wa=90, handF=(2, -33)), None),
            (stance(14, f=(46, 14), b=(-26, -36), armF=(80, 90), wa=90, handF=(19, -33)), None),
            (stance(8, f=(34, 12), armF=(66, 90), wa=90, handF=(12, -33)), None),
        ]
    else:  # bow
        out = [
            (stance(2, handF=(13, -33), wa=90, stringhand=(7, -33), pull=6, nocked=True, armB=(0, 0)), None),
            (stance(0, handF=(13, -33), wa=90, stringhand=(2, -33), pull=11, nocked=True), None),
            (stance(2, handF=(13, -33), wa=90, stringhand=(14, -31), pull=0, nocked=False), None),
            (stance(4, handF=(12, -32), wa=90, stringhand=(10, -30), pull=0, nocked=False), None),
        ]
    return out

def render_attack(kind, i):
    p, tr = attack_frames(kind)[i]
    c = Cell(CW, CH, AX, AY)
    hip = (p.get('hx', 0), -22 + p.get('bob', 0))
    import math as _m
    L = p.get('lean', 6)
    sh = add(hip, ang(180 - L), 14)
    hero(c, p, kind)
    if tr:
        trail(c, add(sh, (2, 0)), 30 if kind == 'khanda' else 34, tr[0], tr[1], w=3.0)
    return c

def render_roll(k):
    c = Cell(CW, CH, AX, AY)
    p = dict(bob=8, lean=62, hdx=2, hdy=2, legF=(118, 8), legB=(104, 0), armF=(110, 150), armB=(100, 140), wa=90, sway=0, tail=0)
    hero(c, p, 'none')
    c.rotate(-90 * k, about=(2, -12))
    return c

def render_dead():
    c = Cell(CW, CH, AX, AY)
    hero(c, dict(bob=0, lean=-4, legF=(12, 4), legB=(-4, -8), armF=(-60, -90), armB=(-80, -70), wa=250, sway=0, tail=0), 'none')
    c.rotate(78, about=(0, -2))
    return c
