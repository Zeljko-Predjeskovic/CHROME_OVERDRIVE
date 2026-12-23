"""Enemy art for CHROME//OVERDRIVE (docs/ASSETS.md 5.2), drawn by code at final size.

    python3 -m tools.art.enemy            # writes assets/fix/enemy/*.png and docs/previews/enemy.png

Street Punk, Gunslinger, Shield bearer and Razor share one parametric humanoid skeleton
(enemy_body.Body + enemy_anims poses); the Machine Division drone has its own rig (enemy_drone)."""
import sys
import numpy as np
from tools.pixgen.palette import P
from tools.pixgen.draw import Canvas
from tools.pixgen import sheet
from .enemy_rig import Scene, Mat
from .enemy_body import Body, Look, build as build_body
from . import enemy_anims as A
from . import enemy_drone

GROUP = "enemy"
ALL5 = ("s", "se", "e", "ne", "n")
DEATH_DIRS = ("s", "e")

N = lambda i: P["night%d" % i]
M = lambda i: P["metal%d" % i]
K = lambda i: P["pink%d" % i]
W = lambda i: P["warm%d" % i]
GA = lambda i: P["gang%d" % i]
AC = lambda i: P["accent%d" % i]

# ---- looks ----------------------------------------------------------------------------------------
SKIN = Mat(W(2), W(3), W(4), sel=W(1))
PUNK = Look(
    skin=SKIN, head=SKIN, neck=SKIN, upper_arm=SKIN, fore_arm=SKIN, hands=SKIN,
    pants=Mat(N(1), N(2), N(4)), boots=Mat(N(1), N(2), N(4)),
    torso=Mat(N(2), N(3), N(4), rim=K(2)), belt=Mat(N(1), N(1), N(2)), buckle=GA(1),
    bracer=Mat(N(1), N(2), N(4)), armband=Mat(GA(0), GA(1), GA(1)),
    hair="mohawk", hair_mat=Mat(K(1), K(2), K(3), sel=K(1)), face="punk", mouth=W(1), warpaint=K(1),
    vest_open=True, back_patch=GA(1),
    torso_decals=[((-2.6, 10.5, 2.7), M(4)), ((2.6, 10.5, 2.7), M(4)), ((-3.2, 6.5, 2.6), GA(1)),
                  ((-3.4, 7.5, 2.6), GA(0))],
    weapon="knife", grip=Mat(N(1), N(2), N(3)), guard=Mat(GA(0), GA(0), GA(1)),
    blade=Mat(M(3), M(3), M(4), sel=M(3)),
)

GUN = Look(
    skin=SKIN, head=SKIN, neck=Mat(N(1), N(2), N(3)), hands=Mat(N(1), N(2), N(3)),
    coat=Mat(N(1), N(2), N(3), rim=K(1)), torso=Mat(N(1), N(2), N(3), rim=K(1)),
    upper_arm=Mat(N(1), N(2), N(3)), fore_arm=Mat(N(1), N(2), N(3)),
    pants=Mat(N(1), N(2), N(3)), boots=Mat(W(0), W(1), W(2)),
    belt=Mat(W(0), W(0), W(1)), buckle=GA(1), collar=Mat(GA(0), GA(0), GA(1)),
    armband=Mat(K(1), K(1), K(2)),
    hat=True, hat_mat=None, hat_band=GA(1),
    face="bandana", goggle=K(2), goggle_dark=N(0), bandana=GA(1), bandana_dark=GA(0),
    torso_decals=[((1.2, 9.5, 2.7), GA(1)), ((1.2, 8.5, 2.7), GA(1)), ((1.2, 7.5, 2.7), GA(1)),
                  ((1.2, 6.5, 2.7), GA(1)), ((2.8, 10.5, 2.7), K(2))],
    back_patch=GA(1),
    weapon="pistol", gun=Mat(M(1), M(2), M(3)), gun_hi=M(3), grip=Mat(W(0), W(1), W(1)),
)
GUN.hat = Mat(W(0), W(1), W(2))

