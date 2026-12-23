// RGBA raster operations for the pixel editor (docs/EDITOR_SPEC.md D3, D15). DOM-free.
// An image is { w, h, data: Uint8ClampedArray(w*h*4) } (the same layout as ImageData).
// A rect is { x, y, w, h }. Every painting function takes an optional `clip` rect (the current frame),
// so a tool never paints into a neighbour frame. Colours are [r, g, b, a].

export function createImage(w, h) {
  return { w, h, data: new Uint8ClampedArray(w * h * 4) };
}

function inside(img, x, y, clip) {
  if (x < 0 || y < 0 || x >= img.w || y >= img.h) return false;
  if (clip && (x < clip.x || y < clip.y || x >= clip.x + clip.w || y >= clip.y + clip.h)) return false;
  return true;
}

export function getPixel(img, x, y) {
  if (!inside(img, x, y)) return null;
  const i = (y * img.w + x) * 4, d = img.data;
  return [d[i], d[i + 1], d[i + 2], d[i + 3]];
}

export function setPixel(img, x, y, c, clip) {
  x |= 0; y |= 0;
  if (!inside(img, x, y, clip)) return false;
  const i = (y * img.w + x) * 4, d = img.data;
  d[i] = c[0]; d[i + 1] = c[1]; d[i + 2] = c[2]; d[i + 3] = c.length > 3 ? c[3] : 255;
  return true;
}

// Bresenham: every cell from (x0,y0) to (x1,y1), both ends included, 8-connected
export function linePoints(x0, y0, x1, y1) {
  x0 |= 0; y0 |= 0; x1 |= 0; y1 |= 0;
  const out = [];
  const dx = Math.abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  const dy = -Math.abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  let err = dx + dy;
  for (;;) {
    out.push([x0, y0]);
    if (x0 === x1 && y0 === y1) break;
    const e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
  return out;
}

export function drawLine(img, x0, y0, x1, y1, c, clip) {
  let n = 0;
  for (const [x, y] of linePoints(x0, y0, x1, y1)) if (setPixel(img, x, y, c, clip)) n++;
  return n;
}

// rectangle between two corners (any order), both included
export function drawRect(img, x0, y0, x1, y1, c, filled = false, clip) {
  const ax = Math.min(x0, x1), bx = Math.max(x0, x1), ay = Math.min(y0, y1), by = Math.max(y0, y1);
  let n = 0;
  for (let y = ay; y <= by; y++)
    for (let x = ax; x <= bx; x++)
      if (filled || x === ax || x === bx || y === ay || y === by) if (setPixel(img, x, y, c, clip)) n++;
  return n;
}

// contiguous fill (4 neighbours) of the pixels that match the start pixel within `tolerance`
// (largest channel difference; all alpha-0 pixels count as one colour). Returns the pixels changed.
export function floodFill(img, x, y, c, { tolerance = 0, clip } = {}) {
  x |= 0; y |= 0;
  if (!inside(img, x, y, clip)) return 0;
  const d = img.data, w = img.w;
  const s = getPixel(img, x, y);
  const fill = [c[0], c[1], c[2], c.length > 3 ? c[3] : 255];
  const match = (i) => {
    if (s[3] === 0 && d[i + 3] === 0) return true;
    return Math.abs(d[i] - s[0]) <= tolerance && Math.abs(d[i + 1] - s[1]) <= tolerance &&
      Math.abs(d[i + 2] - s[2]) <= tolerance && Math.abs(d[i + 3] - s[3]) <= tolerance;
  };
  const isFill = (i) => (fill[3] === 0 && d[i + 3] === 0) ||
    (d[i] === fill[0] && d[i + 1] === fill[1] && d[i + 2] === fill[2] && d[i + 3] === fill[3]);
  const seen = new Uint8Array(img.w * img.h);
  const stack = [x, y];
  let n = 0;
  while (stack.length) {
    const py = stack.pop(), px = stack.pop();
    if (!inside(img, px, py, clip)) continue;
    const k = py * w + px;
    if (seen[k]) continue;
    seen[k] = 1;
    const i = k * 4;
    if (!match(i)) continue;
    if (!isFill(i)) { d[i] = fill[0]; d[i + 1] = fill[1]; d[i + 2] = fill[2]; d[i + 3] = fill[3]; n++; }
    stack.push(px + 1, py, px - 1, py, px, py + 1, px, py - 1);
  }
  return n;
}

const whole = (img) => ({ x: 0, y: 0, w: img.w, h: img.h });

// flip a region left-right in place (default: the whole image)
export function mirrorX(img, rect = whole(img)) {
  const d = img.data;
  for (let y = rect.y; y < rect.y + rect.h; y++)
    for (let l = 0, r = rect.w - 1; l < r; l++, r--) {
      const i = (y * img.w + rect.x + l) * 4, j = (y * img.w + rect.x + r) * 4;
      for (let k = 0; k < 4; k++) { const t = d[i + k]; d[i + k] = d[j + k]; d[j + k] = t; }
    }
  return img;
}

export function copyRegion(img, rect) {
  const out = createImage(rect.w, rect.h);
  for (let y = 0; y < rect.h; y++)
    for (let x = 0; x < rect.w; x++) {
      const c = getPixel(img, rect.x + x, rect.y + y);
      if (c) setPixel(out, x, y, c);
    }
  return out;
}

// paste src with its top left at (x, y). Default replaces (copies transparency too);
// { over: true } skips the transparent pixels of src. Clipped to the image and `clip`.
export function pasteRegion(img, src, x, y, { over = false, clip } = {}) {
  let n = 0;
  for (let sy = 0; sy < src.h; sy++)
    for (let sx = 0; sx < src.w; sx++) {
      const c = getPixel(src, sx, sy);
      if (over && c[3] === 0) continue;
      if (setPixel(img, x + sx, y + sy, c, clip)) n++;
    }
  return n;
}

export function clearRegion(img, rect) {
  return drawRect(img, rect.x, rect.y, rect.x + rect.w - 1, rect.y + rect.h - 1, [0, 0, 0, 0], true);
}

export function extractFrame(img, rect) { return copyRegion(img, rect); }

export function insertFrame(img, frame, rect) {
  if (frame.w !== rect.w || frame.h !== rect.h) throw new Error('frame size does not match its cell');
  return pasteRegion(img, frame, rect.x, rect.y);
}

export function sameImage(a, b) {
  if (a.w !== b.w || a.h !== b.h || a.data.length !== b.data.length) return false;
  for (let i = 0; i < a.data.length; i++) if (a.data[i] !== b.data[i]) return false;
  return true;
}
