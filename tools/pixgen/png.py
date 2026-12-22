"""Minimal PNG read/write (8-bit, non-interlaced; colour types 0, 2, 3, 4, 6)."""
import struct, zlib
import numpy as np

def write_png(path, img):
    img = np.ascontiguousarray(img, dtype=np.uint8)
    h, w = img.shape[:2]
    raw = b"".join(b"\x00" + img[y].tobytes() for y in range(h))
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    data = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
    data += chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(data)

def _paeth(a, b, c):
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    return a if pa <= pb and pa <= pc else (b if pb <= pc else c)

def read_png(path):
    with open(path, "rb") as f:
        data = f.read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG: %s" % path)
    pos, idat, plte, trns = 8, b"", None, None
    while pos < len(data):
        n, t = struct.unpack(">I4s", data[pos:pos + 8])
        d = data[pos + 8:pos + 8 + n]
        if t == b"IHDR":
            w, h, depth, ctype, _, _, inter = struct.unpack(">IIBBBBB", d)
        elif t == b"PLTE":
            plte = d
        elif t == b"tRNS":
            trns = d
        elif t == b"IDAT":
            idat += d
        pos += 12 + n
    if depth != 8 or inter:
        raise ValueError("only 8-bit non-interlaced PNG supported")
    ch = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ctype]
    raw = zlib.decompress(idat)
    stride = w * ch
    out = np.zeros((h, stride), dtype=np.int32)
    prev = np.zeros(stride, dtype=np.int32)
    p = 0
    for y in range(h):
        ft = raw[p]; line = np.frombuffer(raw[p + 1:p + 1 + stride], dtype=np.uint8).astype(np.int32); p += 1 + stride
        if ft == 0:
            cur = line
        elif ft == 2:
            cur = (line + prev) & 255
        else:
            cur = np.zeros(stride, dtype=np.int32)
            for i in range(stride):
                a = cur[i - ch] if i >= ch else 0
                c = prev[i - ch] if i >= ch else 0
                if ft == 1: v = line[i] + a
                elif ft == 3: v = line[i] + ((a + prev[i]) >> 1)
                else: v = line[i] + _paeth(a, prev[i], c)
                cur[i] = v & 255
        out[y] = cur; prev = cur
    px = out.reshape(h, w, ch).astype(np.uint8)
    rgba = np.zeros((h, w, 4), dtype=np.uint8)
    if ctype == 6: rgba[:] = px
    elif ctype == 2: rgba[..., :3] = px; rgba[..., 3] = 255
    elif ctype == 0: rgba[..., :3] = px; rgba[..., 3] = 255
    elif ctype == 4: rgba[..., :3] = px[..., :1]; rgba[..., 3] = px[..., 1]
    else:
        pal = np.frombuffer(plte, dtype=np.uint8).reshape(-1, 3)
        idx = px[..., 0]
        rgba[..., :3] = pal[idx]
        alpha = np.full(256, 255, dtype=np.uint8)
        if trns: alpha[:len(trns)] = np.frombuffer(trns, dtype=np.uint8)
        rgba[..., 3] = alpha[idx]
    return rgba
