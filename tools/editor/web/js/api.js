// Server API client (docs/EDITOR_SPEC.md 5). The tabs talk to the server only through this module.
// Every function returns a Promise; HTTP errors reject with an Error whose message is the server's text.
async function req(method, url, body, raw = false) {
  const opt = { method, headers: {} };
  if (body !== undefined) {
    if (body instanceof Blob || body instanceof ArrayBuffer || body instanceof Uint8Array) {
      opt.body = body; opt.headers['Content-Type'] = 'image/png';
    } else { opt.body = JSON.stringify(body); opt.headers['Content-Type'] = 'application/json'; }
  }
  const r = await fetch(url, opt);
  if (!r.ok) throw new Error(`${method} ${url}: ${r.status} ${await r.text()}`);
  if (raw) return r;
  const t = await r.text();
  return t ? JSON.parse(t) : null;
}
const enc = (s) => s.split('/').map(encodeURIComponent).join('/');

export const api = {
  meta: () => req('GET', '/api/meta'),
  // assets
  assets: () => req('GET', '/api/assets'),
  assetUrl: (layer, path) => `/assets/${layer}/${enc(path)}`,      // path relative to assets/<layer>/
  assetChecks: () => req('GET', '/api/assets/check'),
  saveHand: (path, pngBytes) => req('PUT', `/api/hand/${enc(path)}`, pngBytes),   // path like "player/player_idle_s.png"
  revertHand: (path) => req('DELETE', `/api/hand/${enc(path)}`),
  // maps: kind = 'rooms' | 'infil'
  mapList: (kind) => req('GET', `/api/maps/${kind}`),
  mapGet: (kind, name) => req('GET', `/api/maps/${kind}/${enc(name)}`),
  mapPut: (kind, name, doc) => req('PUT', `/api/maps/${kind}/${enc(name)}`, doc),   // -> {issues: [...]}
  mapDelete: (kind, name) => req('DELETE', `/api/maps/${kind}/${enc(name)}`),
  mapCheck: (kind, doc) => req('POST', `/api/maps/${kind}/check`, doc),             // -> [Issue]
  // data: name = 'enemies'
  dataGet: (name) => req('GET', `/api/data/${name}`),
  dataPut: (name, doc) => req('PUT', `/api/data/${name}`, doc),
  dataSchema: (name) => req('GET', `/api/data/${name}/schema`),
  // build: target = 'data' | 'assets'
  build: (target) => req('POST', `/api/build/${target}`),                         // -> {ok, log}
};
export default api;
