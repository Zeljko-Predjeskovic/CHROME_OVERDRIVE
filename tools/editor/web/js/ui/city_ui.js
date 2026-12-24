// Small DOM helpers shared by the CITY, DIALOGUE and JOBS tabs (the rules live in lib/*_model.js).
import { wrapText, suggest, LINE_W } from '../lib/dialogue_model.js';

export function h(tag, attrs = {}, ...kids) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs || {})) {
    if (v === false || v == null) continue;
    if (k === 'class') e.className = v;
    else if (k === 'style') e.style.cssText = v;
    else if (k.startsWith('on')) e.addEventListener(k.slice(2), v);
    else if (k === 'value') e.value = v;
    else if (k === 'checked') e.checked = !!v;
    else if (k === 'selected') e.selected = !!v;
    else e.setAttribute(k, v === true ? '' : v);
  }
  for (const c of kids.flat()) if (c != null && c !== false) e.append(c.nodeType ? c : document.createTextNode(String(c)));
  return e;
}

/** maps.css (the shared map-tab look) and css/city.css, once */
export function ensureCss() {
  for (const [file, key] of [['maps.css', 'data-maps-css'], ['city.css', 'data-city-css']]) {
    if (document.querySelector(`link[${key}]`)) continue;
    document.head.append(h('link', { rel: 'stylesheet', href: new URL(`../../css/${file}`, import.meta.url).href, [key]: '1' }));
  }
}

export const isTyping = (e) => /^(INPUT|TEXTAREA|SELECT)$/.test(e.target.tagName) || e.target.isContentEditable;
export const clone = (v) => (v === undefined ? undefined : JSON.parse(JSON.stringify(v)));

export const FACTION_COLOR = { jackals: '#ff3ea5', machine: '#6fa8ff', fixers: '#ffb02e', street: '#7dff8a' };

/** <select> from [value, label] pairs (or plain values); an unknown current value is kept as the first option */
export function select(options, value, onchange, attrs = {}) {
  const opts = options.map((o) => (Array.isArray(o) ? o : [o, String(o)]));
  if (value !== undefined && !opts.some(([v]) => String(v) === String(value))) opts.unshift([value, `${value} (?)`]);
  return h('select', Object.assign({ onchange: (e) => onchange(e.target.value) }, attrs),
    opts.map(([v, l]) => h('option', { value: v, selected: String(v) === String(value) }, l)));
}

export function field(label, input, title) {
  return h('label', { class: 'mp-field', title }, h('span', {}, label), input);
}

let dlId = 0;
/** an editable list of if / do strings with autocomplete; onChange(newList) after each finished edit */
export function condList(list, kind, ctx, onChange, opts = {}) {
  const items = (list || []).slice();
  const id = `ct-dl-${++dlId}`;
  const dl = h('datalist', { id }, suggest('', kind, ctx).map((s) => h('option', { value: s })));
  const box = h('div', { class: 'ct-conds' }, dl);
  const parse = opts.parse;
  items.forEach((s, i) => {
    const bad = parse ? parse(s).error : null;
    const inp = h('input', { type: 'text', value: s, list: id, class: bad ? 'ct-bad' : '', title: bad || s,
      onchange: (e) => { const v = e.target.value.trim(); const n = items.slice(); if (v) n[i] = v; else n.splice(i, 1); onChange(n); } });
    box.append(h('div', { class: 'ct-cond' }, inp,
      h('button', { class: 'mp-btn mp-danger', title: 'remove', onclick: () => { const n = items.slice(); n.splice(i, 1); onChange(n); } }, '✕')));
  });
  const add = h('input', { type: 'text', list: id, placeholder: kind === 'if' ? '+ condition (flag:x, rep:fixers>=10, night …)' : '+ effect (flag:+x, rep:street+1, job:offer:… )',
    onchange: (e) => { const v = e.target.value.trim(); if (v) onChange(items.concat([v])); } });
  box.append(h('div', { class: 'ct-cond' }, add));
  return box;
}

