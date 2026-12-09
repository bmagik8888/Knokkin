/* ============================================================
   OX8 / OBSIDIAN-style 808 engine — data
   94 names: 6 originals + 88 new to choose from.
   ============================================================ */

const INK = '#20201E';

/* ---------- colour helpers ---------- */
function hex2rgb(h) {
  h = h.replace('#', '');
  if (h.length === 3) h = h[0] + h[0] + h[1] + h[1] + h[2] + h[2];
  return [parseInt(h.slice(0, 2), 16), parseInt(h.slice(2, 4), 16), parseInt(h.slice(4, 6), 16)];
}
function rgb2hex(r, g, b) {
  var f = function (v) { return Math.max(0, Math.min(255, Math.round(v))).toString(16).padStart(2, '0'); };
  return '#' + f(r) + f(g) + f(b);
}
function mix(hex, target, amt) {
  var a = hex2rgb(hex), b = hex2rgb(target);
  return rgb2hex(a[0] + (b[0] - a[0]) * amt, a[1] + (b[1] - a[1]) * amt, a[2] + (b[2] - a[2]) * amt);
}
function rgba(hex, a) {
  var c = hex2rgb(hex);
  return 'rgba(' + c[0] + ',' + c[1] + ',' + c[2] + ',' + a + ')';
}

