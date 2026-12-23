// WORKSHOP app shell (docs/EDITOR_SPEC.md D2): tab bar, one lazily mounted panel per tab, ctx, toasts.
//
// A tab module: export default { id, title, mount(root, ctx, args), unmount?(), open?(args) }.
// Panels stay mounted when another tab is shown (unsaved work survives a tab switch).
// ctx = { api, meta, toast(msg, level), open(tabId, args), args, setDirty(bool) }, one ctx per tab:
//   ctx.args      the arguments of the latest open() of this tab (also passed to mount and open)
//   ctx.setDirty  marks the tab with an amber dot and asks before the page is closed (D84)
// Leaving a tab whose module (or ctx.setDirty) says dirty calls module.beforeLeave() first; false or a
// Promise of false cancels the switch. Keys 1-6 switch tabs, except in ASSETS and PIXEL (they use the
// digits): Alt+1..6 works everywhere.
import api from './api.js';
import { TABS, TITLES } from './tabs/index.js';
import { tabForKey, tabFromHash } from './lib/shell.js';

const $ = (sel) => document.querySelector(sel);
const el = (tag, attrs = {}, ...kids) => {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs)) {
    if (k === 'class') e.className = v;
    else if (k.startsWith('on')) e.addEventListener(k.slice(2), v);
    else e.setAttribute(k, v);
  }
  for (const c of kids) e.append(c);
  return e;
};

// ------------------------------------------------------------ toasts
const TOAST_MS = { info: 3500, ok: 3000, warn: 6000, error: 9000 };
function toast(msg, level = 'info') {
  const box = $('#toasts');
  const t = el('div', { class: `toast ${level}`, role: level === 'error' ? 'alert' : 'status' },
    el('div', { class: 't-msg' }, String(msg)),
    el('button', { class: 't-x', title: 'Close', onclick: () => close() }, '×'));
  box.append(t);
  while (box.children.length > 5) box.firstChild.remove();
  let timer = setTimeout(close, TOAST_MS[level] || 4000);
  t.addEventListener('mouseenter', () => clearTimeout(timer));
  t.addEventListener('mouseleave', () => { timer = setTimeout(close, 2000); });
  function close() {
    clearTimeout(timer);
    t.classList.add('leaving');
    setTimeout(() => t.remove(), 200);
  }
  if (level === 'error') console.error(msg);
}

// ------------------------------------------------------------ state
const meta = {};                     // filled in place, so tabs holding ctx.meta see refreshes
const tabs = new Map();              // id -> {id, title, mod, error, button, panel, ctx, mounted, dirty}
let current = null;

function setStatus(ok, text) {
  const s = $('#status');
  s.classList.toggle('ok', ok);
  s.classList.toggle('down', !ok);
  s.querySelector('.status-text').textContent = text;
}

async function refreshMeta(first = false) {
  try {
    const m = await api.meta();
    for (const k of Object.keys(meta)) delete meta[k];
    Object.assign(meta, m);
    setStatus(true, '127.0.0.1 · live');
  } catch (e) {
    setStatus(false, 'server offline');
    if (first) toast(`Cannot reach the WORKSHOP server: ${e.message}\nStart it with: make editor`, 'error');
  }
}

function missingPanel(t) {
  const err = t.error ? String(t.error.message || t.error) : '';
  const notThere = /Failed to fetch|Importing a module script failed|error loading dynamically|404|Cannot find module/i.test(err);
  return el('div', { class: 'missing-panel' },
    el('div', { class: 'big' }, '[ ', el('b', {}, '//'), ' ]'),
    el('h3', {}, `${t.title}: not built yet`),
    el('p', {}, 'This part of the WORKSHOP is still being written. It appears here as soon as ',
      el('code', {}, `tools/editor/web/js/tabs/${t.id}.js`), ' exists — reload the page then.'),
    notThere ? '' : el('pre', {}, err));
}

function makeCtx(t) {
  return {
    api, meta, toast,
    args: undefined,
    open: (id, args) => show(id, args),
    setDirty: (on) => {
      t.dirty = !!on;
      t.button.classList.toggle('dirty', t.dirty);
    },
  };
}

