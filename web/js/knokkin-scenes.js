/* ============================================================
   KNOKKIN' — the street each theme parks in
   The place, the weather and the grade live here, so
   scenes.html and contact-sheet.html always agree.
   ============================================================ */
(function (global) {
  'use strict';

  /* the ten streets: a photograph and the hue that photograph already has */
  var PLACES = {
    'DOWNTOWN':       { file: 'assets/scenes/downtown.jpg',   base: 168 },
    'THE HOOD':       { file: 'assets/scenes/hood.jpg',       base: 38 },
    'PALM BOULEVARD': { file: 'assets/scenes/boulevard.jpg',  base: 330 },
    'FREEWAY':        { file: 'assets/scenes/highway.jpg',    base: 34 },
    'BACK ALLEY':     { file: 'assets/scenes/alley.jpg',      base: 40 },
    'THE BRIDGE':     { file: 'assets/scenes/bridge.jpg',     base: 42 },
    'HILL STREET':    { file: 'assets/scenes/hill.jpg',       base: 38 },
    'NIGHT MARKET':   { file: 'assets/scenes/market.jpg',     base: 34 },
    'WAREHOUSE ROW':  { file: 'assets/scenes/industrial.jpg', base: 220 },
    'SUBURB':         { file: 'assets/scenes/suburb.jpg',     base: 222 }
  };

  /* names that pick a street of their own */
  var HOOD = ['Block Party', 'Trap House', 'Streetlight', 'Juneteenth', 'Donk', 'Slab', 'Swangas', 'Hi-Riser'];
  var BOULEVARD = ['Surf', 'Ocean', 'Tropical', 'Volleyball', 'Water', 'Cherry', 'Watermelon', '70s', 'Synthwave', 'Polaroid'];
  var FREEWAY = ['Motorsport', 'Skyline', 'Speedrun', 'Y2K', 'Lightning', 'Storm', 'Platinum', 'Desert'];
  var ALLEY = ['Subway', 'Noir', 'Lo-Fi', 'Drill', 'Phonk', 'Dungeon', 'Neon Alley', 'Midnight', 'Diwali'];
  var BRIDGE = ['Comet', 'Eclipse', 'Aurora', 'Air', 'Space Cadet', 'Supernova'];
  var HILL = ['Golf', 'Canyon', 'Volcano', 'Sakura'];
  var MARKET = ['Mango', 'Chocolate', 'Lantern', 'Cinco de Mayo'];
  var WAREHOUSE = ['Concrete', 'Minimal'];
  var SUBURB = ['Thanksgiving', 'Meadow', 'Groundhog', 'Zen', 'Dream', 'Forest', 'Swamp', 'Arctic', 'Hockey', 'Snowboard', 'Hanukkah', 'Kwanzaa', "Mother's Day", "Father's Day"];
  var DOWNTOWN = ['Boxing Day', 'April Fools', "New Year's Eve", 'Earth Day'];

  /* every family parks on a handful of streets, and the name picks one of them, so neighbours never repeat */
  var BY_FAMILY = {
    'Holidays':  ['DOWNTOWN', 'NIGHT MARKET', 'SUBURB', 'PALM BOULEVARD', 'HILL STREET'],
    'Cartoon':   ['PALM BOULEVARD', 'DOWNTOWN', 'SUBURB', 'NIGHT MARKET'],
    'Sports':    ['FREEWAY', 'DOWNTOWN', 'NIGHT MARKET', 'WAREHOUSE ROW'],
    'Nature':    ['HILL STREET', 'SUBURB', 'THE BRIDGE', 'FREEWAY', 'PALM BOULEVARD'],
    'Space':     ['THE BRIDGE', 'FREEWAY', 'HILL STREET', 'WAREHOUSE ROW'],
    'Retro':     ['PALM BOULEVARD', 'DOWNTOWN', 'THE BRIDGE', 'HILL STREET', 'BACK ALLEY'],
    'Urban':     ['THE HOOD', 'BACK ALLEY', 'DOWNTOWN', 'WAREHOUSE ROW'],
    'Food':      ['NIGHT MARKET', 'DOWNTOWN', 'PALM BOULEVARD', 'SUBURB', 'HILL STREET'],
    'Elements':  ['WAREHOUSE ROW', 'FREEWAY', 'THE BRIDGE', 'SUBURB'],
    'Studio':    ['WAREHOUSE ROW', 'DOWNTOWN', 'SUBURB', 'BACK ALLEY'],
    'Music':     ['DOWNTOWN', 'BACK ALLEY', 'NIGHT MARKET', 'THE HOOD'],
    'Gaming':    ['BACK ALLEY', 'WAREHOUSE ROW', 'DOWNTOWN', 'THE BRIDGE'],
    'Hood Cars': ['THE HOOD']
  };

  /* weather words */
  var SNOW = ['Christmas', 'Hanukkah', 'Arctic', 'Ice', 'Snowboard', 'Hockey', 'Boxing Day', 'Aurora', 'Groundhog'];
  var RAIN = ['Rain', 'Storm', 'Noir', '90s VHS', 'Lo-Fi', 'Drill', 'Subway', 'Swamp', 'Lightning'];
  var FOG = ['Halloween', 'Smoke', 'Dream', 'Spooky', 'Day of the Dead', 'Dungeon', 'Forest', 'Midnight'];
  var CLEAR = ['New Year', 'Independence', 'Starburst', 'Supernova', 'Cinco'];
  var STAYS_WET = ['Ocean'];

  function has(name, words) {
    name = name.toLowerCase();
    return words.some(function (w) { return name.indexOf(w.toLowerCase()) >= 0; });
  }
  function clamp(v, lo, hi) { return v < lo ? lo : v > hi ? hi : v; }

  /* ---------- place and weather, read from the theme ---------- */
  function hashName(s) {
    var h = 0;
    for (var i = 0; i < s.length; i++) h = (h * 31 + s.charCodeAt(i)) & 0x7fffffff;
    return h;
  }

  function match(t) {
    var n = t.n, f = t.f, weather = 'WET';

    /* every theme parks on a street: the family offers a few and the name picks one of them */
    var streets = BY_FAMILY[f] || ['DOWNTOWN'];
    var place = streets[hashName(n) % streets.length];

    /* a name that names a street wins over the family's choice */
    if (has(n, HOOD)) place = 'THE HOOD';
    else if (has(n, BOULEVARD)) place = 'PALM BOULEVARD';
    else if (has(n, FREEWAY)) place = 'FREEWAY';
    else if (has(n, ALLEY)) place = 'BACK ALLEY';
    else if (has(n, BRIDGE)) place = 'THE BRIDGE';
    else if (has(n, HILL)) place = 'HILL STREET';
    else if (has(n, MARKET)) place = 'NIGHT MARKET';
    else if (has(n, WAREHOUSE)) place = 'WAREHOUSE ROW';
    else if (has(n, SUBURB)) place = 'SUBURB';
    else if (has(n, DOWNTOWN)) place = 'DOWNTOWN';

    if (has(n, SNOW)) weather = 'SNOW';
    else if (has(n, RAIN) || n === 'Water') weather = 'RAIN';
    else if (has(n, FOG)) weather = 'FOG';
    else if (has(n, CLEAR)) weather = 'CLEAR';
    else if ((place === 'PALM BOULEVARD' || place === 'THE BRIDGE') && !has(n, STAYS_WET)) weather = 'CLEAR';

    return { place: place, weather: weather };
  }

  /* ---------- colour ---------- */
  function hx(hex) {
    var h = hex.replace('#', '');
    if (h.length === 3) h = h[0] + h[0] + h[1] + h[1] + h[2] + h[2];
    var n = parseInt(h, 16);
    return [(n >> 16) & 255, (n >> 8) & 255, n & 255];
  }
  function hueOf(hex) {
    var c = hx(hex), r = c[0] / 255, g = c[1] / 255, b = c[2] / 255;
    var max = Math.max(r, g, b), min = Math.min(r, g, b), h = 0;
    if (max !== min) {
      var d = max - min;
      if (max === r) h = (g - b) / d + (g < b ? 6 : 0);
      else if (max === g) h = (b - r) / d + 2;
      else h = (r - g) / d + 4;
      h *= 60;
    }
    return h;
  }
  function satOf(hex) {
    var c = hx(hex), r = c[0] / 255, g = c[1] / 255, b = c[2] / 255;
    var max = Math.max(r, g, b), min = Math.min(r, g, b), l = (max + min) / 2;
    if (max === min) return 0;
    return l > 0.5 ? (max - min) / (2 - max - min) : (max - min) / (max + min);
  }
  function rgba(c, a) { return 'rgba(' + (c[0] | 0) + ',' + (c[1] | 0) + ',' + (c[2] | 0) + ',' + a + ')'; }

  /* How the street is graded to one theme.
     turn: how far the accent is from the street's own hue, -180..180.
     far:  0 when the two hues are close, 1 when they are opposite.
     A far theme takes more of its own light, so a red theme never sits on a green street. */
  function gradeOf(t, place) {
    var base = PLACES[place].base;
    var h = hueOf(t.a), s = satOf(t.a);
    var turn = ((h - base + 540) % 360) - 180;
    var far = clamp((Math.abs(turn) - 45) / 110, 0, 1);
    return {
      filter: 'hue-rotate(' + clamp(turn, -6, 6).toFixed(1) + 'deg) saturate(' +
        (0.86 - far * 0.42 + s * 0.20).toFixed(2) + ') contrast(1.04)',
      wash: 0.16 + far * 0.14,
      gel: far > 0.25 ? 0.10 + far * 0.22 : 0
    };
  }

  /* ---------- grain ---------- */
  var tile = null;
  function grainTile() {
    if (tile) return tile;
    var cv = document.createElement('canvas');
    cv.width = cv.height = 160;
    var g = cv.getContext('2d'), im = g.createImageData(160, 160);
    for (var i = 0; i < im.data.length; i += 4) {
      var v = 112 + Math.random() * 64;
      im.data[i] = im.data[i + 1] = im.data[i + 2] = v;
      im.data[i + 3] = 255;
    }
    g.putImageData(im, 0, 0);
    tile = cv;
    return tile;
  }

  /* ---------- a small seeded random, so a theme's weather never changes ---------- */
  function mulberry(seed) {
    var a = seed >>> 0;
    return function () {
      a = (a + 0x6D2B79F5) >>> 0;
      var t = a;
      t = Math.imul(t ^ (t >>> 15), t | 1);
      t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
      return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
    };
  }
  function themeSeed(t) {
    var h = 2166136261, s = t.n + t.f;
    for (var i = 0; i < s.length; i++) { h ^= s.charCodeAt(i); h = Math.imul(h, 16777619); }
    return h >>> 0;
  }

  /* ---------- weather, drawn over the photograph ---------- */
  function weatherOver(ctx, W, H, kind, rnd) {
    /* the weather keeps the same look at any size: more drops on a bigger canvas, but small drops */
    var k = W / 620;
    var count = Math.round(620 * Math.pow(k, 1.6));
    if (kind === 'SNOW') {
      ctx.fillStyle = 'rgba(190,215,255,0.10)';
      ctx.fillRect(0, 0, W, H);
      for (var i = 0; i < count; i++) {
        ctx.fillStyle = 'rgba(240,246,255,' + (0.18 + rnd() * 0.42) + ')';
        ctx.beginPath();
        ctx.arc(rnd() * W, rnd() * H, (0.8 + rnd() * 2.4) * Math.sqrt(k), 0, 6.2832);
        ctx.fill();
      }
    } else if (kind === 'RAIN') {
      ctx.strokeStyle = 'rgba(215,225,240,0.16)';
      ctx.lineWidth = 1.2 * Math.sqrt(k);
      for (var k2 = 0; k2 < count * 0.85; k2++) {
        var x = rnd() * W, y = rnd() * H, l = H * (0.02 + rnd() * 0.05);
        ctx.beginPath();
        ctx.moveTo(x, y);
        ctx.lineTo(x - l * 0.12, y + l);
        ctx.stroke();
      }
      var sheen = ctx.createLinearGradient(0, H * 0.55, 0, H);
      sheen.addColorStop(0, 'rgba(190,205,230,0)');
      sheen.addColorStop(1, 'rgba(190,205,230,0.10)');
      ctx.fillStyle = sheen;
      ctx.fillRect(0, H * 0.55, W, H * 0.45);
    } else if (kind === 'FOG') {
      var fg = ctx.createLinearGradient(0, H * 0.25, 0, H);
      fg.addColorStop(0, 'rgba(198,206,216,0.05)');
      fg.addColorStop(0.55, 'rgba(198,206,216,0.16)');
      fg.addColorStop(1, 'rgba(198,206,216,0.10)');
      ctx.fillStyle = fg;
      ctx.fillRect(0, 0, W, H);
    }
  }

  function vignette(ctx, W, H) {
    var vg = ctx.createRadialGradient(W * 0.5, H * 0.5, Math.min(W, H) * 0.2, W * 0.5, H * 0.5, Math.max(W, H) * 0.72);
    vg.addColorStop(0, 'rgba(0,0,0,0)');
    vg.addColorStop(0.62, 'rgba(0,0,0,0.12)');
    vg.addColorStop(1, 'rgba(0,0,0,0.5)');
    ctx.fillStyle = vg;
    ctx.fillRect(0, 0, W, H);
  }

  function grain(ctx, W, H) {
    ctx.globalAlpha = 0.05;
    ctx.globalCompositeOperation = 'overlay';
    ctx.fillStyle = ctx.createPattern(grainTile(), 'repeat');
    ctx.fillRect(0, 0, W, H);
    ctx.globalAlpha = 1;
    ctx.globalCompositeOperation = 'source-over';
  }

  /* ---------- images ---------- */
  var imgs = {};
  function load(cb) {
    var keys = Object.keys(PLACES), ready = 0;
    keys.forEach(function (k) {
      var im = new Image();
      im.onload = im.onerror = function () { if (++ready === keys.length) cb(); };
      im.src = PLACES[k].file;
      imgs[k] = im;
    });
  }

  /* ---------- paint one street ---------- */
  /* opts.weather = false leaves the street clean: the plugin and the mockup stage then draw the falling
     weather themselves, so frozen drops never sit behind moving ones. */
  function paint(cv, t, place, opts) {
    var withWeather = !(opts && opts.weather === false);
    var im = imgs[place];
    if (!im || !im.complete || !im.naturalWidth) return;
    var W = cv.width, H = cv.height, ctx = cv.getContext('2d');
    var gr = gradeOf(t, place);
    var acc = hx(t.a), acc2 = hx(t.a2);

    ctx.clearRect(0, 0, W, H);
    ctx.filter = gr.filter;
    ctx.drawImage(im, 0, 0, W, H);
    ctx.filter = 'none';

    /* the theme's own light in the street */
    var wash = ctx.createLinearGradient(0, 0, 0, H);
    wash.addColorStop(0, rgba(acc, gr.wash));
    wash.addColorStop(0.55, rgba(acc2, gr.wash * 0.55));
    wash.addColorStop(1, rgba(acc, gr.wash * 0.9));
    ctx.globalCompositeOperation = 'soft-light';
    ctx.fillStyle = wash;
    ctx.fillRect(0, 0, W, H);

    /* a theme far from the street's own colour lights it like a gel */
    if (gr.gel) {
      ctx.globalCompositeOperation = 'color';
      ctx.globalAlpha = gr.gel;
      ctx.fillStyle = rgba(acc, 1);
      ctx.fillRect(0, 0, W, H);
      ctx.globalAlpha = 1;
    }
    ctx.globalCompositeOperation = 'source-over';

    if (withWeather) weatherOver(ctx, W, H, match(t).weather, mulberry(themeSeed(t)));
    vignette(ctx, W, H);
    grain(ctx, W, H);
  }

  global.KNOKKIN_SCENES = {
    PLACES: PLACES,
    match: match,
    gradeOf: gradeOf,
    load: load,
    paint: paint
  };
})(window);
