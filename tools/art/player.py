"""Generate every player asset of docs/ASSETS.md 5.1 into assets/fix/player/ and the contact sheet
docs/previews/player.png.   Run from the repo root:  python3 -m tools.art.player

Files: player_<anim>_<dir>.png (64x64 cells, one horizontal strip), weapon_pistol/_shotgun_<dir>.png
(32x16 cells, 2 frames: rest, recoil), portrait_player.png (64x64), player_ref.png (256x256),
and player_anchors.json (pixel positions of both hands per frame, for the engine; weapon grip)."""
import json, math, os, sys
import numpy as np
from tools.pixgen import sheet
from tools.pixgen.palette import P
from tools.art.player_render import Scene, vdir, rot_x
from tools.art import player_rig as rig
from tools.art.player_anims import ANIMS, idle, katana_light1, hammer_light1

GROUP = "player"
CELL = 64
SCALE = 1.08                 # model units -> px, figure ~45 px high (A1)
FEET_ROW = 58                # feet anchor (art rules 2)
DIRS = sheet.DIRS
WGRIP = (16, 8)              # weapon_* sprites: the grip (hand) pixel


def render(p, d, oy, w=CELL, h=CELL, ox=32, scale=SCALE):
    if isinstance(p["offset"], dict):        # per-direction placement (e.g. a body lying down)
        p = dict(p, offset=p["offset"].get(d, (0.0, 0.0, 0.0)))
    if isinstance(p["fall"], dict):
        p = dict(p, fall=p["fall"].get(d))
    sc = Scene(w, h, ox, oy, scale, d, rig.make_xform(p))
    J = rig.draw(sc, p)
    img = sc.finish()
    anc = {"L": list(sc.pixel(J["handL"])), "R": list(sc.pixel(J["handR"]))}
    return img, anc


def lowest_row(img):
    return int(np.nonzero(img[..., 3])[0].max())


def feet_origin(d):
    """Per direction: the origin row that puts the idle feet exactly on FEET_ROW."""
    p = idle()[0]
    img, _ = render(p, d, FEET_ROW)
    return FEET_ROW + (FEET_ROW - lowest_row(img))


# ---- weapons --------------------------------------------------------------------------------
def gun(sc, kind, recoil):
    """Pistol / shotgun in local space: grip at the origin, barrel along +z."""
    body = sc.add_part((P["night1"], P["night2"], P["night3"]), "gun")
    steel = sc.add_part((P["metal0"], P["metal1"], P["metal2"], P["metal3"]), "gun")
    light = sc.add_part((P["accent1"],), "gun", flat=0)
    R = rot_x(-14 if recoil else 0)
    back = np.array([0, 0.3, -1.6]) if recoil else np.zeros(3)
    def T(v): return R @ np.array(v, float) + back
    ax = (T([1, 0, 0]) - T([0, 0, 0]), T([0, 1, 0]) - T([0, 0, 0]), T([0, 0, 1]) - T([0, 0, 0]))
    if kind == "pistol":
        sc.box(T([0, -1.6, -0.6]), ax, (0.9, 2.2, 1.0), body)            # grip
        sc.box(T([0, 1.1, 2.6]), ax, (1.0, 1.1, 4.6), steel)              # slide
        sc.box(T([0, -0.2, 2.2]), ax, (0.8, 0.5, 3.0), body)              # frame
        sc.box(T([0, 1.9, 0.0]), ax, (0.5, 0.35, 1.2), light)             # sight light
    else:
        sc.box(T([0, -1.2, -0.4]), ax, (0.9, 1.9, 1.0), body)             # grip
        sc.box(T([0, 0.0, -4.4]), ax, (0.9, 1.5, 3.2), body)              # stock
        sc.box(T([0, 1.1, 6.0]), ax, (0.9, 0.9, 8.6), steel)              # barrel
        sc.box(T([0, -0.4, 7.0]), ax, (1.1, 0.8, 2.8), body)              # pump
        sc.box(T([0, 1.1, 0.8]), ax, (1.0, 1.2, 2.2), steel)              # receiver
        sc.box(T([0, 2.2, 2.0]), ax, (0.45, 0.35, 1.2), light)


def render_gun(kind, d, recoil, w=32, h=16, ox=WGRIP[0], oy=WGRIP[1], scale=1.0):
    sc = Scene(w, h, ox, oy, scale, d)
    gun(sc, kind, recoil)
    return sc.finish(ink_depth=2.5)