async function loadModule(t) {
  try {
    const m = await import(`./tabs/${t.id}.js`);
    t.mod = m.default || m;
    if (!t.mod || typeof t.mod.mount !== 'function') throw new Error(`tabs/${t.id}.js has no default export with mount()`);
    if (t.mod.title) {
      t.title = t.mod.title;
      t.button.querySelector('.tab-title').textContent = t.title;
    }
  } catch (e) {
    t.error = e;
    t.mod = null;
    t.button.classList.add('missing');
    t.button.title = `${t.title}: not built yet`;
  }
}

async function show(id, args) {
  const t = tabs.get(id);
  if (!t) { toast(`No tab "${id}"`, 'warn'); return; }
  if (current && current !== t) {
    // the tab being left may veto (unsaved work): module.beforeLeave() -> false / Promise<false>
    const m = current.mod;
    if (m && typeof m.beforeLeave === 'function' && (m.dirty || current.dirty)) {
      let ok = true;
      try { ok = (await m.beforeLeave()) !== false; } catch (e) { console.error(e); }
      if (!ok) return;
    }
    current.button.classList.remove('active');
    current.button.setAttribute('aria-selected', 'false');
    current.panel.classList.remove('active');
    try { current.mod?.hide?.(); } catch (e) { console.error(e); }
  }
  current = t;
  t.button.classList.add('active');
  t.button.setAttribute('aria-selected', 'true');
  t.panel.classList.add('active');
  if (location.hash !== `#${id}`) history.replaceState(null, '', `#${id}`);
  document.title = `${t.title} · WORKSHOP`;
  await t.loading;
  if (args !== undefined) t.ctx.args = args;
  if (!t.mod) {
    if (!t.mounted) { t.panel.replaceChildren(missingPanel(t)); t.mounted = true; }
    return;
  }
  if (!t.mounted) {
    t.mounted = true;
    const root = el('div', { class: 'tab-root', 'data-tab': id });
    t.panel.replaceChildren(root);
    try {
      await t.mod.mount(root, t.ctx, t.ctx.args);
    } catch (e) {
      console.error(e);
      t.panel.replaceChildren(el('div', { class: 'missing-panel' },
        el('div', { class: 'big' }, '[ ', el('b', {}, '!'), ' ]'),
        el('h3', {}, `${t.title} failed to start`),
        el('pre', {}, String(e.stack || e))));
      toast(`${t.title}: ${e.message}`, 'error');
    }
  } else {
    if (args !== undefined) {
      try { await t.mod.open?.(args); } catch (e) { toast(`${t.title}: ${e.message}`, 'error'); }
    }
    try { t.mod.show?.(); } catch (e) { console.error(e); }
  }
}

function buildShell() {
  const bar = $('#tabs');
  const panels = $('#panels');
  TABS.forEach((id, i) => {
    const t = { id, title: TITLES[id] || id, mod: null, error: null, mounted: false, dirty: false };
    t.button = el('button', { class: 'tab', role: 'tab', 'aria-selected': 'false', title: `${t.title} (${i + 1})`,
      onclick: () => show(id) },
      el('span', { class: 'kbd' }, String(i + 1)), el('span', { class: 'tab-title' }, t.title), el('span', { class: 'dirty-dot' }));
    t.panel = el('section', { class: 'panel-tab', role: 'tabpanel', 'data-tab': id },
      el('div', { class: 'tab-loading' }, 'LOADING…'));
    t.ctx = makeCtx(t);
    tabs.set(id, t);
    bar.append(t.button);
    panels.append(t.panel);
  });
}

async function start() {
  buildShell();
  await refreshMeta(true);
  for (const t of tabs.values()) t.loading = loadModule(t);
  show(tabFromHash(location.hash, TABS));
  window.addEventListener('keydown', (e) => {
    const id = tabForKey(e, TABS, current && current.id);
    if (id) { e.preventDefault(); show(id); }
  });
  window.addEventListener('hashchange', () => {
    const id = tabFromHash(location.hash, TABS);
    if (!current || current.id !== id) show(id).then(() => {
      if (current && location.hash !== `#${current.id}`) history.replaceState(null, '', `#${current.id}`);
    });
  });
  window.addEventListener('beforeunload', (e) => {
    if ([...tabs.values()].some((t) => t.dirty)) { e.preventDefault(); e.returnValue = ''; }
  });
  setInterval(() => refreshMeta(false), 20000);
  window.addEventListener('focus', () => refreshMeta(false));
}

start();