/* ---------- the bank: [name, category, paint, accent, tail, tailType, subs] ---------- */
var RAW = [
  /* originals */
  ['OX8', 'ORIGINAL', '#E6E1D6', '#E9A93C', '#DE4B3F', 'rect', 'duo'],
  ['Candy 808', 'ORIGINAL', '#BADF4C', '#E8433F', '#E8433F', 'split', 'quad'],
  ['Bubble', 'ORIGINAL', '#63C9C2', '#F0C24B', '#E24C46', 'round', 'solo'],
  ['Slab Sound', 'ORIGINAL', '#E87A2E', '#F6D06B', '#D93A2B', 'rect', 'duo'],
  ['Memphis Tape', 'ORIGINAL', '#CC3A34', '#F0C24B', '#FF5A4D', 'split', 'duo'],
  ['Low Country', 'ORIGINAL', '#2E5A46', '#E8C46A', '#E24C46', 'round', 'solo'],

  /* --- URBAN (10) --- */
  ['Block Party', 'URBAN', '#E2543C', '#F5C445', '#E03B2E', 'rect', 'duo'],
  ['Trap House', 'URBAN', '#7A3B2E', '#E8A33C', '#E04A38', 'split', 'solo'],
  ['Neon Alley', 'URBAN', '#2E3A8C', '#F050C8', '#F0479E', 'round', 'quad'],
  ['Corner Store', 'URBAN', '#C8A24A', '#E8513C', '#D93A2B', 'rect', 'duo'],
  ['Gas Station', 'URBAN', '#4E8B6A', '#F2D06B', '#E24C46', 'rect', 'duo'],
  ['Back Lot', 'URBAN', '#5A5E66', '#E9A93C', '#DE4B3F', 'split', 'quad'],
  ['Curb Crawl', 'URBAN', '#7B4FD1', '#F2D06B', '#F0479E', 'round', 'solo'],
  ['Southside', 'URBAN', '#2B6E8F', '#F0C24B', '#E24C46', 'rect', 'duo'],
  ['Hood Night', 'URBAN', '#1F2A44', '#E9A93C', '#DE4B3F', 'round', 'quad'],
  ['Project Blues', 'URBAN', '#3A5FA8', '#F2E2A8', '#E04A38', 'split', 'solo'],

  /* --- MUSIC (12) --- */
  ['Phonk', 'MUSIC', '#9270E4', '#F060D0', '#F0479E', 'round', 'quad'],
  ['Drill', 'MUSIC', '#3B7F6E', '#E8D24A', '#E24C46', 'split', 'duo'],
  ['R&B', 'MUSIC', '#6A3E7A', '#F2C6D8', '#E04A38', 'round', 'solo'],
  ['Trap', 'MUSIC', '#B33B3B', '#E9C46A', '#D93A2B', 'rect', 'duo'],
  ['Lo-Fi', 'MUSIC', '#8A7A5E', '#D9C08A', '#C2412E', 'rect', 'duo'],
  ['Gospel', 'MUSIC', '#2F4A8A', '#F2D06B', '#E24C46', 'split', 'duo'],
  ['Jazz', 'MUSIC', '#4A3F6B', '#E8A33C', '#DE4B3F', 'round', 'solo'],
  ['Afrobeats', 'MUSIC', '#2E8A5A', '#F2C24B', '#E03B2E', 'rect', 'duo'],
  ['Reggaeton', 'MUSIC', '#2E7F8A', '#F0603C', '#E04A38', 'rect', 'quad'],
  ['Rage', 'MUSIC', '#8A1E3C', '#F0503C', '#FF5A4D', 'split', 'solo'],
  ['Baile', 'MUSIC', '#C63A7A', '#F2C24B', '#F0479E', 'round', 'duo'],
  ['Jersey', 'MUSIC', '#3A3F7A', '#F07A3C', '#DE4B3F', 'split', 'quad'],

  /* --- ELEMENTS (10) --- */
  ['Andesite', 'ELEMENTS', '#E6E1D6', '#E9A93C', '#DE4B3F', 'rect', 'duo'],
  ['Obsidian', 'ELEMENTS', '#2A2A32', '#B47BFF', '#F0479E', 'round', 'quad'],
  ['Basalt', 'ELEMENTS', '#4A4A50', '#E9A93C', '#DE4B3F', 'rect', 'duo'],
  ['Magma Core', 'ELEMENTS', '#C2412E', '#F2A03C', '#FF5A4D', 'split', 'solo'],
  ['Quartz', 'ELEMENTS', '#E4E0EC', '#8A6BC8', '#E04A38', 'round', 'duo'],
  ['Slate', 'ELEMENTS', '#6A7078', '#C6CDD6', '#C2412E', 'rect', 'quad'],
  ['Pumice', 'ELEMENTS', '#B8B2A6', '#8A8172', '#D93A2B', 'rect', 'duo'],
  ['Cinder', 'ELEMENTS', '#7A4438', '#E8803C', '#FF5A4D', 'split', 'solo'],
  ['Granite', 'ELEMENTS', '#8E8A84', '#3A3F4A', '#C2412E', 'round', 'duo'],
  ['Ironclad', 'ELEMENTS', '#3E4450', '#C8A24A', '#E04A38', 'rect', 'quad'],

  /* --- FOOD (7) --- */
  ['Mango', 'FOOD', '#E8A02E', '#F2D06B', '#D93A2B', 'rect', 'duo'],
  ['Mint Chip', 'FOOD', '#4FAE8E', '#7A4E3A', '#C2412E', 'round', 'quad'],
  ['Candy Apple', 'FOOD', '#D82E3A', '#B6D94C', '#FF5A4D', 'rect', 'duo'],
  ['Grape Drank', 'FOOD', '#6B3FA0', '#F060C8', '#F0479E', 'round', 'solo'],
  ['Kool-Aid', 'FOOD', '#E8402E', '#F2C24B', '#FF5A4D', 'split', 'quad'],
  ['Peach Cobbler', 'FOOD', '#E8A06B', '#B04A2E', '#D93A2B', 'rect', 'duo'],
  ['Banana Pudding', 'FOOD', '#EBD36A', '#C8A24A', '#C2412E', 'round', 'duo'],

  /* --- SPACE (7) --- */
  ['Supernova', 'SPACE', '#8A2E6B', '#F060C8', '#F0479E', 'round', 'quad'],
  ['Nebula', 'SPACE', '#3A2E8A', '#6FE0E8', '#DE4B3F', 'split', 'solo'],
  ['Comet', 'SPACE', '#2E6BA8', '#F2D06B', '#E24C46', 'round', 'duo'],
  ['Orbit', 'SPACE', '#2E3A5A', '#E9A93C', '#E04A38', 'rect', 'quad'],
  ['Eclipse', 'SPACE', '#23202E', '#F2A03C', '#FF5A4D', 'round', 'duo'],
  ['Lunar', 'SPACE', '#C6CBD6', '#5A6070', '#C2412E', 'rect', 'solo'],
  ['Asteroid', 'SPACE', '#6A6258', '#E8C46A', '#D93A2B', 'split', 'duo'],

  /* --- RETRO (7) --- */
  ['Synthwave', 'RETRO', '#B02E8A', '#45D8E8', '#F0479E', 'split', 'quad'],
  ['Jukebox', 'RETRO', '#7A2E2E', '#E8C46A', '#E04A38', 'round', 'duo'],
  ['VHS', 'RETRO', '#3A6E8A', '#F050C8', '#DE4B3F', 'rect', 'solo'],
  ['Arcade Carpet', 'RETRO', '#4A2E7A', '#F0C24B', '#F0479E', 'split', 'quad'],
  ['Cassette', 'RETRO', '#D8C8A0', '#C2412E', '#C2412E', 'rect', 'duo'],
  ['Polaroid', 'RETRO', '#E8E2D2', '#6A7078', '#D93A2B', 'round', 'duo'],
  ['Chrome 88', 'RETRO', '#B8BEC8', '#2A2A32', '#C2412E', 'rect', 'quad'],

  /* --- GAMING (7) --- */
  ['Retro Console', 'GAMING', '#C2412E', '#E8C46A', '#E04A38', 'rect', 'duo'],
  ['Speedrun', 'GAMING', '#2E8A4A', '#F2D06B', '#E24C46', 'split', 'quad'],
  ['Boss Fight', 'GAMING', '#7A1E2E', '#F2A03C', '#FF5A4D', 'round', 'solo'],
  ['Power Up', 'GAMING', '#E8C22E', '#2E8A4A', '#C2412E', 'rect', 'duo'],
  ['Loot Drop', 'GAMING', '#6B2E9A', '#45D8E8', '#F0479E', 'split', 'quad'],
  ['Checkpoint', 'GAMING', '#2E6B7A', '#E8C46A', '#E24C46', 'round', 'duo'],
  ['Final Stage', 'GAMING', '#2A2A44', '#F0603C', '#FF5A4D', 'split', 'solo'],

  /* --- NATURE (8) --- */
  ['Cypress', 'NATURE', '#2E4A3A', '#A8B86A', '#E04A38', 'rect', 'duo'],
  ['Swamp Moss', 'NATURE', '#4A5A32', '#C8C46A', '#C2412E', 'round', 'quad'],
  ['Kudzu', 'NATURE', '#4A6E32', '#E8D26A', '#E24C46', 'split', 'duo'],
  ['Low Tide', 'NATURE', '#4A6E7A', '#D8C8A0', '#D93A2B', 'round', 'solo'],
  ['Palmetto', 'NATURE', '#2E5A46', '#E8C46A', '#E04A38', 'rect', 'duo'],
  ['Pine Barren', 'NATURE', '#35462E', '#C8A24A', '#C2412E', 'split', 'quad'],
  ['River Bend', 'NATURE', '#2E5A6E', '#C6D8E8', '#E24C46', 'round', 'duo'],
  ['Marsh Grass', 'NATURE', '#8A8A4A', '#E8E2C6', '#D93A2B', 'rect', 'solo'],

  /* --- SPORTS (6) --- */
  ['Hurdle', 'SPORTS', '#C24A2E', '#E8C46A', '#FF5A4D', 'rect', 'duo'],
  ['Fast Break', 'SPORTS', '#2E6BA8', '#F2D06B', '#E24C46', 'split', 'quad'],
  ['Slider', 'SPORTS', '#2E8A6A', '#E8E2C6', '#C2412E', 'round', 'duo'],
  ['Overtime', 'SPORTS', '#8A2E3A', '#E9A93C', '#E04A38', 'rect', 'solo'],
  ['Ring Ready', 'SPORTS', '#B02E2E', '#F2D06B', '#FF5A4D', 'round', 'quad'],
  ['Kickoff', 'SPORTS', '#2E4A8A', '#E8C46A', '#DE4B3F', 'split', 'duo'],

  /* --- STUDIO (6) --- */
  ['8FA Gold', 'STUDIO', '#C8A24A', '#F2E2A8', '#D93A2B', 'rect', 'duo'],
  ['Midnight Mix', 'STUDIO', '#23233A', '#6A5AC8', '#F0479E', 'round', 'quad'],
  ['Brass Bus', 'STUDIO', '#A87A3A', '#E8C46A', '#C2412E', 'rect', 'solo'],
  ['Tape Room', 'STUDIO', '#4A4A42', '#D8C8A0', '#E04A38', 'split', 'duo'],
  ['Master Print', 'STUDIO', '#2A2A2A', '#E8E2D2', '#C2412E', 'rect', 'quad'],
  ['Monitor Grey', 'STUDIO', '#6A6E72', '#E9A93C', '#D93A2B', 'round', 'duo'],

  /* --- HOLIDAYS (4) --- */
  ['Juneteenth', 'HOLIDAYS', '#B02E2E', '#2E8A4A', '#FF5A4D', 'rect', 'duo'],
  ['Blockoween', 'HOLIDAYS', '#E87A2E', '#4A2E7A', '#E04A38', 'split', 'quad'],
  ['Christmas Lights', 'HOLIDAYS', '#2E6B3A', '#E8402E', '#C2412E', 'round', 'solo'],
  ['New Year Drop', 'HOLIDAYS', '#2A2E4A', '#E8C46A', '#F0479E', 'rect', 'duo'],

  /* --- CARTOON (4) --- */
  ['Bubblegum', 'CARTOON', '#F08AB0', '#45D8E8', '#E04A38', 'round', 'duo'],
  ['Sunday Funnies', 'CARTOON', '#E8D24A', '#E8402E', '#FF5A4D', 'rect', 'quad'],
  ['Toon Boom', 'CARTOON', '#45C8E8', '#F0603C', '#D93A2B', 'split', 'duo'],
  ['Crayon Box', 'CARTOON', '#F0603C', '#45D8E8', '#C2412E', 'rect', 'solo']
];

