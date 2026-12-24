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
  // maps: kind = 'rooms' | 'infil' | 'city' (data/city) | 'dialogue' (data/dialogue, the file name is the doc's id)
  mapList: (kind) => req('GET', `/api/maps/${kind}`),
  mapGet: (kind, name) => req('GET', `/api/maps/${kind}/${enc(name)}`),
  mapPut: (kind, name, doc) => req('PUT', `/api/maps/${kind}/${enc(name)}`, doc),   // -> {issues: [...]}
  mapDelete: (kind, name) => req('DELETE', `/api/maps/${kind}/${enc(name)}`),
  mapCheck: (kind, doc) => req('POST', `/api/maps/${kind}/check`, doc),             // -> [Issue]
  // data: name = 'enemies' | 'jobs' | 'lore' (a missing file rejects with 404)
  dataGet: (name) => req('GET', `/api/data/${name}`),
  dataPut: (name, doc) => req('PUT', `/api/data/${name}`, doc),                    // -> {ok, issues}
  dataSchema: (name) => req('GET', `/api/data/${name}/schema`),
  // the open city (docs/CITY_SPEC.md C6-C17, C32; 8.6 C90): shorthands for the rows above
  cityList: () => req('GET', '/api/maps/city'),
  cityGet: (name) => req('GET', `/api/maps/city/${enc(name)}`),
  cityPut: (name, doc) => req('PUT', `/api/maps/city/${enc(name)}`, doc),
  cityCheck: (doc) => req('POST', '/api/maps/city/check', doc),
  dialogueList: () => req('GET', '/api/maps/dialogue'),
  dialogueGet: (id) => req('GET', `/api/maps/dialogue/${enc(id)}`),
  dialoguePut: (id, doc) => req('PUT', `/api/maps/dialogue/${enc(id)}`, doc),
  dialogueDelete: (id) => req('DELETE', `/api/maps/dialogue/${enc(id)}`),
  dialogueCheck: (doc) => req('POST', '/api/maps/dialogue/check', doc),
  jobsGet: () => req('GET', '/api/data/jobs'),
  jobsPut: (doc) => req('PUT', '/api/data/jobs', doc),
  loreGet: () => req('GET', '/api/data/lore'),
  lorePut: (doc) => req('PUT', '/api/data/lore', doc),
  // build: target = 'data' | 'assets'
  build: (target) => req('POST', `/api/build/${target}`),                         // -> {ok, log}
};
export default api;
