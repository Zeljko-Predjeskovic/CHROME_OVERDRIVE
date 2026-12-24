"""The converter: assets/hand/** (painted in the editor, wins, docs/EDITOR_SPEC.md D16),
assets/fix/** (final size) and assets/src/** (ChatGPT size) ->
assets/build/chrome.pak (format in pak.py) + assets/build/xmb/*.PNG.

Run from the repo root:  python3 -m tools.sprite_pack [--testdata] [--out PATH]   (or: make assets)"""
import os, sys
import numpy as np
from ..pixgen.png import read_png, write_png
from ..pixgen.palette import PALETTE, GROUPS, quantize

# floor sources keep only the asphalt tones: neon dots repeat every tile on the PSP (B19)
CALM = [tuple(int(h[i:i + 2], 16) for i in (1, 3, 5)) for g in ("night", "metal") for h in GROUPS[g]]
from . import spec, image, atlas, gpu, pak

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
FIX = os.path.join(ROOT, "assets", "fix")
HAND = os.path.join(ROOT, "assets", "hand")     # D16: hand-painted files win over fix and src
SRC = os.path.join(ROOT, "assets", "src")
OUT = os.path.join(ROOT, "assets", "build", "chrome.pak")
TESTDATA = os.path.join(os.path.dirname(__file__), "testdata", "fix")

T4_COLOURS = 15            # 16 CLUT entries, index 0 transparent
MASTER = list(PALETTE)     # T8: index 1 + palette index
FIGURE_H = {64: 46, 128: 104, 48: 34}   # target figure height of a src character in its cell (A1)

# VRAM order: what is on screen all the time first (gfx uploads pages in this order until VRAM is full)
PRIORITY = ("player", "punk", "gunslinger", "drone", "razor", "shield", "weapon", "fx", "tex", "icon",
            "hud", "minimap", "font", "portrait", "prop", "neon", "npc", "card", "shop", "miniboss", "boss",
            "logo", "title")


class Item(object):
    def __init__(self, name, dir, img, origin, path):
        self.name, self.dir, self.img, self.origin, self.path = name, dir, img, origin, path
        self.spec = spec.info(name)
        self.cell = cell_of(self.spec, img, name)
        self.n = img.shape[1] // self.cell[0]
        self.hands = None     # per frame (x, y) of the hand that holds a gun, from *_anchors.json

    def key(self):
        return (self.name.encode(), spec.DIR_ID[self.dir])