function plateOf(name) {
  var n = name.toUpperCase().replace(/&/g, 'N').replace(/[^A-Z0-9 ]/g, '');
  if (n.length <= 11) return n;
  var w = n.split(' ');
  return w[0].slice(0, 11);
}

var CARS = RAW.map(function (r, i) {
  var paint = r[2], accent = r[3];
  return {
    i: i,
    name: r[0],
    cat: r[1],
    paint: paint,
    shade: mix(paint, '#1A1712', 0.2),
    lid: mix(paint, '#FFF8E9', 0.5),
    accent: accent,
    accent2: mix(accent, '#141118', 0.55),
    deck: mix(paint, '#101318', 0.8),
    tail: r[4],
    tailType: r[5],
    subs: r[6],
    plate: plateOf(r[0]),
    city: 'CHARLESTON SC',
    drums: {
      rolls: 30 + ((i * 17) % 60),
      slide: 5 + ((i * 7) % 40),
      drive: (i * 23) % 70,
      density: 35 + ((i * 11) % 55)
    }
  };
});

var CATS = ['ALL', 'ORIGINAL', 'URBAN', 'MUSIC', 'ELEMENTS', 'FOOD', 'SPACE', 'RETRO', 'GAMING', 'NATURE', 'SPORTS', 'STUDIO', 'HOLIDAYS', 'CARTOON'];

