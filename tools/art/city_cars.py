"""B23 cars of the open city (docs/CITY_SPEC.md C35): car_a compact cab, car_b van, car_c sleek sedan.
96 x 64 cells, 1 frame per direction (s, se, e, ne, n; the engine mirrors the rest), wheels on row 58.

Built with the enemy rig's projection (enemy_rig.Scene: the same isometric camera as the figures):
a car is a few prisms (lower body, cabin) whose faces are flat polygons shaded by their normal
(light from the top left, A5), wheels as dark discs, head- and taillights as bright quads on the
end faces, then the 1-px navy outline. Details: windows with slanted reflection streaks and a glint
(side windows split by the B pillar), door seams and handles, sill and hood/boot seams, bumpers,
grille slats, dark wheel arches with rims (spokes, a highlight), the taxi's lit roof sign with
letter blocks, the van's side logo and rear doors, the sedan's rear wing. The end views (s, n) and
the diagonals draw the car wider (WIDEN) so the front and back do not read as a narrow box. Local space: x right, y up, z forward (the driving direction)."""
import numpy as np
from tools.pixgen.palette import P
from tools.pixgen.draw import Canvas
from tools.art.enemy_rig import Scene, Mat, v, norm
from tools.sprite_pack import spec

DIRS = spec.DIRS
SCALE = 1.7             # car proportions next to the 45 px figures
LIGHT = norm(v(-0.55, 0.75, 0.35))      # screen-left, up, toward the viewer


def flat(c):
    return Mat(c, c, c, flat=True, sel=P["night1"])


# kind -> body ramp (dark .. light), cabin glass, trim, length/width/heights
CARS = {
    "a": dict(ramp=[P["warm0"], P["gang0"], P["gang1"], P["warm3"]], trim=P["night1"], sign=P["pink2"],
              doors=(6.0, -1.6), L=34.0, Wd=15.0, body=(2.6, 9.0), cab=(9.0, 15.0), cab_z=(-9.0, 7.0), inset=1.6),
    "b": dict(ramp=[P["metal1"], P["metal2"], P["metal3"], P["metal4"]], trim=P["blue1"], sign=None, logo=True,
              doors=(12.0, 6.6), L=40.0, Wd=16.0, body=(2.6, 18.0), cab=(18.0, 20.0), cab_z=(-19.0, 13.0), inset=0.8, van=True),
    "c": dict(ramp=[P["night1"], P["night2"], P["night3"], P["night4"]], trim=P["pink2"], sign=None, spoiler=True,
              doors=(5.4, -2.6), L=44.0, Wd=16.0, body=(2.4, 7.6), cab=(7.6, 12.6), cab_z=(-11.0, 6.0), inset=2.2),
}
GLASS = [P["night1"], P["blue0"], P["blue1"]]


def shade(n, ramp, sc):
    """Pick a ramp colour from the face normal (local) as the viewer sees it."""
    X, D = sc.ground(n)
    w = np.dot(norm(v(X, n[1], D)), LIGHT)
    k = 0 if w < -0.05 else 1 if w < 0.35 else 2 if w < 0.75 else 3
    return ramp[min(k, len(ramp) - 1)]


def prism(sc, bottom, top, ramp, group, bias, face_hook=None):
    """Convex prism from a bottom and a top polygon (same vertex count, counter-clockwise seen from
    above). Only faces toward the viewer are added; face_hook(kind, pts, normal) may add details."""
    cen = sum(bottom + top) / (2.0 * len(bottom))
    faces = [("top", top, v(0, 1, 0))]
    n = len(bottom)
    for i in range(n):
        a, b = bottom[i], bottom[(i + 1) % n]
        c, d = top[(i + 1) % n], top[i]
        nrm = norm(np.cross(b - a, d - a))
        if np.dot(nrm, (a + b + c + d) / 4 - cen) < 0:
            nrm = -nrm
        faces.append(("side%d" % i, [a, b, c, d], nrm))
    for kind, pts, nrm in faces:
        if sc.facing_amount(nrm) <= 0.02:
            continue
        sc.poly(pts, flat(shade(nrm, ramp, sc)), group, bias=bias)
        if face_hook:
            face_hook(kind, pts, nrm)


