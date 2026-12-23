// The editor's tabs in bar order (docs/EDITOR_SPEC.md D2). app.js imports ./<id>.js for each id;
// keys 1-6 (Alt+1-6 in ASSETS and PIXEL) switch to them. TITLES are shown until (or if) a tab's module does not load.
export const TABS = ['rooms', 'infil', 'assets', 'pixel', 'enemies', 'build'];
export const TITLES = {
  rooms: 'Maps · Run rooms',
  infil: 'Maps · Infiltration',
  assets: 'Assets',
  pixel: 'Pixel',
  enemies: 'Enemies',
  build: 'Build',
};
export default TABS;