# ---- portrait and reference sheet ---------------------------------------------------------------
def portrait():
    p = rig.pose(head_yaw=-4, head_pitch=-2, handR=(6, 19, 2), weapon=None)
    sc = Scene(64, 64, 32, 166, 4.0, 16.0, rig.make_xform(p))
    J = rig.draw(sc, p, detail=True)
    img = sc.finish(ink_depth=1.2)
    # neon rim light from the city on the right edge (pink, like the concept art's rim)
    op = img[..., 3] > 0
    ink = op & np.all(img[..., :3] == P["night0"], -1)
    rim = np.zeros_like(op)
    rim[:, :-2] = op[:, :-2] & ~ink[:, :-2] & ink[:, 1:-1] & ~op[:, 2:]
    img[rim, :3] = P["pink2"]
    return img


def ref_sheet(origins, por, pistol, shotgun):
    out = np.zeros((256, 256, 4), dtype=np.uint8)
    def paste(img, x, y):
        h, w = img.shape[:2]
        m = img[..., 3] > 0
        out[y:y + h, x:x + w][m] = img[m]
    p = idle()[0]
    for i, d in enumerate(DIRS):            # turnaround S, SE, E, NE, N at 2x
        img, _ = render(p, d, 120, w=51, h=128, ox=25, scale=SCALE * 1.9)
        paste(img, i * 51, 2)
    paste(por, 2, 134)
    ks = katana_light1()[1]
    img, _ = render(ks, "se", origins["se"]); paste(img, 66, 130)
    hs = hammer_light1()[3]
    img, _ = render(hs, "se", origins["se"]); paste(img, 128, 130)
    paste(pistol, 196, 140); paste(shotgun, 196, 162)
    cols = [P[k] for k in ("night0", "night1", "night2", "night3", "night4", "metal0", "metal1", "metal2",
                           "metal3", "metal4", "accent0", "accent1", "warm0", "warm1", "warm2", "pink2")]
    for i, c in enumerate(cols):            # the player's 16 colours
        x, y = 4 + (i % 8) * 31, 206 + (i // 8) * 25
        out[y:y + 21, x:x + 27, :3] = c; out[y:y + 21, x:x + 27, 3] = 255
        out[y - 1:y + 22, x - 1, :3] = P["night0"]; out[y - 1:y + 22, x - 1, 3] = 255
    return out


# ---- main ------------------------------------------------------------------------------------
def main(quiet=False):
    origins = {d: feet_origin(d) for d in DIRS}
    anchors = {"weapon_grip": list(WGRIP), "feet_row": FEET_ROW, "cell": CELL,
               "note": "hand pixels per frame inside each 64x64 cell; 'gun' = where weapon_* grip goes"}
    rows, written = [], []
    for name, (fn, dirs) in ANIMS.items():
        poses = fn()
        anchors[name] = {}
        row = []
        for d in (dirs or DIRS):
            frames, anc = [], []
            for p in poses:
                img, a = render(p, d, origins[d])
                frames.append(img)
                a["gun"] = a["L"] if name == "player_shoot" else a["R"]
                anc.append(a)
            strip = sheet.strip(frames)
            written.append(sheet.save(GROUP, "%s_%s" % (name, d), strip, cell=(CELL, CELL)))
            anchors[name][d] = anc
            row.append(strip)
        rows.append(row)
    guns = {}
    for kind in ("pistol", "shotgun"):
        row = []
        for d in DIRS:
            strip = sheet.strip([render_gun(kind, d, False), render_gun(kind, d, True)])
            written.append(sheet.save(GROUP, "weapon_%s_%s" % (kind, d), strip, cell=(32, 16)))
            row.append(strip)
            if d == "e": guns[kind] = strip[:, :32]
        rows.append(row)
    por = portrait()
    written.append(sheet.save(GROUP, "portrait_player", por))
    ref = ref_sheet(origins, por, guns["pistol"], guns["shotgun"])
    written.append(sheet.save(GROUP, "player_ref", ref))
    with open(os.path.join(sheet.FIX, GROUP, "player_anchors.json"), "w") as f:
        json.dump(anchors, f, indent=1, sort_keys=True)
    rows.insert(0, [ref, por])
    pv = sheet.preview(GROUP, rows, scale=3)
    if not quiet:
        print("wrote %d images + player_anchors.json, preview %s" % (len(written), pv))
    return written


if __name__ == "__main__":
    main()
