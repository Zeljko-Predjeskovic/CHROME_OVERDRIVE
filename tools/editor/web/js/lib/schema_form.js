// Schema-driven form model (docs/EDITOR_SPEC.md D18). DOM-free: the ENEMIES tab renders what these
// functions return. Schema subset: type, enum, minimum, maximum, description, title, properties,
// items, required.

// A readable label: the schema's title, else the key with '_' as spaces and a capital first letter.
export function label(key, sch) {
  if (sch && sch.title) return sch.title;
  const s = String(key).replace(/_/g, ' ');
  return s.charAt(0).toUpperCase() + s.slice(1);
}

// Every primitive leaf of `value` as described by `schema`, in schema order. Arrays give one field
// per present item. A field: {path, key, title, description, type, enum, minimum, maximum, required}.
export function fields(schema, value, path = [], required = false) {
  const t = schema && schema.type;
  if (t === 'object') {
    const out = [];
    const req = new Set(schema.required || []);
    for (const [k, sub] of Object.entries(schema.properties || {})) {
      const v = value && typeof value === 'object' ? value[k] : undefined;
      out.push(...fields(sub, v, [...path, k], req.has(k)));
    }
    return out;
  }
  if (t === 'array') {
    const items = Array.isArray(value) ? value : [];
    return items.flatMap((v, i) => fields(schema.items || {}, v, [...path, i], true));
  }
  const key = path.length ? path[path.length - 1] : '';
  return [{
    path, key, title: typeof key === 'number' ? `#${key}` : label(key, schema),
    description: schema.description || '', type: t || 'string', enum: schema.enum,
    minimum: schema.minimum, maximum: schema.maximum, required,
  }];
}

function subschema(schema, path) {
  let s = schema;
  for (const p of path) {
    if (!s) return undefined;
    s = s.type === 'array' ? s.items : (s.properties || {})[p];
  }
  return s;
}

// Fields grouped by their parent object or array: [{id, path, title, description, fields}] in the
// order the fields come. The title chains the parents' labels ("Street punk › Drops").
export function groups(fieldList, schema) {
  const out = [];
  const byId = new Map();
  for (const f of fieldList) {
    const parent = f.path.slice(0, -1);
    const id = parent.join('.');
    let g = byId.get(id);
    if (!g) {
      const titles = parent.map((p, i) => {
        if (typeof p === 'number') return `#${p}`;
        return label(p, subschema(schema, parent.slice(0, i + 1)));
      });
      const own = subschema(schema, parent) || {};
      g = { id, path: parent, title: titles.join(' › ') || 'General', description: own.description || '', fields: [] };
      byId.set(id, g);
      out.push(g);
    }
    g.fields.push(f);
  }
  return out;
}

const TYPE_OK = {
  integer: (v) => typeof v === 'number' && Number.isInteger(v),
  number: (v) => typeof v === 'number' && Number.isFinite(v),
  string: (v) => typeof v === 'string',
  boolean: (v) => typeof v === 'boolean',
};
const TYPE_MSG = { integer: 'a whole number', number: 'a number', string: 'text', boolean: 'true or false' };

// One leaf value against its field: an error message, or null when it is fine.
export function validateValue(field, v) {
  if (v === undefined || v === null || (typeof v === 'number' && Number.isNaN(v) && field.required)) {
    return field.required ? 'required' : null;
  }
  const ok = TYPE_OK[field.type];
  if (ok && !ok(v)) {
    if (field.type === 'integer' && typeof v === 'number' && Number.isFinite(v)) return 'must be a whole number';
    return `must be ${TYPE_MSG[field.type]}`;
  }
  if (field.enum && !field.enum.includes(v)) return `must be one of ${field.enum.join(', ')}`;
  if (typeof v === 'number') {
    if (field.minimum !== undefined && v < field.minimum) return `must be ≥ ${field.minimum}`;
    if (field.maximum !== undefined && v > field.maximum) return `must be ≤ ${field.maximum}`;
  }
  return null;
}

// The whole document: [{path, msg}], including missing required objects and wrong container types.
export function validateAll(schema, value, path = []) {
  const t = schema && schema.type;
  if (t === 'object') {
    if (!value || typeof value !== 'object' || Array.isArray(value)) return [{ path, msg: 'must be an object' }];
    const out = [];
    const req = new Set(schema.required || []);
    for (const [k, sub] of Object.entries(schema.properties || {})) {
      if (!(k in value)) {
        if (req.has(k)) out.push({ path: [...path, k], msg: 'required' });
        continue;
      }
      out.push(...validateAll(sub, value[k], [...path, k]));
    }
    return out;
  }
  if (t === 'array') {
    if (!Array.isArray(value)) return [{ path, msg: 'must be a list' }];
    return value.flatMap((v, i) => validateAll(schema.items || {}, v, [...path, i]));
  }
  const msg = validateValue({ ...schema, type: t || 'string', required: true }, value);
  return msg ? [{ path, msg }] : [];
}

export function getPath(obj, path) {
  let o = obj;
  for (const p of path) {
    if (o === null || o === undefined || typeof o !== 'object') return undefined;
    o = o[p];
  }
  return o;
}

// A copy of obj with path set to v; branches off the path are shared, missing objects are created.
export function setPath(obj, path, v) {
  if (!path.length) return v;
  const [head, ...rest] = path;
  const base = obj === null || obj === undefined || typeof obj !== 'object'
    ? (typeof head === 'number' ? [] : {})
    : obj;
  const copy = Array.isArray(base) ? base.slice() : { ...base };
  copy[head] = setPath(base[head], rest, v);
  return copy;
}

function isObj(v) { return v !== null && typeof v === 'object'; }

// Leaf differences between the saved and the current document: [{path, from, to}] (path as strings
// for object keys, array indices as strings too when they come from Object.keys).
export function diff(saved, current, path = []) {
  if (isObj(saved) && isObj(current) && Array.isArray(saved) === Array.isArray(current)) {
    const keys = [...Object.keys(saved)];
    for (const k of Object.keys(current)) if (!keys.includes(k)) keys.push(k);
    return keys.flatMap((k) => diff(saved[k], current[k], [...path, k]));
  }
  if (isObj(saved) || isObj(current)) {
    return JSON.stringify(saved) === JSON.stringify(current) ? [] : [{ path, from: saved, to: current }];
  }
  return Object.is(saved, current) ? [] : [{ path, from: saved, to: current }];
}

// Text (or a checkbox state) from an input to the field's type. Numbers accept a decimal comma.
export function parseInput(field, raw) {
  if (field.type === 'boolean') return raw === true || raw === 'true';
  if (field.type === 'integer' || field.type === 'number') {
    const s = String(raw).trim().replace(',', '.');
    if (s === '') return NaN;
    return Number(s);
  }
  return String(raw);
}
