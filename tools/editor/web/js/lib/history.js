// Undo/redo of whole snapshots (docs/EDITOR_SPEC.md D3, D15). DOM-free; shared by the map and pixel tabs.
// push(state) after each finished edit; undo()/redo() return the state to show, or null.
export class History {
  constructor(initial, limit = 100) {
    this.limit = limit;
    this.past = [];
    this.future = [];
    this.now = clone(initial);
  }
  push(state) {
    this.past.push(this.now);
    if (this.past.length > this.limit) this.past.shift();
    this.now = clone(state);
    this.future = [];
  }
  undo() {
    if (!this.past.length) return null;
    this.future.push(this.now);
    this.now = this.past.pop();
    return clone(this.now);
  }
  redo() {
    if (!this.future.length) return null;
    this.past.push(this.now);
    this.now = this.future.pop();
    return clone(this.now);
  }
  get canUndo() { return this.past.length > 0; }
  get canRedo() { return this.future.length > 0; }
}
// typed arrays (pixels) are copied as typed arrays, everything else as JSON
function clone(s) {
  if (ArrayBuffer.isView(s)) return s.slice();
  return s === undefined ? undefined : JSON.parse(JSON.stringify(s));
}
