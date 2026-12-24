// The editor's tabs in bar order (docs/EDITOR_SPEC.md D2, docs/CITY_SPEC.md 8.6). app.js imports ./<id>.js for
// each id; keys 1-9 (Alt+1-9 in ASSETS and PIXEL) switch to the first nine. TITLES are shown until (or if) a
// tab's module does not load.
export const TABS = ['rooms', 'infil', 'assets', 'pixel', 'enemies', 'build', 'city', 'dialogue', 'jobs'];
export const TITLES = {
  rooms: 'Maps · Run rooms',
  infil: 'Maps · Infiltration',
  assets: 'Assets',
  pixel: 'Pixel',
  enemies: 'Enemies',
  build: 'Build',
  city: 'City',
  dialogue: 'Dialogue',
  jobs: 'Jobs & lore',
};
export default TABS;