/** a textarea with the 38-character ruler and a line counter (maxLines; 1 = a single line input) */
export function rulerText(value, maxLines, onChange, opts = {}) {
  const single = maxLines === 1;
  const inp = single
    ? h('input', { type: 'text', value: value ?? '', maxlength: opts.hardMax || null })
    : h('textarea', { value: value ?? '', rows: Math.max(2, maxLines + 1), spellcheck: 'false' });
  const info = h('div', { class: 'ct-ruler-info' });
  const pre = h('pre', { class: 'ct-ruler' });
  const w = opts.width || LINE_W;
  const render = () => {
    const v = inp.value;
    const lines = single ? [v] : wrapText(v, w);
    const over = lines.length > maxLines || lines.some((l) => l.length > w) || (single && v.includes('\n'));
    info.textContent = single ? `${v.length}/${w}` : `${lines.length}/${maxLines} lines · ${v.length} chars`;
    info.classList.toggle('ct-over', over);
    if (!single) {
      pre.textContent = '';
      pre.append(h('span', { class: 'ct-ruler-scale' }, '·'.repeat(w - 1) + '|'), '\n');
      lines.forEach((l, i) => {
        const bad = i >= maxLines || l.length > w;
        pre.append(h('span', { class: bad ? 'ct-over' : '' }, l.padEnd(w, ' ')), '\n');
      });
    }
  };
  inp.addEventListener('input', () => { render(); if (opts.live) opts.live(inp.value); });
  inp.addEventListener('change', () => onChange(inp.value));
  render();
  return h('div', { class: 'ct-rulerbox' }, inp, h('div', { class: 'ct-ruler-row' }, info), single ? null : pre);
}

export function issueBadge(list) {
  const e = list.filter((i) => i.level === 'error').length, w = list.length - e;
  return h('span', { class: `mp-badge ${e ? 'error' : w ? 'warn' : 'ok'}` }, e ? `${e}✖` : w ? `${w}!` : '✔');
}

/** issue rows; onPick(issue) when a row with a target is clicked */
export function issueRows(ul, list, onPick, hasTarget = (i) => !!i.at, emptyText = 'No problems found.') {
  ul.innerHTML = '';
  if (list == null) { ul.append(h('li', { class: 'mp-hint' }, 'Not checked yet: Save (Ctrl+S) or Check.')); return; }
  if (!list.length) { ul.append(h('li', { class: 'ok' }, emptyText)); return; }
  for (const i of list) {
    const t = hasTarget(i);
    const li = h('li', { class: `${i.level}${t ? ' mp-has-at' : ''}` }, i.msg,
      i.at ? h('span', { class: 'mp-at' }, `  @ ${i.at[0]}, ${i.at[1]}`) : null);
    if (t) li.addEventListener('click', () => onPick(i));
    ul.append(li);
  }
}

/** asset index name -> record (hand > fix > src), like the map tabs */
export async function loadAssets(api) {
  const idx = new Map();
  let list = [];
  try { list = (await api.assets()) || []; } catch { list = []; }
  const rank = { hand: 0, fix: 1, src: 2 };
  for (const a of list) {
    const stem = String(a.path || '').split('/').pop().replace(/\.png$/i, '');
    for (const key of new Set([a.name, stem])) {
      if (!key) continue;
      const old = idx.get(key);
      if (!old || (rank[a.layer] ?? 9) < (rank[old.layer] ?? 9)) idx.set(key, a);
    }
  }
  return idx;
}

/** an image cache: get(name) -> {im, cw, ch, a} once loaded, else null (calls onload when it arrives) */
export function imageCache(api, assets, onload) {
  const imgs = new Map();
  return {
    assets,
    has(name) { return !!(this.assets.get(name) || this.assets.get(name + '_s')); },
    get(name) {
      const a = this.assets.get(name) || this.assets.get(name + '_s');
      if (!a) return null;
      const rel = String(a.path || '').startsWith(a.layer + '/') ? a.path.slice(a.layer.length + 1) : a.path;
      const url = api.assetUrl(a.layer, rel);
      let im = imgs.get(url);
      if (!im) {
        im = new Image();
        im.onload = () => onload && onload();
        im.src = url;
        imgs.set(url, im);
      }
      if (!im.complete || !im.naturalWidth) return null;
      return { im, a, cw: a.cell_w || a.w || im.naturalWidth, ch: a.cell_h || a.h || im.naturalHeight };
    },
  };
}