SHIELD = Look(
    skin=Mat(N(1), N(2), N(3)), head=Mat(N(1), N(2), N(3)), neck=Mat(N(1), N(2), N(3)),
    upper_arm=Mat(N(1), N(2), N(3)), fore_arm=Mat(N(2), M(0), M(1)),
    hands=Mat(N(1), N(2), N(3)), pants=Mat(N(1), N(2), N(3)), boots=Mat(N(1), N(2), M(0)),
    torso=Mat(N(2), N(3), M(0), rim=K(1)), belt=Mat(N(1), N(1), N(2)), buckle=GA(1),
    shoulder_mat=Mat(N(2), M(0), M(1), rim=K(1)), shoulder_r=2.6, kneepad=Mat(N(2), M(0), M(1)),
    face="none", helmet=Mat(N(2), M(0), M(1), rim=K(1)), visor=AC(1), visor_dark=AC(0), visor_hi=K(3),
    helmet_trim=GA(1),
    torso_decals=[((0, 10.5, 2.7), AC(1)), ((-1, 10.5, 2.6), AC(0)), ((1, 10.5, 2.6), AC(0)),
                  ((-2.8, 6.0, 2.6), GA(1))],
    weapon="baton", grip=Mat(N(1), N(1), N(2)), baton=Mat(N(1), M(0), M(1)), baton_tip=K(3),
    shield=True, shield_body=Mat(N(1), N(2), N(3), rim=K(2)), shield_face=Mat(M(0), M(0), M(0), flat=True),
    shield_window=Mat(N(1), N(1), N(1), flat=True), tri_outer=Mat(AC(1), AC(1), AC(1), flat=True),
    tri_inner=Mat(AC(0), AC(0), AC(0), flat=True), tri_mark=K(3), shield_rim=K(2), shield_strap=GA(1),
)

CHROME = Mat(N(1), N(2), M(2))
RAZOR = Look(
    skin=CHROME, head=Mat(N(2), M(1), M(3)), neck=CHROME, upper_arm=CHROME, fore_arm=CHROME,
    hands=Mat(N(1), N(2), M(2)), pants=Mat(N(1), N(2), N(4)), boots=Mat(N(1), N(2), M(2)),
    torso=Mat(N(1), N(2), M(2), rim=K(2)), belt=Mat(AC(0), AC(0), AC(1)), buckle=M(4),
    shoulder_mat=Mat(AC(0), AC(1), K(3), rim=K(2), sel=N(1)), shoulder_r=2.9,
    hair="mohawk", hair_mat=Mat(K(1), K(2), K(3), sel=K(1)),
    face="chrome", visor=AC(1), visor_hi=K(3), plate_seam=N(2),
    torso_decals=[((0, 11.0, 2.7), AC(1)), ((0, 9.5, 2.8), N(1)), ((-1.5, 8.0, 2.8), M(3)),
                  ((1.5, 8.0, 2.8), M(3)), ((0, 6.0, 2.8), N(1)), ((-2.6, 5.0, 2.7), AC(1))],
    back_patch=AC(1),
    weapon="katana", grip=Mat(N(1), AC(0), AC(0)), guard=Mat(AC(0), AC(1), AC(1)),
    blade=Mat(M(2), M(3), M(4), sel=M(2)), blade_hi=M(4),
)

# ---- what to build: (file suffix, pose list, directions) --------------------------------------------
def punk_set():
    return [("idle", A.idle("knife")), ("run", A.run("knife")), ("attack", A.knife_attack()),
            ("hit", A.hit("knife")), ("stagger", A.stagger("knife")), ("death", A.death("knife"))]


def gunslinger_set():
    return [("idle", A.idle("pistol")), ("run", A.run("pistol")), ("aim", A.aim()), ("shoot", A.shoot()),
            ("hack", A.hack()), ("hit", A.hit("pistol")), ("stagger", A.stagger("pistol")),
            ("death", A.death("pistol"))]


def shield_set():
    return [("idle", A.idle("shield")), ("run", A.run("shield")), ("attack", A.shield_attack()),
            ("hit", A.hit("shield")), ("stagger", A.stagger("shield")), ("death", A.death("shield")),
            ("block", A.shield_block())]


def razor_set():
    return [("idle", A.idle("katana")), ("run", A.run("katana")), ("dash", A.dash()),
            ("katana_light1", A.light1()), ("katana_light2", A.light2()), ("katana_light3", A.light3()),
            ("katana_heavy", A.heavy()), ("guard", A.guard()), ("parry", A.parry()),
            ("hit", A.hit("katana")), ("stagger", A.stagger("katana")), ("death", A.death("katana")),
            ("od", A.overdrive())]


TYPES = [
    ("punk", PUNK, 1.0, punk_set),
    ("gunslinger", GUN, 1.0, gunslinger_set),
    ("shield", SHIELD, 1.02, shield_set),
    ("razor", RAZOR, 1.04, razor_set),
]


# ---- rendering ------------------------------------------------------------------------------------
def render(look, scale, pose, d, dy=0):
    body = Body(scale)
    sc = Scene(d, scale=scale)
    build_body(sc, body, pose, look)
    c = Canvas(64, 64)
    c.a = sc.render()
    c.outline()
    if dy:
        c.a = shift(c.a, dy)
    return c.a