def box_pts(x0, x1, z0, z1, y):
    return [v(x0, y, z0), v(x1, y, z0), v(x1, y, z1), v(x0, y, z1)]


# the end views (s, n) only show the width: draw the car a little wider there and in the
# diagonals so it does not read as a narrow box next to the long side views
WIDEN = {"s": 1.42, "n": 1.42, "se": 1.14, "ne": 1.14, "e": 1.0}


def ring(c_y, c_z, r, x, n=14, a0=0.0, a1=2 * np.pi, close=True):
    """Points of a circle (or an arc a0..a1) on a side face x = const; angle 0 = forward (+z)."""
    k = n if close else n + 1
    return [v(x, c_y + r * np.sin(a), c_z + r * np.cos(a)) for a in np.linspace(a0, a1, k, endpoint=not close)]


def glass(sc, g, nrm, col, hi, glint):
    """A window: glass quad g (bottom a, b, top c, d) with two slanted reflection streaks and a glint."""
    sc.poly(g, flat(col), "glass", bias=80.0)
    a, b, c, d = g
    for t0, t1 in ((0.16, 0.34), (0.30, 0.48)):
        sc.line(a + (b - a) * t0, d + (c - d) * t1, hi, "glass")
    sc.decal(d + (c - d) * 0.82 + (a - d) * 0.25, nrm, glint, "glass", min_face=-1)