/* ---------- knobs ---------- */
var KNOB_DEF = {
  rolls:   { key: 'rolls',   label: 'ROLLS',   min: 0, max: 100, step: 1,   fmt: function (v) { return v.toFixed(0) + '%'; } },
  slide:   { key: 'slide',   label: 'SLIDE',   min: 0, max: 100, step: 1,   fmt: function (v) { return v.toFixed(0) + '%'; } },
  drive:   { key: 'drive',   label: 'DRIVE',   min: 0, max: 100, step: 1,   fmt: function (v) { return v.toFixed(0) + '%'; } },
  density: { key: 'density', label: 'DENSITY', min: 0, max: 100, step: 1,   fmt: function (v) { return v.toFixed(0) + '%'; } },

  unison:  { key: 'unison',  label: 'UNISON',  min: 1, max: 8,   step: 1,   fmt: function (v) { return v.toFixed(0); } },
  detune:  { key: 'detune',  label: 'DETUNE',  min: -200, max: 200, step: 1, fmt: function (v) { return v.toFixed(0); } },
  spread:  { key: 'spread',  label: 'SPREAD',  min: 0, max: 100, step: 1,   fmt: function (v) { return v.toFixed(0) + '%'; } },
  level:   { key: 'level',   label: 'LEVEL',   min: 0, max: 100, step: 1,   fmt: function (v) { return v.toFixed(0) + '%'; } },
  drgn:    { key: 'drgn',    label: 'DRAGON',  min: 0, max: 100, step: 1,   fmt: function (v) { return v.toFixed(0) + '%'; } },
  sub:     { key: 'sub',     label: 'SUB',     min: 0, max: 100, step: 1,   fmt: function (v) { return v.toFixed(0) + '%'; } },
  fm:      { key: 'fm',      label: 'FM',      min: 0, max: 100, step: 1,   fmt: function (v) { return v.toFixed(0) + '%'; } },
  swing:   { key: 'swing',   label: 'SWING',   min: 0, max: 100, step: 1,   fmt: function (v) { return v.toFixed(0) + '%'; } },
  cutoff:  { key: 'cutoff',  label: 'CUTOFF',  min: 0, max: 100, step: 1,   fmt: function (v) { return v.toFixed(0) + '%'; } },
  reso:    { key: 'reso',    label: 'RESO',    min: 0, max: 100, step: 1,   fmt: function (v) { return v.toFixed(0) + '%'; } },
  attack:  { key: 'attack',  label: 'ATTACK',  min: 0, max: 200, step: 1,   fmt: function (v) { return v.toFixed(0) + 'ms'; } },
  release: { key: 'release', label: 'RELEASE', min: 0, max: 400, step: 1,   fmt: function (v) { return v.toFixed(0) + 'ms'; } }
};

