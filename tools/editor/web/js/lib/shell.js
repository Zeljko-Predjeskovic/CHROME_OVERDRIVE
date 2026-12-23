// App shell rules without the DOM (docs/EDITOR_SPEC.md D2, D3): which key opens which tab, and the
// tab named by the URL hash.

// Tabs that use the digit keys themselves (tools, frames): there only Alt+digit switches tabs.
export const DIGIT_TABS = ['assets', 'pixel'];

// The tab id a keydown opens, or null. Digits 1..n pick the n-th tab; not while typing, not with
// Ctrl/Cmd/Shift, not when a tab already handled the key (defaultPrevented), and not while a DIGIT_TABS tab
// is active. Alt+digit always works (e.code, because Alt changes e.key on a Mac).
export function tabForKey(e, tabs, active = null) {
  if (!e || e.defaultPrevented || e.ctrlKey || e.metaKey || e.shiftKey || e.repeat) return null;
  if (isTyping(e.target)) return null;
  const m = /^Digit([1-9])$/.exec(e.code || '') || (e.altKey ? null : /^([1-9])$/.exec(e.key || ''));
  if (!m) return null;
  if (!e.altKey && DIGIT_TABS.includes(active)) return null;
  return tabs[Number(m[1]) - 1] || null;
}

export function isTyping(el) {
  if (!el) return false;
  if (el.isContentEditable) return true;
  const tag = (el.tagName || '').toUpperCase();
  if (tag === 'TEXTAREA' || tag === 'SELECT') return true;
  if (tag !== 'INPUT') return false;
  const t = (el.type || 'text').toLowerCase();
  return !['checkbox', 'radio', 'button', 'submit', 'range', 'color', 'reset'].includes(t);
}

// '#enemies' -> 'enemies' when it is a tab, else the first tab.
export function tabFromHash(hash, tabs) {
  const id = String(hash || '').replace(/^#/, '').split('?')[0];
  return tabs.includes(id) ? id : tabs[0];
}