def car(kind, d):
    S = CARS[kind]
    R = S["ramp"]
    sc = Scene(d, w=96, h=64, origin=(48.5, 58.0), scale=SCALE)
    L, Wd = S["L"], S["Wd"] * WIDEN[d]
    hx, hz = Wd / 2, L / 2
    y0, y1 = S["body"]
    WH = (hz - 6.0)                                            # wheel centres at z = +-WH
    # wheels first (the body hides their tops): dark tyres as boxes
    for sx in (-1, 1):
        for sz in (-1, 1):
            cz = sz * WH
            xa, xb = (-hx - 0.3, -hx + 1.8) if sx < 0 else (hx - 1.8, hx + 0.3)
            prism(sc, box_pts(xa, xb, cz - 3.4, cz + 3.4, 0.0), box_pts(xa, xb, cz - 3.4, cz + 3.4, 6.2),
                  [P["night0"], P["night1"], P["night1"], P["night1"]], "wheel", -40.0)

    def body_hook(kind_, pts, nrm):
        if kind_ == "top":
            if not S.get("van"):                               # hood seam in front of the windscreen
                zt = S["cab_z"][1] + 1.6
                sc.line(v(-hx + 1.5, y1 + 0.02, zt), v(hx - 1.5, y1 + 0.02, zt), R[1], "body", normal=nrm, min_face=-1)
            return
        cen = sum(pts) / 4
        front = nrm[2] > 0.9
        back = nrm[2] < -0.9
        if front or back:
            col = P["warm4"] if front else P["accent1"]
            col2 = P["metal4"] if front else P["pink2"]
            zz = cen[2] + (0.05 if front else -0.05)
            for sx in (-1, 1):
                x0 = sx * (hx - 1.0); x1 = sx * (hx - 4.2)
                lt = min(y1 - 1.2, y0 + 6.4)                  # vans keep them below the windscreen
                q = [v(x0, lt - 2.0, zz), v(x1, lt - 2.0, zz), v(x1, lt, zz), v(x0, lt, zz)]
                sc.poly(q, flat(col), "light", bias=60.0)
                sc.decal(v(x0 - sx * 0.6, lt - 0.4, zz), nrm, col2, "light", min_face=-1)
            sc.poly([v(-hx + 4.6, y0 + 1.2, zz), v(hx - 4.6, y0 + 1.2, zz), v(hx - 4.6, y0 + 2.4, zz),
                     v(-hx + 4.6, y0 + 2.4, zz)], flat(P["night1"]), "grille", bias=59.0)
            for k in range(1, 4):                              # grille slats
                xs = -hx + 4.6 + (2 * hx - 9.2) * k / 4
                sc.line(v(xs, y0 + 1.2, zz), v(xs, y0 + 2.4, zz), R[0], "grille")
            sc.poly([v(-hx + 0.4, y0 - 0.2, zz), v(hx - 0.4, y0 - 0.2, zz), v(hx - 0.4, y0 + 0.8, zz),
                     v(-hx + 0.4, y0 + 0.8, zz)], flat(P["metal2"]), "bumper", bias=58.0)       # bumper
            if back and not S.get("van"):                       # boot lid seam
                sc.line(v(-hx + 1.2, y1 - 0.9, zz), v(hx - 1.2, y1 - 0.9, zz), R[0], "body")
            if back and S.get("van"):                           # rear doors: centre seam and handles
                sc.line(v(0, y0 + 2.8, zz), v(0, y1 - 0.6, zz), R[0], "body")
                sc.decal(v(-0.9, (y0 + y1) / 2, zz), nrm, R[3], "body", min_face=-1)
                sc.decal(v(0.9, (y0 + y1) / 2, zz), nrm, R[3], "body", min_face=-1)
        elif abs(nrm[0]) > 0.9:                                   # side: trim, doors, arches, wheels
            sgn = np.sign(nrm[0])
            xx = cen[0] + sgn * 0.05
            for zc, col in ((hz - 1.4, P["warm4"]), (-hz + 1.4, P["accent1"])):   # side marker lights
                sc.poly([v(xx, y1 - 3.4, zc - 0.9), v(xx, y1 - 3.4, zc + 0.9), v(xx, y1 - 1.6, zc + 0.9),
                         v(xx, y1 - 1.6, zc - 0.9)], flat(col), "marker", bias=60.0)
            sc.poly([v(xx, y1 - 2.2, -hz + 1), v(xx, y1 - 2.2, hz - 1), v(xx, y1 - 1.5, hz - 1),
                     v(xx, y1 - 1.5, -hz + 1)], flat(S["trim"]), "trim", bias=59.0)
            for zd in S["doors"]:                                 # door seams and handles
                sc.line(v(xx, y0 + 0.7, zd), v(xx, y1 - 0.2, zd), R[0], "body")
                sc.decal(v(xx, y1 - 2.9, zd - 1.6), nrm, R[3], "body", min_face=-1)
            sc.line(v(xx, y0 + 0.9, -hz + 2.0), v(xx, y0 + 0.9, hz - 2.0), R[0], "body")   # sill
            for sz in (-1, 1):
                cz = sz * WH
                arch = ring(3.1, cz, 4.1, xx + sgn * 0.05, n=10, a0=0.0, a1=np.pi, close=False)
                arch = [v(xx + sgn * 0.05, y0 - 0.5, cz + 4.1)] + arch + [v(xx + sgn * 0.05, y0 - 0.5, cz - 4.1)]
                sc.poly(arch, flat(P["night1"]), "arch", bias=60.5)                   # wheel arch
                sc.poly(ring(3.1, cz, 3.1, xx + sgn * 0.1), flat(P["night0"]), "tyre", bias=61.0)
                sc.poly(ring(3.1, cz, 1.9, xx + sgn * 0.2, n=12), flat(P["metal2"]), "hub", bias=62.0)
                sc.poly(ring(3.1, cz, 0.8, xx + sgn * 0.3, n=8), flat(P["night1"]), "hubc", bias=63.0)
                sc.decal(v(xx + sgn * 0.3, 3.1 + 1.3, cz - sgn * 0.0 - 1.0), nrm, P["metal4"], "hub", min_face=-1)
                for a in (0.6, 2.7, 4.8):                         # rim spokes
                    sc.decal(v(xx + sgn * 0.3, 3.1 + 1.35 * np.sin(a), cz + 1.35 * np.cos(a)), nrm,
                             P["night1"], "hub", min_face=-1)
            if S.get("logo"):                                     # van: company logo on the side
                lz, ly = -hz * 0.42, (y0 + y1) / 2 + 1.6
                sc.poly(ring(ly, lz, 2.7, xx + sgn * 0.1, n=14), flat(P["gang1"]), "logo", bias=61.0)
                sc.poly(ring(ly, lz, 1.7, xx + sgn * 0.15, n=12), flat(R[3]), "logo", bias=61.5)
                sc.poly([v(xx + sgn * 0.2, ly - 1.0, lz - 1.6), v(xx + sgn * 0.2, ly - 1.0, lz + 0.4),
                         v(xx + sgn * 0.2, ly + 1.0, lz + 1.6), v(xx + sgn * 0.2, ly + 1.0, lz - 0.4)],
                        flat(P["gang0"]), "logo", bias=62.0)                         # a slanted bolt
                sc.line(v(xx, ly - 3.6, lz - 4.0), v(xx, ly - 3.6, lz + 4.0), P["gang1"], "body")

    bottom = box_pts(-hx, hx, -hz, hz, y0)
    top = box_pts(-hx, hx, -hz, hz, y1)
    if S.get("van"):
        top = box_pts(-hx, hx, -hz, hz - 2.0, y1)            # a slightly sloped van nose
    prism(sc, bottom, top, R, "body", 0.0, body_hook)
    # cabin
    c0, c1 = S["cab"]
    z0, z1 = S["cab_z"]
    ins = S["inset"]
    cb = box_pts(-hx + 0.6, hx - 0.6, z0, z1, c0)
    ct = box_pts(-hx + ins, hx - ins, z0 + 2.5, z1 - 3.5, c1)

    def cab_hook(kind_, pts, nrm):
        if kind_ == "top":
            return
        cen = sum(pts) / 4
        g = [cen + (p - cen) * 0.78 for p in pts]
        col = GLASS[1] if nrm[2] > -0.5 else GLASS[0]
        if abs(nrm[0]) > 0.9:                                   # side windows: split by the B pillar
            a, b, c, d_ = g
            m0, m1 = a + (b - a) * 0.47, d_ + (c - d_) * 0.47
            n0, n1 = a + (b - a) * 0.55, d_ + (c - d_) * 0.55
            glass(sc, [a, m0, m1, d_], nrm, col, GLASS[2], P["metal4"])
            glass(sc, [n0, b, c, n1], nrm, col, GLASS[2], P["metal4"])
        else:
            glass(sc, g, nrm, col, GLASS[2], P["metal4"])
    if S.get("van"):
        # the van: windscreen at the front of the tall body, side window strip
        face_n = v(0, 0.3, 1)
        if sc.facing_amount(face_n) > 0.02:
            glass(sc, [v(-hx + 1, y1 - 7, hz + 0.05), v(hx - 1, y1 - 7, hz + 0.05),
                       v(hx - 1, y1 - 1.5, hz - 1.9), v(-hx + 1, y1 - 1.5, hz - 1.9)], face_n, GLASS[1], GLASS[2], P["metal4"])
        for sx in (-1, 1):
            n_side = v(sx, 0, 0)
            if sc.facing_amount(n_side) > 0.02:
                xx = sx * (hx + 0.05)
                glass(sc, [v(xx, y1 - 7, 8), v(xx, y1 - 7, hz - 2), v(xx, y1 - 2, hz - 2), v(xx, y1 - 2, 8)],
                      n_side, GLASS[1], GLASS[2], P["metal4"])
                sc.poly([v(xx, 9.0, -hz + 2), v(xx, 9.0, 4), v(xx, 10.0, 4), v(xx, 10.0, -hz + 2)],
                        flat(P["blue1"]), "stripe", bias=81.0)
        prism(sc, cb, ct, R, "cabin", 40.0)
        rb = box_pts(-hx + 2.0, hx - 2.0, -hz + 3.0, hz - 8.0, c1)          # roof rack rails
        for sx in (-1, 1):
            xr = sx * (hx - 2.2)
            sc.line(v(xr, c1 + 0.6, -hz + 3.0), v(xr, c1 + 0.6, hz - 8.0), P["metal1"], "cabin", normal=v(0, 1, 0), min_face=-1)
    else:
        prism(sc, cb, ct, R, "cabin", 40.0, cab_hook)
    if S.get("sign"):                                          # taxi roof sign: a lit box with lettering
        zc = (z0 + 2.5 + z1 - 3.5) / 2
        sb = box_pts(-3.8, 3.8, zc - 1.8, zc + 1.8, c1)
        st = box_pts(-3.8, 3.8, zc - 1.8, zc + 1.8, c1 + 3.0)

        def sign_hook(kind_, pts, nrm):
            if kind_ == "top" or abs(nrm[2]) < 0.9:
                return
            zz = sum(pts)[2] / 4 + np.sign(nrm[2]) * 0.05
            sc.poly([v(-3.3, c1 + 0.9, zz), v(3.3, c1 + 0.9, zz), v(3.3, c1 + 2.3, zz), v(-3.3, c1 + 2.3, zz)],
                    flat(P["pink3"]), "sign", bias=91.0)
            for k in range(4):                                  # four letter blocks: T A X I
                xl = -2.7 + k * 1.8
                sc.line(v(xl, c1 + 1.5, zz), v(xl + 0.7, c1 + 1.5, zz), P["pink1"], "sign")
                sc.decal(v(xl + 0.35, c1 + 1.1, zz), nrm, P["pink1"], "sign", min_face=-1)
        prism(sc, sb, st, [P["pink1"], P["pink2"], P["pink2"], P["pink3"]], "sign", 90.0, sign_hook)
    if S.get("spoiler"):                                       # sedan: rear wing on two thin struts
        zs = -hz + 2.2
        sb = 85.0 if sc.facing_amount(v(0, 0, -1)) > 0 else 30.0     # in front of the rear window seen from behind
        for sx in (-1, 1):
            xs = sx * (hx - 3.2)
            prism(sc, box_pts(xs - 0.4, xs + 0.4, zs - 0.4, zs + 0.4, y1), box_pts(xs - 0.4, xs + 0.4, zs - 0.4, zs + 0.4, y1 + 2.8),
                  [P["night0"], P["night1"], P["night1"], P["night1"]], "strut", sb)
        prism(sc, box_pts(-hx + 0.2, hx - 0.2, zs - 2.6, zs + 1.8, y1 + 2.8), box_pts(-hx + 0.2, hx - 0.2, zs - 2.9, zs + 1.4, y1 + 3.5),
              [P["night2"], P["night3"], P["night4"], P["night4"]], "spoiler", sb + 1.0)
        if sc.facing_amount(v(0, 0, -1)) > -0.3:              # neon trim along the wing's trailing edge
            zt = zs - 2.95
            sc.poly([v(-hx + 0.4, y1 + 2.8, zt), v(hx - 0.4, y1 + 2.8, zt), v(hx - 0.4, y1 + 3.4, zt), v(-hx + 0.4, y1 + 3.4, zt)],
                    flat(S["trim"]), "spoiler", bias=sb + 2.0)
    img = sc.render()
    c = Canvas(96, 64)
    c.a = img
    c.outline()
    a = c.a
    rows = np.nonzero(a[..., 3].any(1))[0]
    dy = 58 - rows.max()
    if dy:
        out = np.zeros_like(a)
        if dy > 0:
            out[dy:] = a[:-dy]
        else:
            out[:dy] = a[-dy:]
        a = out
    return a


def build():
    return {"car_%s_%s" % (k, d): car(k, d) for k in spec.CITY_CARS for d in DIRS}
