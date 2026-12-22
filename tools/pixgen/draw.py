"""Canvas with the few drawing operations hand-made pixel art needs."""
import numpy as np
from .palette import OUTLINE

class Canvas:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.a = np.zeros((h, w, 4), dtype=np.uint8)

    def px(self, x, y, c):
        x, y = int(round(x)), int(round(y))
        if 0 <= x < self.w and 0 <= y < self.h:
            self.a[y, x, :3] = c[:3]
            self.a[y, x, 3] = c[3] if len(c) > 3 else 255

    def get(self, x, y):
        return tuple(self.a[y, x]) if 0 <= x < self.w and 0 <= y < self.h else (0, 0, 0, 0)

    def rect(self, x, y, w, h, c):
        for yy in range(int(y), int(y + h)):
            for xx in range(int(x), int(x + w)):
                self.px(xx, yy, c)

    def line(self, x0, y0, x1, y1, c, width=1):
        x0, y0, x1, y1 = int(round(x0)), int(round(y0)), int(round(x1)), int(round(y1))
        dx, dy = abs(x1 - x0), -abs(y1 - y0)
        sx, sy = (1 if x0 < x1 else -1), (1 if y0 < y1 else -1)
        err = dx + dy
        while True:
            for ox in range(width):
                for oy in range(width):
                    self.px(x0 + ox - width // 2, y0 + oy - width // 2, c)
            if x0 == x1 and y0 == y1: break
            e2 = 2 * err
            if e2 >= dy: err += dy; x0 += sx
            if e2 <= dx: err += dx; y0 += sy

    def ellipse(self, cx, cy, rx, ry, c):
        for yy in range(int(cy - ry) - 1, int(cy + ry) + 2):
            for xx in range(int(cx - rx) - 1, int(cx + rx) + 2):
                if rx > 0 and ry > 0 and ((xx - cx) / rx) ** 2 + ((yy - cy) / ry) ** 2 <= 1.0:
                    self.px(xx, yy, c)

    def poly(self, pts, c):
        """Filled polygon (even-odd scanline), pts = [(x, y), ...]."""
        ys = [p[1] for p in pts]
        for y in range(int(min(ys)), int(max(ys)) + 1):
            yc = y + 0.5; xs = []
            for i in range(len(pts)):
                (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % len(pts)]
                if (y0 <= yc < y1) or (y1 <= yc < y0):
                    xs.append(x0 + (yc - y0) * (x1 - x0) / (y1 - y0))
            xs.sort()
            for i in range(0, len(xs) - 1, 2):
                for x in range(int(round(xs[i])), int(round(xs[i + 1]))):
                    self.px(x, y, c)

    def paste(self, other, x, y):
        """Alpha-tested paste of another Canvas or array."""
        src = other.a if isinstance(other, Canvas) else other
        for yy in range(src.shape[0]):
            for xx in range(src.shape[1]):
                if src[yy, xx, 3]:
                    self.px(x + xx, y + yy, tuple(int(v) for v in src[yy, xx]))

    def outline(self, c=OUTLINE):
        """A5: 1-pixel outline around every opaque area (4-neighbourhood)."""
        op = self.a[..., 3] > 0
        n = np.zeros_like(op)
        n[1:] |= op[:-1]; n[:-1] |= op[1:]; n[:, 1:] |= op[:, :-1]; n[:, :-1] |= op[:, 1:]
        ring = n & ~op
        self.a[ring, :3] = c[:3]; self.a[ring, 3] = 255

    def mirrored(self):
        m = Canvas(self.w, self.h); m.a = self.a[:, ::-1].copy(); return m

    def bbox(self):
        ys, xs = np.nonzero(self.a[..., 3])
        return (xs.min(), ys.min(), xs.max(), ys.max()) if len(xs) else None
