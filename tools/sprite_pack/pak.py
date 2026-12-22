"""chrome.pak: one archive the PSP reads with one open-read-close at boot (src/core/pak.c reads it).

All numbers little-endian; every block starts on 16 bytes (textures and CLUTs need it).

    header   64 bytes
      0  char[4] magic "CHPK"
      4  u16 version (VERSION), u16 header bytes (64)
      8  u32 file bytes (the whole file, a multiple of 16)
     12  u32 checksum: Adler-32 over bytes 64 .. end
     16  u16 page count, u16 sprite count
     20  u32 frame count
     24  u32 offset of the page table, 28 u32 sprite table, 32 u32 frame table
     36  u32 flags (0), 40..63 zero
    page     32 bytes: u8 format (4 = T4, 8 = T8), u8 kind (0 atlas, 1 texture), u16 CLUT entries,
                       u16 width, u16 height (powers of two, <= 512),
                       u32 pixel offset, u32 pixel bytes (swizzled), u32 CLUT offset (32-bit ABGR), 12 zero
    sprite   48 bytes: char[32] name (NUL padded), u8 direction (0 none, 1 s, 2 se, 3 e, 4 ne, 5 n),
                       u8 flags (SF_*), u16 frame count, u16 cell w, u16 cell h, i16 anchor x, i16 anchor y,
                       u32 first frame; sorted by (name, direction)
    frame    16 bytes: u16 page, u16 u, u16 v, u16 w, u16 h, i16 ox, i16 oy, u16 hand
                       (the trimmed rectangle on the page and where it sits in the cell; w = 0: empty;
                       hand = x | y << 8 in the cell, the hand that holds a gun, 0xFFFF = none)
"""
import struct, zlib
from collections import namedtuple
import numpy as np
from . import gpu

MAGIC = b"CHPK"
VERSION = 1
HEADER_BYTES = 64
PAGE_BYTES, SPRITE_BYTES, FRAME_BYTES = 32, 48, 16
PAGE_ATLAS, PAGE_TEXTURE = 0, 1
SF_TEXTURE, SF_FX = 1, 2
NAME_MAX = 31
DIR_NAMES = (None, "s", "se", "e", "ne", "n")

Page = namedtuple("Page", "fmt kind clut_entries w h off_pixels pixel_bytes off_clut pixels clut")
Sprite = namedtuple("Sprite", "name dir flags n_frames cell anchor first_frame")
Frame = namedtuple("Frame", "page u v w h ox oy hand")
NO_HAND = 0xFFFF


def checksum(data):
    """Adler-32 (zlib), cheap on the PSP: two adds per byte."""
    return zlib.adler32(bytes(data)) & 0xFFFFFFFF


def _align(buf):
    while len(buf) % 16:
        buf.append(0)


def write(pages, sprites, frames):
    """pages: list of dict(fmt, kind, w, h, pixels=bytes swizzled, clut=bytes);
    sprites: list of dict(name, dir, flags, cell, anchor, frames=[Frame...]) (any order).
    CLUT blocks with identical bytes are stored once."""
    sprites = sorted(sprites, key=lambda s: (s["name"].encode(), DIR_NAMES.index(s["dir"])))
    body = bytearray(HEADER_BYTES)
    clut_off = {}
    page_rec = []
    for p in pages:
        if p["clut"] not in clut_off:
            _align(body); clut_off[p["clut"]] = len(body); body += p["clut"]
    for p in pages:
        _align(body); off = len(body); body += p["pixels"]
        page_rec.append((p, off))
    _align(body)
    off_pages = len(body)
    for p, off in page_rec:
        body += struct.pack("<BBHHHIII12x", p["fmt"], p["kind"], len(p["clut"]) // 4, p["w"], p["h"],
                            off, len(p["pixels"]), clut_off[p["clut"]])
    _align(body)
    off_sprites = len(body)
    flat = []
    for s in sprites:
        name = s["name"].encode()
        if len(name) > NAME_MAX:
            raise ValueError("sprite name too long (max %d): %s" % (NAME_MAX, s["name"]))
        body += struct.pack("<32sBBHHHhhI", name, DIR_NAMES.index(s["dir"]), s["flags"], len(s["frames"]),
                            s["cell"][0], s["cell"][1], s["anchor"][0], s["anchor"][1], len(flat))
        flat += s["frames"]
    _align(body)
    off_frames = len(body)
    for f in flat:
        body += struct.pack("<HHHHHhhH", f.page, f.u, f.v, f.w, f.h, f.ox, f.oy, f.hand)
    _align(body)
    struct.pack_into("<4sHHII HHI III I", body, 0, MAGIC, VERSION, HEADER_BYTES, len(body), 0,
                     len(pages), len(sprites), len(flat), off_pages, off_sprites, off_frames, 0)
    struct.pack_into("<I", body, 12, checksum(body[HEADER_BYTES:]))
    return bytes(body)