def shift(a, dy):
    out = np.zeros_like(a)
    if dy > 0:
        out[dy:] = a[:-dy]
    elif dy < 0:
        out[:dy] = a[-dy:]
    else:
        out[:] = a
    return out


def lowest_row(a):
    rows = np.nonzero(a[..., 3].any(1))[0]
    return int(rows.max())


def anchors(look, scale, idle_pose):
    """Per-direction vertical correction so the idle feet touch row 58 (the near foot of a
    side view sits lower on screen; the whole direction moves by the same amount)."""
    return {d: 58 - lowest_row(render(look, scale, idle_pose, d)) for d in ALL5}


def build_type(prefix, look, scale, setfn, out):
    sets = setfn()
    anc = anchors(look, scale, sets[0][1][0])
    frames = {}
    for name, poses in sets:
        dirs = DEATH_DIRS if name == "death" else ALL5
        for d in dirs:
            cells = [render(look, scale, p, d, anc[d]) for p in poses]
            strip = sheet.strip(cells)
            out.append(("%s_%s_%s" % (prefix, name, d), strip, (64, 64)))
            frames[(name, d)] = cells
    return frames


def ref_sheet(prefix, frames, palette_cols):
    """256x256 reference: S and E idle at 2x, the 5 directions at 1x, colour swatches."""
    img = np.zeros((256, 256, 4), dtype=np.uint8)
    def put(a, x, y, s=1):
        if s > 1:
            a = a.repeat(s, 0).repeat(s, 1)
        h, w = a.shape[:2]
        m = a[..., 3] > 0
        img[y:y + h, x:x + w][m] = a[m]
    s0 = frames[("idle", "s")][0]; e0 = frames[("idle", "e")][0]
    put(s0[:, 6:58], 2, 0, 2)          # 104 px wide at 2x
    put(e0[:, 6:58], 128 + 22, 0, 2)
    for i, d in enumerate(ALL5):
        put(frames[("idle", d)][0][8:, 6:57], 1 + i * 51, 130)
    # key poses at 1x: first attack frame (wind-up) and the hit frame
    keys = [k for k in ("attack", "katana_light1", "shoot", "block", "katana_heavy", "aim", "hack", "od")
            if (k, "s") in frames][:4]
    for x, k in enumerate(keys):
        fr = frames[(k, "s")]
        put(fr[min(len(fr) - 1, 2 if k == "attack" else 0)][8:, 6:58], 1 + x * 64, 188)
    for i, c in enumerate(palette_cols):
        y0 = 248; x0 = 2 + i * 16
        img[y0:y0 + 5, x0:x0 + 14, :3] = c; img[y0:y0 + 5, x0:x0 + 14, 3] = 255
    return img


def colours_of(arrs):
    cols = set()
    for a in arrs:
        cols |= {tuple(int(v) for v in c) for c in a[a[..., 3] > 0][:, :3]}
    return sorted(cols, key=lambda c: sum(c))


def build(preview=True, only=None):
    out = []          # (name, image, cell)
    rows = []
    for prefix, look, scale, setfn in TYPES:
        if only and prefix not in only:
            continue
        start = len(out)
        frames = build_type(prefix, look, scale, setfn, out)
        cols = colours_of([o[1] for o in out[start:]])
        out.append((prefix + "_ref", ref_sheet(prefix, frames, cols), None))
        # preview rows: one row per animation with all its directions
        for name, _ in setfn():
            dirs = DEATH_DIRS if name == "death" else ALL5
            rows.append([o[1] for o in out[start:] if any(o[0] == "%s_%s_%s" % (prefix, name, d) for d in dirs)])
        rows.append([out[-1][1]])
    if not only or "drone" in only:
        start = len(out)
        enemy_drone.build(out)
        for name in ("fly", "shoot", "low", "hit", "death"):
            rows.append([o[1] for o in out[start:] if o[0].startswith("drone_" + name + "_")])
        rows.append([o[1] for o in out[start:] if o[0] == "drone_ref"])
        start = len(out)
        enemy_drone.build_mini(out)                       # B20 (A30): the swarm's mini drone
        rows.append([o[1] for o in out[start:]])
    for name, img, cell in out:
        sheet.save(GROUP, name, img, cell=cell)
    if preview and not only:
        sheet.preview(GROUP, rows, scale=3)
    return out, rows


if __name__ == "__main__":
    only = sys.argv[1:] or None
    res, _ = build(preview=True, only=only)
    print("%d files" % len(res))
