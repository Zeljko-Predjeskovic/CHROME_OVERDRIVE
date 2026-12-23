// Colours for the asset browser and pixel editor (docs/EDITOR_SPEC.md D14, D15). DOM-free.
// Colours are [r, g, b, a]; hex is lower case '#rrggbb', or '#rrggbbaa' when alpha < 255.

const h2 = (v) => (v & 255).toString(16).padStart(2, '0');

export function toHex(c) {
  const a = c.length > 3 ? c[3] : 255;
  return '#' + h2(c[0]) + h2(c[1]) + h2(c[2]) + (a < 255 ? h2(a) : '');
}

export function parseHex(s) {
  if (typeof s !== 'string') return null;
  let t = s.trim().replace(/^#/, '');
  if (/^[0-9a-f]{3}$/i.test(t)) t = t.split('').map((ch) => ch + ch).join('');
  if (!/^([0-9a-f]{6}|[0-9a-f]{8})$/i.test(t)) return null;
  const v = [0, 2, 4, 6].map((i) => (i < t.length ? parseInt(t.slice(i, i + 2), 16) : 255));
  return v;
}

// alpha-0 pixels are all "transparent", whatever their rgb
export function sameColor(a, b) {
  if (a[3] === 0 && b[3] === 0) return true;
  return a[0] === b[0] && a[1] === b[1] && a[2] === b[2] && a[3] === b[3];
}

// { colors: [{hex, rgba, count}] most used first (ties by hex), transparent: count of alpha-0 pixels }
export function uniqueColors(data) {
  const counts = new Map();
  let transparent = 0;
  for (let i = 0; i < data.length; i += 4) {
    if (data[i + 3] === 0) { transparent++; continue; }
    const key = ((data[i] << 24) | (data[i + 1] << 16) | (data[i + 2] << 8) | data[i + 3]) >>> 0;
    counts.set(key, (counts.get(key) || 0) + 1);
  }
  const colors = [];
  for (const [key, count] of counts) {
    const rgba = [key >>> 24, (key >>> 16) & 255, (key >>> 8) & 255, key & 255];
    colors.push({ hex: toHex(rgba), rgba, count });
  }
  colors.sort((a, b) => b.count - a.count || (a.hex < b.hex ? -1 : a.hex > b.hex ? 1 : 0));
  return { colors, transparent };
}

// closest palette entry by squared RGB distance: {hex, index, dist} or null for an empty palette
export function nearest(rgb, palette) {
  let best = null;
  palette.forEach((hex, index) => {
    const p = parseHex(hex);
    if (!p) return;
    const dist = (p[0] - rgb[0]) ** 2 + (p[1] - rgb[1]) ** 2 + (p[2] - rgb[2]) ** 2;
    if (!best || dist < best.dist) best = { hex: toHex(p), index, dist };
  });
  return best;
}

// recent colours list: newest first, no duplicates, at most `max`
export function pushRecent(list, hex, max = 16) {
  const h = hex.toLowerCase();
  return [h, ...list.filter((x) => x !== h)].slice(0, max);
}