class Pak(object):
    def __init__(self, version, pages, sprites, frames):
        self.version, self.pages, self.sprites, self.frames = version, pages, sprites, frames

    def find(self, name, dir):
        for s in self.sprites:
            if s.name == name and s.dir == dir:
                return s
        return None


def read(data):
    """Parse and check a pak; raises ValueError on anything wrong (the same checks as pak.c)."""
    data = bytes(data)
    if len(data) < HEADER_BYTES or data[:4] != MAGIC:
        raise ValueError("not a chrome.pak")
    (_, ver, hb, size, csum, npg, nsp, nfr, opg, osp, ofr, _f) = struct.unpack_from("<4sHHII HHI III I", data, 0)
    if ver != VERSION or hb != HEADER_BYTES:
        raise ValueError("pak version %d, expected %d" % (ver, VERSION))
    if size != len(data) or size % 16:
        raise ValueError("pak size %d, file %d" % (size, len(data)))
    if checksum(data[HEADER_BYTES:]) != csum:
        raise ValueError("pak checksum")
    def inside(off, n):
        if off % 16 or off < HEADER_BYTES or off + n > size:
            raise ValueError("pak block out of range")
    inside(opg, npg * PAGE_BYTES); inside(osp, nsp * SPRITE_BYTES); inside(ofr, nfr * FRAME_BYTES)
    pages = []
    for i in range(npg):
        fmt, kind, ce, w, h, op, pb, oc = struct.unpack_from("<BBHHHIII", data, opg + i * PAGE_BYTES)
        if fmt not in (4, 8) or pb != w * h * fmt // 8:
            raise ValueError("pak page %d" % i)
        inside(op, pb); inside(oc, ce * 4)
        pages.append(Page(fmt, kind, ce, w, h, op, pb, oc, data[op:op + pb],
                          struct.unpack_from("<%dI" % ce, data, oc)))
    frames = [Frame(*struct.unpack_from("<HHHHHhhH", data, ofr + i * FRAME_BYTES)) for i in range(nfr)]
    for f in frames:
        if f.page >= npg or f.u + f.w > pages[f.page].w or f.v + f.h > pages[f.page].h:
            raise ValueError("pak frame out of its page")
    sprites = []
    for i in range(nsp):
        nm, d, fl, n, cw, ch, ax, ay, ff = struct.unpack_from("<32sBBHHHhhI", data, osp + i * SPRITE_BYTES)
        if b"\0" not in nm or d > 5 or ff + n > nfr:
            raise ValueError("pak sprite %d" % i)
        sprites.append(Sprite(nm.split(b"\0")[0].decode(), DIR_NAMES[d], fl, n, (cw, ch), (ax, ay), ff))
    return Pak(ver, pages, sprites, frames)


def page_indices(pg):
    """Unswizzled index image of a page."""
    lin = gpu.unswizzle(pg.pixels, pg.w * pg.fmt // 8, pg.h)
    if pg.fmt == 4:
        return gpu.unpack_t4(lin, pg.w, pg.h)
    return np.frombuffer(lin, dtype=np.uint8).reshape(pg.h, pg.w)


def decode_frame(pk, s, k):
    """RGBA cell image of frame k of sprite s, rebuilt from the page and its CLUT."""
    f = pk.frames[s.first_frame + k]
    cw, ch = s.cell
    out = np.zeros((ch, cw, 4), dtype=np.uint8)
    if f.w == 0:
        return out
    pg = pk.pages[f.page]
    idx = page_indices(pg)[f.v:f.v + f.h, f.u:f.u + f.w]
    clut = np.array(pg.clut, dtype=np.uint32)
    words = clut[idx]
    rgba = np.stack([(words >> s_) & 255 for s_ in (0, 8, 16, 24)], -1).astype(np.uint8)
    out[f.oy:f.oy + f.h, f.ox:f.ox + f.w] = rgba
    return out
