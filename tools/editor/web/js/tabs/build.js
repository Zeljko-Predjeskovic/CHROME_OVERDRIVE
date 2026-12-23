// BUILD tab (docs/EDITOR_SPEC.md D19): `make data` (validation report + generated C) and
// `make assets` (chrome.pak), with the log, then what to do on the PSP side.
const h = (tag, attrs = {}, ...kids) => {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs)) {
    if (k === 'class') e.className = v;
    else if (k.startsWith('on')) e.addEventListener(k.slice(2), v);
    else if (v !== false && v != null) e.setAttribute(k, v === true ? '' : v);
  }
  for (const c of kids) if (c != null && c !== false) e.append(c);
  return e;
};

const TARGETS = [
  {
    id: 'data', title: 'Generate content', cmd: 'make data',
    text: 'Validates every map and data/enemies.json and writes the generated C in src/gen/. Any error stops it and nothing is written.',
    button: 'Run make data',
  },
  {
    id: 'assets', title: 'Pack the art', cmd: 'make assets',
    text: 'Packs assets/hand → fix → src into assets/build/chrome.pak and the XMB images. Hand-painted files win.',
    button: 'Run make assets',
  },
];

function lineClass(line) {
  if (/^\[.*(exit 0|up to date)/.test(line)) return 'l-ok';
  if (/^\[/.test(line)) return 'l-cmd';
  if (/\berror\b|Error|FAIL|Traceback|\*\*\*|timed out|cannot/.test(line)) return 'l-err';
  if (/\bwarn(ing)?\b/i.test(line)) return 'l-warn';
  if (/^(written|chrome\.pak):/.test(line)) return 'l-ok';
  return '';
}

function renderLog(pre, text) {
  pre.replaceChildren(...text.split('\n').map((l) => {
    const c = lineClass(l);
    return c ? h('span', { class: c }, l + '\n') : document.createTextNode(l + '\n');
  }));
  pre.scrollTop = pre.scrollHeight;
}

export default {
  id: 'build',
  title: 'Build',
  mount(root, ctx) {
    const state = { running: null };
    const cards = {};
    const log = h('pre', { class: 'log', 'aria-live': 'polite' },
      h('span', { class: 'muted' }, 'Run a target to see its log here.'));
    const logTitle = h('span', {}, 'Log');
    const copyBtn = h('button', { class: 'btn small ghost', onclick: () => {
      navigator.clipboard?.writeText(log.textContent).then(() => ctx.toast('Log copied', 'ok'));
    } }, 'Copy');
    const next = h('div', { class: 'card next-steps hidden' },
      h('div', { class: 'card-head' }, h('span', { class: 'badge ok' }, 'NEXT'), 'Put it on the PSP'),
      h('div', { class: 'card-body' }, h('ol', {},
        h('li', {}, 'Rebuild the EBOOT: ', h('code', {}, 'make'), ' (needs the PSPSDK; ', h('code', {}, 'make RELEASE=1'), ' for a release build).'),
        h('li', {}, 'Copy ', h('code', {}, 'dist/PSP/GAME/CHROME/'), ' to the Memory Stick, or load ', h('code', {}, 'EBOOT.PBP'), ' in PPSSPP.'),
        h('li', {}, 'Commit the changed ', h('code', {}, 'data/'), ', ', h('code', {}, 'src/gen/'), ' and ', h('code', {}, 'assets/hand/'), ' files.'))));

    const checks = h('div', { class: 'row' }, h('span', { class: 'muted' }, 'Asset checks: '), h('span', { class: 'badge dim' }, '…'));

    async function loadChecks() {
      try {
        const list = await ctx.api.assetChecks();
        const err = list.filter((c) => c.level === 'error').length;
        const warn = list.length - err;
        checks.replaceChildren(h('span', { class: 'muted' }, 'Asset checks: '),
          h('span', { class: `badge ${err ? 'error' : 'ok'}` }, `${err} error${err === 1 ? '' : 's'}`),
          h('span', { class: `badge ${warn ? 'warn' : 'ok'}` }, `${warn} warning${warn === 1 ? '' : 's'}`),
          h('button', { class: 'btn small ghost', onclick: () => ctx.open('assets', { filter: 'issues' }) }, 'Show in ASSETS →'));
      } catch (e) {
        checks.replaceChildren(h('span', { class: 'muted' }, 'Asset checks: '), h('span', { class: 'badge dim' }, 'unavailable'));
      }
    }

    async function run(t) {
      if (state.running) return;
      state.running = t.id;
      for (const c of Object.values(cards)) c.btn.disabled = true;
      const card = cards[t.id];
      card.btn.classList.add('busy');
      card.status.replaceChildren(h('span', { class: 'badge info' }, 'RUNNING'));
      next.classList.add('hidden');
      logTitle.textContent = `Log · ${t.cmd}`;
      renderLog(log, `[${t.cmd} …]`);
      const t0 = performance.now();
      const tick = setInterval(() => {
        card.time.textContent = `${((performance.now() - t0) / 1000).toFixed(0)} s`;
      }, 500);
      try {
        const r = await ctx.api.build(t.id);
        renderLog(log, r.log || '(no output)');
        card.status.replaceChildren(h('span', { class: `badge ${r.ok ? 'ok' : 'error'}` }, r.ok ? 'OK' : 'FAILED'));
        ctx.toast(`${t.cmd}: ${r.ok ? 'done' : 'failed — see the log'}`, r.ok ? 'ok' : 'error');
        if (r.ok) next.classList.remove('hidden');
        if (t.id === 'assets') loadChecks();
      } catch (e) {
        renderLog(log, String(e.message));
        card.status.replaceChildren(h('span', { class: 'badge error' }, 'ERROR'));
        ctx.toast(`${t.cmd}: ${e.message}`, 'error');
      } finally {
        clearInterval(tick);
        card.time.textContent = `${((performance.now() - t0) / 1000).toFixed(1)} s`;
        card.btn.classList.remove('busy');
        for (const c of Object.values(cards)) c.btn.disabled = false;
        state.running = null;
      }
    }

    const grid = h('div', { class: 'build-grid' }, ...TARGETS.map((t) => {
      const btn = h('button', { class: 'btn primary', onclick: () => run(t) }, t.button);
      const status = h('span', {});
      const time = h('span', { class: 'muted num' });
      cards[t.id] = { btn, status, time };
      return h('div', { class: 'card build-card' },
        h('div', { class: 'card-head' }, t.title, h('span', { class: 'grow' }), h('span', { class: 'target' }, t.cmd)),
        h('div', { class: 'card-body' }, h('p', {}, t.text), btn,
          h('div', { class: 'meta-line' }, status, time)));
    }));

    root.append(
      h('div', { class: 'toolbar' }, h('h2', {}, 'Build'),
        h('span', { class: 'muted' }, 'turn the edited content into what the game loads'),
        h('span', { class: 'grow' }), checks),
      h('div', { class: 'split' }, h('div', { class: 'main' },
        grid, next,
        h('div', { class: 'card build-log-wrap' },
          h('div', { class: 'card-head' }, logTitle, h('span', { class: 'grow' }), copyBtn),
          h('div', { class: 'card-body' }, log)))));
    loadChecks();
    this._reload = loadChecks;
  },
  show() { this._reload?.(); },
};