def cell_of(sp, img, name):
    """Cell of a strip: the docs/ASSETS.md cell when the file is a strip of it; known frame counts
    split the width; other character files are square cells; everything else is one image."""
    h, w = img.shape[:2]
    strip = sp.frames or name.startswith(spec.DIRECTIONAL) or name.startswith("fx_") or (sp.cell and w == sp.cell[0])
    if sp.cell and sp.cell[1] == h and w % sp.cell[0] == 0 and strip:
        return sp.cell
    if sp.frames and w % sp.frames == 0:
        return (w // sp.frames, h)
    if name.startswith(spec.DIRECTIONAL) and w % h == 0:
        return (h, h)
    return (w, h)


UI_FAMILY = ("icon", "hud", "minimap", "font", "portrait", "card", "shop", "logo")


def family(name):
    f = name.split("_")[0]
    f = "ui" if f in UI_FAMILY else f
    return "city_" + f if spec.is_city(name) else f      # B23: city art never shares a run page


def priority(name):
    if spec.is_city(name):                               # B23 (CITY_SPEC C80): city pages come last
        return len(PRIORITY) + 1 + spec.city_rank(name)
    f = family(name)
    return PRIORITY.index(f) if f in PRIORITY else len(PRIORITY)


# ------------------------------------------------------------------ colour

def quantize_fx(img):
    """Effects are white/grey, tinted by code (A11): luma, at most 15 grey levels."""
    out = np.zeros_like(img)
    on = img[..., 3] >= 128
    rgb = img[..., :3].astype(np.float64)
    g = np.round(rgb[..., 0] * 0.299 + rgb[..., 1] * 0.587 + rgb[..., 2] * 0.114).astype(np.int32)
    if len(np.unique(g[on])) > T4_COLOURS:
        g = np.round(np.round(g / 255.0 * 14) * 255.0 / 14).astype(np.int32)
    out[..., 0] = out[..., 1] = out[..., 2] = np.clip(g, 0, 255)
    out[..., 3] = 255
    out[~on] = 0
    return out


def quantize_item(img, sp):
    return quantize_fx(img) if sp.fx else quantize(img)


def limit_colours(img, n, warn=None):
    """At most n opaque colours: the most used stay, the rest go to the nearest kept one."""
    on = img[..., 3] > 0
    cols, counts = np.unique(img[on][:, :3], axis=0, return_counts=True)
    if len(cols) <= n:
        return img
    if warn:
        warn("%d colours > %d, merged the rarest" % (len(cols), n))
    keep = cols[np.argsort(-counts, kind="stable")[:n]].astype(np.int32)
    out = img.copy()
    px = out[on][:, :3].astype(np.int32)
    d = ((px[:, None, :] - keep[None, :, :]) ** 2).sum(-1)
    out[on, :3] = keep[d.argmin(1)].astype(np.uint8)
    return out


# ------------------------------------------------------------------ src -> final size

def convert_src(img, name, dir):
    """A ChatGPT-size image to the final strip of docs/ASSETS.md (cells x frames), quantized."""
    sp = spec.info(name)
    img = image.key_background(img)
    n = sp.frames or 1
    if sp.kind == "texture":
        cw, ch = sp.cell or (64, 64)
        out = image.area_resize(img, cw * n, ch)
        out[..., 3] = 255
        if n == 1:
            out = image.make_tileable(out)   # ChatGPT "seamless" textures are often not quite (A18)
        if name.startswith("tex_floor_"):    # B19: no neon specks on a repeating floor tile
            return quantize(out, CALM)
        return quantize(out)
    cw, ch = sp.cell or (64, 64)
    box = image.content_box(img)
    out = np.zeros((ch, cw * n, 4), dtype=np.uint8)
    if box is None:
        return out
    x0, y0, x1, y1 = box
    crop = img[y0:y1, x0:x1]
    segs = image.split_columns(crop, n)
    parts = []
    for (a, b) in segs:
        piece = crop[:, a:b]
        bb = image.content_box(piece) if b > a else None
        parts.append(piece[bb[1]:bb[3], bb[0]:bb[2]] if bb else None)
    mw = max(p.shape[1] for p in parts if p is not None)
    mh = max(p.shape[0] for p in parts if p is not None)
    feet = sp.anchor is not None and cw == ch and name.startswith(spec.DIRECTIONAL) and not name.startswith("weapon_")
    if feet:
        s = min(FIGURE_H.get(cw, int(cw * 0.72)) / float(mh), (cw - 2) / float(mw))
    else:
        s = min(cw / float(mw), ch / float(mh))
    for k, p in enumerate(parts):
        if p is None:
            continue
        w = max(1, int(round(p.shape[1] * s))); h = max(1, int(round(p.shape[0] * s)))
        small = image.area_resize(p, w, h)
        bb = image.content_box(small)
        if bb is None:
            continue
        if feet:
            ax, ay = sp.anchor
            fr = small[max(0, bb[3] - max(2, (bb[3] - bb[1]) // 10)):bb[3]]
            cols = np.where((fr[..., 3] > 0).any(0))[0]
            fc = (cols[0] + cols[-1] + 1) / 2.0
            ox, oy = int(round(ax - fc)), ay - (bb[3] - 1)
        elif name.startswith(("prop_", "neon_sign_")):
            ox, oy = (cw - w) // 2, ch - bb[3]
        else:
            ox, oy = (cw - w) // 2, (ch - h) // 2
        _blit(out, small, k * cw + ox, oy, k * cw, (k + 1) * cw)
    return quantize_item(out, sp)


def _blit(dst, src, x, y, xmin, xmax):
    h, w = src.shape[:2]
    for yy in range(h):
        ty = y + yy
        if ty < 0 or ty >= dst.shape[0]:
            continue
        for_x0, for_x1 = max(x, xmin), min(x + w, xmax)
        if for_x1 <= for_x0:
            continue
        row = src[yy, for_x0 - x:for_x1 - x]
        m = row[..., 3] > 0
        seg = dst[ty, for_x0:for_x1]
        seg[m] = row[m]


def convert_xmb(img, name):
    """EBOOT images: cover-crop to the fixed size, full colour (they are PNGs, not textures)."""
    w, h = spec.CELLS[name.upper()]
    img = image.key_background(img)
    H, W = img.shape[:2]
    s = max(w / float(W), h / float(H))
    cw, ch = int(round(w / s)), int(round(h / s))
    x0, y0 = (W - cw) // 2, (H - ch) // 2
    out = image.area_resize(img[y0:y0 + ch, x0:x0 + cw], w, h)
    out[..., 3] = 255
    return out


# ------------------------------------------------------------------ collect

def _scan(root):
    found = {}
    if not root or not os.path.isdir(root):
        return found
    for dp, dn, fn in os.walk(root):
        dn[:] = sorted(d for d in dn if not d.startswith("."))   # assets/hand/.trash: reverted edits
        for f in sorted(fn):
            if f.lower().endswith(".png"):
                found.setdefault(f[:-4], os.path.join(dp, f))
    return found


def _anchors(roots):
    """{name: {dir: [hand (x, y) per frame]}} from every *_anchors.json (the art writes them)."""
    import json
    out = {}
    for root in roots:
        if not root or not os.path.isdir(root):
            continue
        for dp, dn, fn in os.walk(root):
            dn[:] = sorted(d for d in dn if not d.startswith("."))
            for f in sorted(fn):
                if f.endswith("_anchors.json"):
                    with open(os.path.join(dp, f)) as fh:
                        data = json.load(fh)
                    for name, dirs in data.items():
                        if isinstance(dirs, dict):
                            for d, frames in dirs.items():
                                if isinstance(frames, list):
                                    out.setdefault(name, {}).setdefault(d, [tuple(fr["gun"]) if isinstance(fr, dict) and "gun" in fr else None for fr in frames])
    return out


def hand_root_for(fix_root):
    """assets/hand belongs to the real assets/fix; a test's own fix root gets no hand layer."""
    return HAND if fix_root and os.path.abspath(fix_root) == FIX else None


def size_problems(name, cell, n):
    """The docs/ASSETS.md size rules for a strip of n cells (shared with the editor's checks)."""
    sp = spec.info(name)
    out = []
    if sp.frames and n != sp.frames:
        out.append("%d frames, docs/ASSETS.md says %d" % (n, sp.frames))
    if sp.cell and tuple(cell) != tuple(sp.cell) and not name.startswith(("neon_sign_", "tex_")):
        out.append("cell %s, docs/ASSETS.md says %s" % (tuple(cell), tuple(sp.cell)))
    return out


def collect(fix_root=FIX, src_root=SRC, extra_fix=(), warn=None, xmb_out=None, hand_root="auto"):
    """Every packable image at final size. A hand/ file wins over a fix/ file wins over a src/ file
    with the same name (D16); extra_fix roots (test placeholders) come after fix. hand_root "auto" =
    assets/hand when fix_root is the real assets/fix."""
    warn = warn or (lambda m: None)
    if hand_root == "auto":
        hand_root = hand_root_for(fix_root)
    chosen = {}
    for origin, root in ([("hand", hand_root), ("fix", fix_root)] + [("fix", r) for r in extra_fix]
                         + [("src", src_root)]):
        for stem, path in _scan(root).items():
            chosen.setdefault(stem, (origin, path))
    hands = _anchors([hand_root, fix_root] + list(extra_fix))
    items = []
    for stem in sorted(chosen):
        origin, path = chosen[stem]
        name, d = spec.parse(stem)
        sp = spec.info(name)
        if sp.kind == "ref":
            continue
        img = read_png(path)
        if sp.kind == "xmb":
            if xmb_out:
                os.makedirs(xmb_out, exist_ok=True)
                write_png(os.path.join(xmb_out, name.upper() + ".PNG"), convert_xmb(img, name.upper()))
            continue
        if origin == "src":
            img = convert_src(img, name, d)
        else:
            img = quantize_item(img, sp)
        it = Item(name, d, img, origin, path)
        hs = hands.get(name, {}).get(d)
        if hs and len(hs) == it.n:
            it.hands = hs
        if len(name) > pak.NAME_MAX:
            warn("%s: name longer than %d, skipped" % (stem, pak.NAME_MAX)); continue
        if it.cell[0] > 512 or it.cell[1] > 512:
            warn("%s: cell %s over 512, skipped" % (stem, it.cell)); continue
        for m in size_problems(name, it.cell, it.n):
            warn("%s: %s" % (stem, m))
        items.append(it)
    return items


# ------------------------------------------------------------------ pack

def _frames_of(it):
    """Trimmed rect of every frame: (x0, y0, w, h) inside the cell; (0, 0, 0, 0) if empty."""
    cw, ch = it.cell
    out = []
    for k in range(it.n):
        bb = image.content_box(it.img[:, k * cw:(k + 1) * cw])
        out.append((0, 0, 0, 0) if bb is None else (bb[0], bb[1], bb[2] - bb[0], bb[3] - bb[1]))
    return out


def _texture_page(it):
    w, h = it.img.shape[1], it.img.shape[0]
    if w & (w - 1) or h & (h - 1) or w > 512 or h > 512:
        raise ValueError("%s: texture %dx%d is not a power of two <= 512" % (it.name, w, h))
    return w, h


def _index_image(rgba, lut):
    idx = np.zeros(rgba.shape[:2], dtype=np.uint8)
    on = rgba[..., 3] > 0
    for y, x in zip(*np.where(on)):
        idx[y, x] = lut[tuple(int(v) for v in rgba[y, x, :3])]
    return idx


def _make_page(fmt, kind, w, h, idx, clut):
    min_w = 32 if fmt == 4 else 16
    assert w >= min_w and h >= 8
    raw = gpu.pack_t4(idx) if fmt == 4 else gpu.pack_t8(idx)
    return dict(fmt=fmt, kind=kind, w=w, h=h, pixels=gpu.swizzle(raw, w * fmt // 8, h), clut=clut)


def build_pak(items, warn=None):
    warn = warn or (lambda m: None)
    master_clut = gpu.clut_bytes(MASTER, 256)
    master_lut = {c: i + 1 for i, c in enumerate(MASTER)}
    pages, sprites = [], []
    frames_of = {}

    order = sorted(items, key=lambda it: (priority(it.name), it.key()))
    # 1. textures: one page each (tile with GU_REPEAT); T8 with the master CLUT
    groups = []          # (fmt, kind, [items], colour list)
    for it in order:
        if it.spec.kind == "texture":
            groups.append((8, pak.PAGE_TEXTURE, [it], MASTER))
    # 2. T8 sprites share pages and the master CLUT
    t8 = [it for it in order if it.spec.kind != "texture" and it.spec.fmt == 8]
    for city in (False, True):                           # B23: city T8 sprites on their own pages
        part = [it for it in t8 if spec.is_city(it.name) == city]
        if part:
            groups.append((8, pak.PAGE_ATLAS, part, MASTER))
    # 3. T4 sprites: per family, greedy bins of at most 15 colours (one CLUT per bin)
    for it in order:
        if it.spec.kind == "texture" or it.spec.fmt != 4:
            continue
        it.img = limit_colours(it.img, T4_COLOURS, lambda m, s=it: warn("%s_%s: %s" % (s.name, s.dir, m)))
        cols = {tuple(int(v) for v in c[:3]) for c in it.img[it.img[..., 3] > 0]}
        for g in groups:   # first bin of the same family that still has room in its 15 colours
            if g[0] == 4 and family(g[2][0].name) == family(it.name) and len(set(g[3]) | cols) <= T4_COLOURS:
                g[2].append(it); g[3].extend(sorted(cols - set(g[3])))
                break
        else:
            groups.append((4, pak.PAGE_ATLAS, [it], sorted(cols)))
    groups.sort(key=lambda g: min(priority(it.name) for it in g[2]))

    for fmt, kind, its, cols in groups:
        clut = master_clut if fmt == 8 else gpu.clut_bytes(cols, 16)
        lut = master_lut if fmt == 8 else {c: i + 1 for i, c in enumerate(cols)}
        if kind == pak.PAGE_TEXTURE:
            it = its[0]
            w, h = _texture_page(it)
            cw = it.cell[0]
            pages.append(_make_page(fmt, kind, w, h, _index_image(it.img, lut), clut))
            frames_of[id(it)] = [pak.Frame(len(pages) - 1, k * cw, 0, cw, it.cell[1], 0, 0, pak.NO_HAND) for k in range(it.n)]
            continue
        rects, owners = [], []
        for it in its:
            for k, r in enumerate(_frames_of(it)):
                rects.append((r[2], r[3])); owners.append((it, k, r))
        place, sizes = atlas.pack(rects, 512, 512, min_w=32 if fmt == 4 else 16)
        base = len(pages)
        canvases = [np.zeros((h, w), dtype=np.uint8) for (w, h) in sizes]
        for (pg, x, y), (it, k, r) in zip(place, owners):
            if r[2] == 0:
                continue
            cw = it.cell[0]
            cut = it.img[r[1]:r[1] + r[3], k * cw + r[0]:k * cw + r[0] + r[2]]
            canvases[pg][y:y + r[3], x:x + r[2]] = _index_image(cut, lut)
        for (w, h), cv in zip(sizes, canvases):
            pages.append(_make_page(fmt, kind, w, h, cv, clut))
        for (pg, x, y), (it, k, r) in zip(place, owners):
            fr = pak.Frame(base + pg, x, y, r[2], r[3], r[0], r[1], pak.NO_HAND) if r[2] else pak.Frame(0, 0, 0, 0, 0, 0, 0, pak.NO_HAND)
            frames_of.setdefault(id(it), []).append(fr)

    for it in items:
        sp = it.spec
        flags = (pak.SF_TEXTURE if sp.kind == "texture" else 0) | (pak.SF_FX if sp.fx else 0)
        anchor = spec.anchor_for(it.name, it.cell)
        frs = frames_of[id(it)]
        if it.hands:
            frs = [f._replace(hand=pak.NO_HAND if h is None else (int(h[0]) & 255) | ((int(h[1]) & 255) << 8))
                   for f, h in zip(frs, it.hands)]
        sprites.append(dict(name=it.name, dir=it.dir, flags=flags, cell=it.cell, anchor=anchor, frames=frs))
    return pak.write(pages, sprites, None)


def build(fix_root=FIX, src_root=SRC, out=OUT, extra_fix=(), verbose=False, hand_root="auto"):
    msgs = []
    warn = msgs.append
    items = collect(fix_root, src_root, extra_fix, warn, xmb_out=os.path.join(os.path.dirname(out), "xmb"),
                    hand_root=hand_root)
    data = build_pak(items, warn)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "wb") as f:
        f.write(data)
    pk = pak.read(data)
    st = dict(sprites=len(pk.sprites), pages=len(pk.pages), frames=len(pk.frames), bytes=len(data),
              t4=sum(p.pixel_bytes for p in pk.pages if p.fmt == 4),
              t8=sum(p.pixel_bytes for p in pk.pages if p.fmt == 8),
              src=sum(1 for i in items if i.origin == "src"), fix=sum(1 for i in items if i.origin == "fix"),
              hand=sum(1 for i in items if i.origin == "hand"),
              warnings=msgs)
    if verbose:
        print("chrome.pak: %d sprites (%d hand, %d fix, %d src), %d frames, %d pages, %d KB (T4 %d KB, T8 %d KB)" % (
            st["sprites"], st["hand"], st["fix"], st["src"], st["frames"], st["pages"], st["bytes"] // 1024,
            st["t4"] // 1024, st["t8"] // 1024))
        for i, p in enumerate(pk.pages):
            print("  page %2d: T%d %3dx%-3d %s %6d bytes" % (i, p.fmt, p.w, p.h,
                  "texture" if p.kind == pak.PAGE_TEXTURE else "atlas  ", p.pixel_bytes))
        for m in msgs:
            print("  warning: " + m)
        for it in items:
            if it.spec.kind == "texture" and it.n == 1:
                rx, ry = image.axis_seam(it.img), image.axis_seam(it.img.transpose(1, 0, 2))
                print("  %-24s seam x %5.2f y %5.2f%s" % (it.name, rx, ry, "" if max(rx, ry) <= 1.5 else
                      "   (%s does not tile)" % ("x and y" if min(rx, ry) > 1.5 else "x" if rx > 1.5 else "y")))
    return st


def main(argv):
    out = OUT
    extra = []
    if "--testdata" in argv:
        extra.append(TESTDATA)
    if "--out" in argv:
        out = os.path.abspath(argv[argv.index("--out") + 1])
    build(FIX, SRC, out, extra, verbose=True)
    return 0
