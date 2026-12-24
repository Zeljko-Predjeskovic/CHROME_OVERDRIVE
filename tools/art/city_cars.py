"""B23 cars of the open city (docs/CITY_SPEC.md C35): car_a compact cab, car_b van, car_c sleek sedan.
96 x 64 cells, 1 frame per direction (s, se, e, ne, n; the engine mirrors the rest), wheels on row 58.

Built with the enemy rig's projection (enemy_rig.Scene: the same isometric camera as the figures):
a car is a few prisms (lower body, cabin) whose faces are flat polygons shaded by their normal
(light from the top left, A5), wheels as dark discs, head- and taillights as bright quads on the
end faces, then the 1-px navy outline. Local space: x right, y up, z forward (the driving direction)."""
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
              L=34.0, Wd=15.0, body=(2.6, 9.0), cab=(9.0, 15.0), cab_z=(-9.0, 7.0), inset=1.6),
    "b": dict(ramp=[P["metal1"], P["metal2"], P["metal3"], P["metal4"]], trim=P["blue1"], sign=None,
              L=40.0, Wd=16.0, body=(2.6, 18.0), cab=(18.0, 20.0), cab_z=(-19.0, 13.0), inset=0.8, van=True),
    "c": dict(ramp=[P["night1"], P["night2"], P["night3"], P["night4"]], trim=P["pink2"], sign=None,
              L=44.0, Wd=16.0, body=(2.4, 7.6), cab=(7.6, 12.6), cab_z=(-11.0, 6.0), inset=2.2),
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


def car(kind, d):
    S = CARS[kind]
    sc = Scene(d, w=96, h=64, origin=(48.5, 58.0), scale=SCALE)
    L, Wd = S["L"], S["Wd"]
    hx, hz = Wd / 2, L / 2
    y0, y1 = S["body"]
    # wheels first (the body hides their tops): dark tyres as boxes
    for sx in (-1, 1):
        for sz in (-1, 1):
            cz = sz * (hz - 6.0)
            xa, xb = (-hx - 0.3, -hx + 1.8) if sx < 0 else (hx - 1.8, hx + 0.3)
            prism(sc, box_pts(xa, xb, cz - 3.4, cz + 3.4, 0.0), box_pts(xa, xb, cz - 3.4, cz + 3.4, 6.2),
                  [P["night0"], P["night1"], P["night1"], P["night1"]], "wheel", -40.0)

    def body_hook(kind_, pts, nrm):
        X, D = sc.ground(nrm)
        if kind_ == "top":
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
        elif abs(nrm[0]) > 0.9:                                   # side: trim line and the wheel arches
            xx = cen[0] + np.sign(nrm[0]) * 0.05
            for zc, col in ((hz - 1.4, P["warm4"]), (-hz + 1.4, P["accent1"])):   # side marker lights
                sc.poly([v(xx, y1 - 3.4, zc - 0.9), v(xx, y1 - 3.4, zc + 0.9), v(xx, y1 - 1.6, zc + 0.9),
                         v(xx, y1 - 1.6, zc - 0.9)], flat(col), "marker", bias=60.0)
            sc.poly([v(xx, y1 - 2.2, -hz + 1), v(xx, y1 - 2.2, hz - 1), v(xx, y1 - 1.5, hz - 1),
                     v(xx, y1 - 1.5, -hz + 1)], flat(S["trim"]), "trim", bias=59.0)
            for sz in (-1, 1):                                    # hub discs on the near side
                cz = sz * (hz - 6.0)
                ring = [v(xx + np.sign(nrm[0]) * 0.1, 3.1 + 2.9 * np.sin(a), cz + 2.9 * np.cos(a))
                        for a in np.linspace(0, 2 * np.pi, 14, endpoint=False)]
                sc.poly(ring, flat(P["night0"]), "tyre", bias=61.0)
                hub = [v(xx + np.sign(nrm[0]) * 0.2, 3.1 + 1.2 * np.sin(a), cz + 1.2 * np.cos(a))
                       for a in np.linspace(0, 2 * np.pi, 10, endpoint=False)]
                sc.poly(hub, flat(P["metal2"]), "hub", bias=62.0)

    bottom = box_pts(-hx, hx, -hz, hz, y0)
    top = box_pts(-hx, hx, -hz, hz, y1)
    if S.get("van"):
        top = box_pts(-hx, hx, -hz, hz - 2.0, y1)            # a slightly sloped van nose
    prism(sc, bottom, top, S["ramp"], "body", 0.0, body_hook)
    # cabin
    c0, c1 = S["cab"]
    z0, z1 = S["cab_z"]
    ins = S["inset"]
    cb = box_pts(-hx + 0.6, hx - 0.6, z0, z1, c0)
    ct = box_pts(-hx + ins, hx - ins, z0 + 2.5, z1 - 3.5, c1)

    def cab_hook(kind_, pts, nrm):
        if kind_ == "top":
            return
        # glass inset on each cabin face, pillars stay body colour
        cen = sum(pts) / 4
        g = [cen + (p - cen) * 0.78 for p in pts]
        sc.poly(g, flat(GLASS[1] if nrm[2] > -0.5 else GLASS[0]), "glass", bias=80.0)
        a, b = g[3], g[2]
        sc.line(a + (b - a) * 0.15, a + (b - a) * 0.45, GLASS[2], "glass")       # reflection streak
    if S.get("van"):
        # the van: windscreen at the front of the tall body, side window strip
        zz = hz - 1.0
        for face_n, q in ((v(0, 0.3, 1), [v(-hx + 1, y1 - 7, hz + 0.05), v(hx - 1, y1 - 7, hz + 0.05),
                                           v(hx - 1, y1 - 1.5, hz - 1.9), v(-hx + 1, y1 - 1.5, hz - 1.9)]),):
            if sc.facing_amount(face_n) > 0.02:
                sc.poly(q, flat(GLASS[1]), "glass", bias=80.0)
        for sx in (-1, 1):
            n_side = v(sx, 0, 0)
            if sc.facing_amount(n_side) > 0.02:
                xx = sx * (hx + 0.05)
                sc.poly([v(xx, y1 - 7, 8), v(xx, y1 - 7, hz - 2), v(xx, y1 - 2, hz - 2), v(xx, y1 - 2, 8)],
                        flat(GLASS[1]), "glass", bias=80.0)
                sc.poly([v(xx, 9.0, -hz + 2), v(xx, 9.0, 4), v(xx, 10.0, 4), v(xx, 10.0, -hz + 2)],
                        flat(P["blue1"]), "stripe", bias=81.0)
        prism(sc, cb, ct, S["ramp"], "cabin", 40.0)
    else:
        prism(sc, cb, ct, S["ramp"], "cabin", 40.0, cab_hook)
    if S.get("sign"):                                          # taxi roof sign
        sb = box_pts(-3.0, 3.0, -1.5, 1.5, c1)
        st = box_pts(-3.0, 3.0, -1.5, 1.5, c1 + 2.4)
        prism(sc, sb, st, [P["pink1"], P["pink2"], P["pink2"], P["pink3"]], "sign", 90.0)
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
