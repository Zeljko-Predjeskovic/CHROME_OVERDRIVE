// ENEMIES tab (docs/EDITOR_SPEC.md D17, D18): a form built from data/enemies.schema.json for
// data/enemies.json. Sidebar = records (punk, gunslinger, …), main = their fields grouped, each with
// limits, description tooltip, the saved value when changed, and validation. The rules live in
// lib/schema_form.js.
import { fields, groups, validateValue, validateAll, diff, getPath, setPath, parseInput, label } from '../lib/schema_form.js';

const h = (tag, attrs = {}, ...kids) => {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs)) {
    if (k === 'class') e.className = v;
    else if (k.startsWith('on')) e.addEventListener(k.slice(2), v);
    else if (k === 'value') e.value = v;
    else if (k === 'checked') e.checked = !!v;
    else if (v !== false && v != null) e.setAttribute(k, v === true ? '' : v);
  }
  for (const c of kids) if (c != null && c !== false) e.append(c);
  return e;
};
const fmt = (v) => (v === undefined ? '—' : typeof v === 'string' ? `"${v}"` : JSON.stringify(v));
const pkey = (path) => path.join('.');

export default {
  id: 'enemies',
  title: 'Enemies',
  async mount(root, ctx) {
    const S = { schema: null, saved: null, cur: null, record: null, filter: '', issues: [], saving: false };
    const side = h('div', { class: 'side enemy-side' });
    const main = h('div', { class: 'main' });
    const countBadge = h('span', { class: 'badge dim' }, 'no changes');
    const errBadge = h('span', { class: 'badge error hidden' });
    const saveBtn = h('button', { class: 'btn primary', disabled: true, title: 'Save data/enemies.json (Ctrl/⌘+S)', onclick: () => save() }, 'Save');
    const revertBtn = h('button', { class: 'btn ghost', disabled: true, onclick: () => revertAll() }, 'Revert all');
    const search = h('input', { class: 'input', type: 'search', placeholder: 'Filter fields…', 'aria-label': 'Filter fields',
      oninput: (e) => { S.filter = e.target.value.trim().toLowerCase(); renderMain(); } });
    root.append(
      h('div', { class: 'toolbar' },
        h('h2', {}, 'Enemy data'), h('span', { class: 'chip' }, 'data/enemies.json'),
        countBadge, errBadge, h('span', { class: 'grow' }),
        h('div', { class: 'search' }, search), revertBtn, saveBtn),
      h('div', { class: 'split' }, side, main));

    root.addEventListener('keydown', (e) => {
      if ((e.metaKey || e.ctrlKey) && e.key.toLowerCase() === 's') { e.preventDefault(); save(); }
    });
    // Ctrl/⌘+S also when the focus is outside an input but this tab is shown
    const onKey = (e) => {
      if (!root.isConnected || !root.offsetParent) return;
      if ((e.metaKey || e.ctrlKey) && e.key.toLowerCase() === 's' && !e.defaultPrevented) { e.preventDefault(); save(); }
    };
    window.addEventListener('keydown', onKey);
    this._off = () => window.removeEventListener('keydown', onKey);

    async function load() {
      main.replaceChildren(h('div', { class: 'tab-loading' }, 'LOADING…'));
      side.replaceChildren();
      try {
        const [schema, data] = await Promise.all([ctx.api.dataSchema('enemies'), ctx.api.dataGet('enemies')]);
        S.schema = schema; S.saved = data; S.cur = data; S.issues = [];
        const recs = records();
        if (!recs.includes(S.record)) S.record = recs[0] ?? null;
        render();
      } catch (e) {
        main.replaceChildren(h('div', { class: 'empty' },
          h('div', { class: 'glyph' }, '{ }'),
          h('h3', {}, 'No enemy data yet'),
          h('p', {}, 'This tab edits ', h('code', {}, 'data/enemies.json'), ' with the form described by ',
            h('code', {}, 'data/enemies.schema.json'), '. One of them is not there yet.'),
          h('p', { class: 'muted mono' }, e.message),
          h('button', { class: 'btn', onclick: load }, 'Try again')));
      }
    }

    const allFields = () => fields(S.schema, S.cur);
    function records() {
      const out = [];
      for (const f of fields(S.schema, S.cur)) {
        const r = f.path.length > 1 ? String(f.path[0]) : '';
        if (!out.includes(r)) out.push(r);
      }
      return out;
    }
    const changes = () => diff(S.saved, S.cur);
    const errors = () => validateAll(S.schema, S.cur);

    function recordTitle(r) {
      if (r === '') return 'General';
      return label(r, (S.schema.properties || {})[r]);
    }

    function renderHeader() {
      const ch = changes(), er = errors();
      countBadge.className = `badge ${ch.length ? 'warn' : 'dim'}`;
      countBadge.textContent = ch.length ? `${ch.length} change${ch.length === 1 ? '' : 's'}` : 'no changes';
      errBadge.classList.toggle('hidden', !er.length);
      errBadge.textContent = `${er.length} invalid`;
      saveBtn.disabled = !ch.length || S.saving;
      revertBtn.disabled = !ch.length || S.saving;
      ctx.setDirty?.(ch.length > 0);
    }

    function renderSide() {
      const ch = changes(), er = errors();
      const count = (list, r) => list.filter((d) => (d.path.length > 1 ? String(d.path[0]) : '') === r).length;
      const items = records().map((r) => {
        const nc = count(ch, r), ne = count(er, r);
        return h('div', { class: `list-item${r === S.record ? ' active' : ''}`, onclick: () => { S.record = r; render(); } },
          h('span', { class: 'grow' }, recordTitle(r)),
          ne ? h('span', { class: 'badge error' }, String(ne)) : null,
          nc ? h('span', { class: 'badge warn' }, `${nc}●`) : null);
      });
      const diffItems = ch.map((d) => h('div', { class: 'list-item', title: 'Jump to the field',
        onclick: () => jump(d.path) },
        h('span', { class: 'grow' }, pkey(d.path)),
        h('span', { class: 'from' }, fmt(d.from)), '→', h('span', { class: 'to' }, fmt(d.to))));
      side.replaceChildren(
        h('div', { class: 'section-title' }, 'Records'), h('div', { class: 'list' }, ...items),
        h('div', { class: 'section-title' }, `Unsaved changes${ch.length ? ` · ${ch.length}` : ''}`),
        ch.length ? h('div', { class: 'list diff-list' }, ...diffItems) : h('div', { class: 'muted', style: 'padding:0 6px' }, 'Nothing changed.'));
    }

    function jump(path) {
      S.record = path.length > 1 ? String(path[0]) : '';
      S.filter = ''; search.value = '';
      render();
      const row = main.querySelector(`[data-path="${CSS.escape(pkey(path))}"]`);
      if (row) {
        row.scrollIntoView({ block: 'center', behavior: 'smooth' });
        row.classList.remove('flash'); void row.offsetWidth; row.classList.add('flash');
        row.querySelector('input,select')?.focus();
      }
    }

    function fieldRow(f, savedMap) {
      const k = pkey(f.path);
      const value = getPath(S.cur, f.path);
      const was = savedMap.has(k) ? savedMap.get(k) : value;
      const changed = !Object.is(was, value) && JSON.stringify(was) !== JSON.stringify(value);
      const err = validateValue(f, value);
      const range = f.minimum !== undefined || f.maximum !== undefined
        ? `${f.minimum ?? '−∞'} … ${f.maximum ?? '∞'}` : '';
      const tip = [f.description, range && `range ${range}`, `${k} · ${f.type}`].filter(Boolean).join('\n');
      let input;
      const set = (v) => { S.cur = setPath(S.cur, f.path, v); update(f, row); };
      if (f.enum) {
        input = h('select', { class: 'select', onchange: (e) => set(f.type === 'integer' || f.type === 'number' ? Number(e.target.value) : e.target.value) },
          ...f.enum.map((o) => { const opt = h('option', { value: String(o) }, String(o)); opt.selected = o === value; return opt; }));
      } else if (f.type === 'boolean') {
        input = h('input', { type: 'checkbox', checked: value === true, onchange: (e) => set(e.target.checked) });
      } else if (f.type === 'integer' || f.type === 'number') {
        input = h('input', { class: 'input num', type: 'number', value: value ?? '', step: f.type === 'integer' ? '1' : 'any',
          min: f.minimum, max: f.maximum, 'aria-label': f.title,
          oninput: (e) => set(parseInput(f, e.target.value)) });
      } else {
        input = h('input', { class: 'input', type: 'text', value: value ?? '', 'aria-label': f.title, oninput: (e) => set(e.target.value) });
      }
      input.classList.toggle('invalid', !!err);
      input.classList.toggle('changed', changed);
      const meta = h('div', { class: 'f-meta' },
        range ? h('span', { class: 'range' }, range) : null,
        changed ? h('span', { class: 'was' }, `was ${fmt(was)}`) : null,
        changed ? h('button', { class: 'btn small ghost', title: 'Back to the saved value', onclick: () => {
          S.cur = was === undefined ? S.cur : setPath(S.cur, f.path, was); render(); } }, '↺') : null,
        err ? h('span', { class: 'err' }, err) : null);
      const row = h('div', { class: 'form-row', 'data-path': k },
        h('div', { class: 'f-label', title: tip },
          h('span', {}, f.title), f.required ? h('span', { class: 'req', title: 'required' }, '*') : null,
          h('span', { class: 'key' }, String(f.key))),
        h('div', { class: 'f-input' }, input), meta);
      return row;
    }

    // after an edit: redraw only this row's state + the header/sidebar (keeps focus in the input)
    function update(f, row) {
      const savedMap = new Map(fields(S.schema, S.saved).map((x) => [pkey(x.path), getPath(S.saved, x.path)]));
      const fresh = fieldRow(f, savedMap);
      const input = row.querySelector('.f-input > *');
      const freshInput = fresh.querySelector('.f-input > *');
      input.className = freshInput.className;
      row.replaceChild(fresh.lastChild, row.lastChild);
      renderHeader(); renderSide();
    }

    function renderMain() {
      if (!S.schema) return;
      const savedMap = new Map(fields(S.schema, S.saved).map((x) => [pkey(x.path), getPath(S.saved, x.path)]));
      const fs = allFields().filter((f) => (f.path.length > 1 ? String(f.path[0]) : '') === S.record)
        .filter((f) => !S.filter || pkey(f.path).toLowerCase().includes(S.filter) || f.title.toLowerCase().includes(S.filter)
          || (f.description || '').toLowerCase().includes(S.filter));
      const gs = groups(fs, S.schema);
      const issues = S.issues.length ? h('div', { class: 'card issues' },
        h('div', { class: 'card-head' }, 'Checks from the last save', h('span', { class: 'grow' }),
          h('button', { class: 'btn small ghost', onclick: () => { S.issues = []; renderMain(); } }, 'Hide')),
        h('div', { class: 'card-body list' }, ...S.issues.map((i) => h('div', { class: 'list-item' },
          h('span', { class: `badge ${i.level === 'error' ? 'error' : 'warn'}` }, i.level), h('span', { class: 'grow', style: 'white-space:normal' }, i.msg))))) : null;
      const recSchema = S.record ? (S.schema.properties || {})[S.record] : null;
      main.replaceChildren(...[
        issues,
        h('div', { class: 'row', style: 'margin-bottom:12px' },
          h('h2', { class: 'tab-title-h', style: 'font-size:18px' }, recordTitle(S.record)),
          recSchema?.description ? h('span', { class: 'muted' }, recSchema.description) : null),
        gs.length ? null : h('div', { class: 'empty' }, h('p', {}, S.filter ? 'No field matches the filter.' : 'No fields.')),
        ...gs.map((g) => h('div', { class: 'card enemy-group' },
          h('div', { class: 'card-head' }, g.title, h('span', { class: 'grow' }), h('span', { class: 'path' }, g.id || '(root)')),
          g.description && g.path.length > 1 ? h('div', { class: 'card-body muted', style: 'padding-bottom:0' }, g.description) : null,
          h('div', { class: 'form-grid' }, ...g.fields.map((f) => fieldRow(f, savedMap)))))].filter(Boolean));
    }

    function render() { renderHeader(); renderSide(); renderMain(); }

    function revertAll() {
      S.cur = S.saved;
      render();
      ctx.toast('Back to the saved enemy data', 'info');
    }

    async function save() {
      if (S.saving || !changes().length) return;
      const er = errors();
      if (er.length && !confirm(`${er.length} field(s) are invalid; \`make data\` will refuse them.\nSave anyway?`)) return;
      S.saving = true; saveBtn.classList.add('busy'); renderHeader();
      try {
        const r = await ctx.api.dataPut('enemies', S.cur);
        S.saved = S.cur;
        S.issues = (r && r.issues) || [];
        const bad = S.issues.filter((i) => i.level === 'error').length;
        ctx.toast(bad ? `Saved, but ${bad} error(s): see the checks` : 'Saved data/enemies.json — run BUILD › make data next',
          bad ? 'warn' : 'ok');
      } catch (e) {
        ctx.toast(`Save failed: ${e.message}`, 'error');
      } finally {
        S.saving = false; saveBtn.classList.remove('busy');
        render();
      }
    }

    await load();
  },
  unmount() { this._off?.(); },
};