var ENGINE_ORDER = ['unison', 'detune', 'spread', 'level', 'drgn', 'sub', 'fm', 'swing', 'cutoff', 'reso', 'attack', 'release'];
var ENGINE_DEFAULT = { unison: 1, detune: 124, spread: 55, level: 70, drgn: 0, sub: 0, fm: 0, swing: 2, cutoff: 100, reso: 0, attack: 9, release: 5 };

var FX = ['MANGLER', 'DESTROY', 'BITCRUSH', 'PHASE', 'CHORUS', 'FLANGE', 'ECHO', 'SPACE', 'VERB'];
var GENRES = ['Trap', 'Drill', 'Phonk', 'R&B', 'Memphis', 'Jersey', 'Afrobeats', 'Lo-Fi'];
var KEYS = ['F minor', 'C minor', 'G minor', 'D# minor', 'A minor', 'B minor'];

var PADS = [
  { note: 'C1', freq: 32.70 }, { note: 'D#1', freq: 38.89 },
  { note: 'F1', freq: 43.65 }, { note: 'G#1', freq: 51.91 },
  { note: 'B1', freq: 61.74 }, { note: 'C#2', freq: 69.30 },
  { note: 'E2', freq: 82.41 }, { note: 'G2', freq: 98.00 }
];

var CHORDS = ['Fm', 'Eb', 'Bb', 'Ab', 'Fm', 'Eb', 'Bb', 'Cm'];

/* default 808 line: row 0 = C2, 1 = F1, 2 = C1 */
var LINE = [
  { chord: 'Fm', notes: [{ r: 1, s: 0.06, l: 0.62 }] },
  { chord: 'Eb', notes: [{ r: 1, s: 0.10, l: 0.48 }] },
  { chord: 'Bb', notes: [{ r: 0, s: 0.00, l: 0.50 }, { r: 1, s: 0.50, l: 0.36 }] },
  { chord: 'Ab', notes: [{ r: 0, s: 0.02, l: 0.55 }] },
  { chord: 'Fm', notes: [{ r: 1, s: 0.05, l: 0.55 }] },
  { chord: 'Eb', notes: [{ r: 1, s: 0.02, l: 0.60 }] },
  { chord: 'Bb', notes: [{ r: 0, s: 0.00, l: 0.52 }, { r: 1, s: 0.52, l: 0.40 }] },
  { chord: 'Cm', notes: [{ r: 2, s: 0.00, l: 0.70 }] }
];

var SKINS = [
  { id: 'paper', title: 'PAPER + INK', desc: 'Warm paper, hard ink frame, flat colour — the plugin looks printed on the car.' },
  { id: 'chrome', title: 'COOL GREY', desc: 'Neutral studio grey with the same ink frame. Reads more pro instrument.' },
  { id: 'night', title: 'NIGHT LOT', desc: 'Dark panels, paper car stage. The car is the only bright thing on screen.' }
];
