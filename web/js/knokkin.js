/* ============================================================
   KNOKKIN' — design mockup logic
   The car is the plugin: the trunk holds the 808s, the doors
   hold the mids. Every control on the face drives the line.
   ============================================================ */
(function () {
  'use strict';

  var $ = function (s) { return document.querySelector(s); };
  var win = $('#win');
  var S = window.KNOKKIN_SCENES;
  var streetImg = $('#streetImg'), wx = $('#wx');

  /* ---------- data ---------- */
  var SOUNDS = ['Boulder', 'Quarry', 'Undertow', 'Basalt', 'Cinder', 'Granite', 'Rumble', 'Torrent',
    'Tectonic', 'Obsidian', 'Monolith', 'Furnace', 'Gravel', 'Bedrock', 'Riptide', 'Cavern',
    'Ironclad', 'Thunderhead', 'Oxblood', 'Bull Run', 'Eightfold', 'Iron Horn', 'Concrete', 'Long Haul',
    'Magma Core', 'Slate', 'Flint', 'Pumice', 'Shale', 'Marble', 'Onyx', 'Quartz',
    'Jasper', 'Andesite', 'Landslide', 'Avalanche', 'Sinkhole', 'Fault Line', 'Aftershock', 'Seismic'];

  var GENRES = [
    { n: 'HIP HOP', bpm: 92, r: '85-100' }, { n: 'TRAP', bpm: 140, r: '130-150' }, { n: 'DRILL', bpm: 142, r: '138-146' },
    { n: 'PHONK', bpm: 132, r: '120-140' }, { n: 'R&B', bpm: 78, r: '70-90' }, { n: 'GOSPEL', bpm: 84, r: '76-92' },
    { n: 'AFROBEATS', bpm: 108, r: '100-115' }, { n: 'REGGAETON', bpm: 96, r: '90-100' }, { n: 'JAZZ', bpm: 88, r: '80-95' }, { n: 'RAGE', bpm: 156, r: '150-165' }
  ];
  /* the eight photographs the plugin drives, each with the paint hue measured on it */
  var BODIES = [
    { id: 'BOX SEDAN', file: 'doors', hue: 180 },
    { id: 'BOAT TAIL', file: 'boat', hue: 20 },
    { id: 'FASTBACK', file: 'fastback', hue: 230 },
    { id: 'MUSCLE SEDAN', file: 'sedan', hue: 352 },
    { id: 'WIDEBODY', file: 'wide', hue: 50 },
    { id: 'DONK', file: 'donk', hue: 302 },
    { id: 'WAGON', file: 'wagon', hue: 22 },
    { id: 'TRUCK', file: 'truck', hue: 184 }
  ];
  var RIMS = [22, 24, 26, 28, 30];
  var KEYS = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
  var FX = ['DRIVE', 'SATURATE', 'CRUSH', 'CHORUS', 'PHASER', 'DELAY', 'REVERB', 'WIDTH', 'LIMIT'];
  var TONE = ['SUB', 'BODY', 'PUNCH', 'DECAY', 'GROWL', 'GLIDE', 'FM', 'FILTER', 'RES', 'ATTACK', 'SUSTAIN', 'RELEASE', 'SWING', 'LEVEL'];
  var KNOBS = [
    { key: 'rolls', label: 'ROLLS', min: 0, max: 100, step: 5, v: 30 },
    { key: 'slide', label: 'SLIDE', min: 0, max: 100, step: 5, v: 5 },
    { key: 'drive', label: 'DRIVE', min: 0, max: 100, step: 5, v: 0 },
    { key: 'density', label: 'DENSITY', min: 0, max: 100, step: 5, v: 40 }
  ];

  /* the first-run skin, charcoal, red and brass */
  var REDLINE = { n: 'Redline', f: 'Studio', bg: '#14151a', a: '#e23b2e', a2: '#c9a227' };
  var THEMES = [REDLINE].concat(window.KNOKKIN_THEMES);

  var state = {
    skin: 0,
    sound: 0,
    genre: 0,
    body: 0,
    rims: 3,
    key: 5,
    bpm: 92,
    len: 4,
    bars: [],
    locks: [false, false, false, false],
    sheet: null,
    fam: 'All',
    knobs: {}
  };
  KNOBS.forEach(function (k) { state.knobs[k.key] = k.v; });

  /* ---------- colour ---------- */
  function hx(hex) {
    var h = hex.replace('#', '');
    if (h.length === 3) h = h[0] + h[0] + h[1] + h[1] + h[2] + h[2];
    var n = parseInt(h, 16);
    return [(n >> 16) & 255, (n >> 8) & 255, n & 255];
  }
  function lum(hex) {
    var c = hx(hex);
    return (0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]) / 255;
  }
  function toHsl(r, g, b) {
    r /= 255; g /= 255; b /= 255;
    var max = Math.max(r, g, b), min = Math.min(r, g, b), l = (max + min) / 2, h = 0, s = 0;
    if (max !== min) {
      var d = max - min;
      s = l > 0.5 ? d / (2 - max - min) : d / (max + min);
      if (max === r) h = (g - b) / d + (g < b ? 6 : 0);
      else if (max === g) h = (b - r) / d + 2;
      else h = (r - g) / d + 4;
      h *= 60;
    }
    return [h, s, l];
  }
  function fromHsl(h, s, l) {
    h = ((h % 360) + 360) % 360;
    var c = (1 - Math.abs(2 * l - 1)) * s, x = c * (1 - Math.abs((h / 60) % 2 - 1)), m = l - c / 2;
    var r = 0, g = 0, b = 0;
    if (h < 60) { r = c; g = x; }
    else if (h < 120) { r = x; g = c; }
    else if (h < 180) { g = c; b = x; }
    else if (h < 240) { g = x; b = c; }
    else if (h < 300) { r = x; b = c; }
    else { r = c; b = x; }
    return [(r + m) * 255, (g + m) * 255, (b + m) * 255];
  }

  /* ---------- the paint ----------
     The cut-out keeps the paint it was shot in. A skin repaints only the body: pixels near the body's own hue
     turn to the skin's accent, while chrome, glass, tyres and the interior keep their own colour, the way the
     plugin grades its car. The result is cached, so a car is painted once per skin and body. */
  var carImgs = {}, paintCache = {}, paintOrder = [];

  function recolour(img, baseHue, t, maxW) {
    var w = Math.min(maxW, img.naturalWidth), h = Math.round(w * img.naturalHeight / img.naturalWidth);
    var cv = document.createElement('canvas');
    cv.width = w; cv.height = h;
    var g = cv.getContext('2d');
    g.drawImage(img, 0, 0, w, h);
    var data = g.getImageData(0, 0, w, h), p = data.data;
    var ac = hx(t.a), th = toHsl(ac[0], ac[1], ac[2])[0], ts = toHsl(ac[0], ac[1], ac[2])[1];
    var bri = .98 + lum(t.a) * .26;
    for (var i = 0; i < p.length; i += 4) {
      if (p[i + 3] < 8) continue;
      var hsl = toHsl(p[i], p[i + 1], p[i + 2]);
      var hh = hsl[0], ss = hsl[1], ll = hsl[2];
      var d = ((hh - baseHue + 540) % 360) - 180;
      var prox = Math.max(0, 1 - Math.abs(d) / 70);
      prox = prox * prox * (3 - 2 * prox) * Math.min(1, Math.max(0, (ss - .09) / .14));
      if (prox > 0) {
        hh += (((th - hh + 540) % 360) - 180) * prox;
        ss *= 1 + (.55 + ts * .45 - 1) * prox;
      }
      ll = ((ll - .5) * 1.14 + .5) * bri;
      var o = fromHsl(hh, Math.min(1, ss), Math.min(1, Math.max(0, ll)));
      p[i] = o[0]; p[i + 1] = o[1]; p[i + 2] = o[2];
    }
    g.putImageData(data, 0, 0);
    return cv.toDataURL('image/png');
  }

  function carImage(file) {
    var im = carImgs[file];
    if (!im) {
      im = new Image();
      im.src = 'assets/cars/cut/' + file + '.png';
      carImgs[file] = im;
    }
    return im;
  }

  function paintCar() {
    var b = BODIES[state.body], t = THEMES[state.skin];
    var img = carImage(b.file);
    if (!img || !img.complete || !img.naturalWidth) {
      if (img) img.addEventListener('load', paintCar, { once: true });
      return;
    }
    var key = b.file + '|' + t.n;
    var url = paintCache[key];
    if (!url) {
      url = recolour(img, b.hue, t, 840);   // the cut-out's own width, so no pixel is made up
      paintCache[key] = url;
      paintOrder.push(key);
      while (paintOrder.length > 8) delete paintCache[paintOrder.shift()];
    }
    $('#car').src = url;
    $('#bpImg').src = url;
  }

  /* ---------- the skin ---------- */
  function applySkin(i) {
    state.skin = i;
    var t = THEMES[i];
    var light = lum(t.bg) > 0.55;

    win.style.setProperty('--bg', t.bg);
    win.style.setProperty('--acc', t.a);
    win.style.setProperty('--acc2', t.a2);
    win.style.setProperty('--ink', light ? '#15161a' : '#f2f3f5');
    win.style.setProperty('--dim', light ? '#5b5f68' : '#8d9099');
    win.style.setProperty('--line', light ? 'rgba(0,0,0,.12)' : 'rgba(255,255,255,.085)');
    win.style.setProperty('--panel', light ? 'rgba(0,0,0,.035)' : 'rgba(255,255,255,.035)');
    win.style.setProperty('--panel2', light ? 'rgba(0,0,0,.015)' : 'rgba(255,255,255,.015)');

    paintCar();

    $('#skinName').textContent = t.n;
    $('#wearing').textContent = t.n;
    $('#plateName').textContent = BODIES[state.body].id;
    $('#swatches').innerHTML = [t.bg, t.a, t.a2].map(function (c) {
      return '<i style="background:' + c + '"></i>';
    }).join('');

    var m = S.match(t);
    $('#street').textContent = m.place + ' · ' + m.weather;
    $('#sceneImg').src = S.PLACES[m.place].file;

    /* the stage shows the theme's own photograph when it has one, and the street's photo otherwise */
    var shot = 'assets/scenes/export/' + encodeURIComponent(t.n) + '.jpg';
    streetImg.onerror = function () { streetImg.onerror = null; streetImg.src = S.PLACES[m.place].file; };
    streetImg.src = shot;
    setWeather(m.weather, t.a2, !!OWN_PHOTO[t.n]);
    $('#plateSub').textContent = t.n.toUpperCase() + ' · ' + m.place + ' · ' + m.weather;

    var cur = document.querySelector('#themeGrid .tcard.cur');
    if (cur) cur.classList.remove('cur');
    var card = document.querySelector('#themeGrid [data-i="' + i + '"]');
    if (card) card.classList.add('cur');
  }

  /* ---------- the line ---------- */
  function makeLine(seed) {
    var bars = [];
    for (var b = 0; b < 4; b++) {
      var notes = [];
      var count = 2 + ((seed + b) % 3);
      for (var i = 0; i < count; i++) {
        notes.push({
          lane: (seed + b + i * 2) % 3,
          at: (i / count) * 0.86 + ((seed + b) % 5) * 0.01,
          len: 0.1 + ((seed + i) % 3) * 0.06
        });
      }
      bars.push(notes);
    }
    return bars;
  }

  function renderRoll() {
    $('#roll').innerHTML = state.bars.map(function (notes, b) {
      var inner = notes.map(function (n) {
        return '<span class="note" style="left:' + (n.at * 100).toFixed(1) + '%;width:' + (n.len * 100).toFixed(1) +
          '%;bottom:' + (n.lane * 33.33 + 6).toFixed(1) + '%"></span>';
      }).join('');
      return '<div class="bar">' + inner +
        '<button class="lock' + (state.locks[b] ? ' on' : '') + '" data-lock="' + b + '">' + (state.locks[b] ? 'L' : '·') + '</button>' +
        '<span class="num">' + (b + 1) + '</span></div>';
    }).join('');
  }

  function newLine() {
    state.bars = makeLine((Date.now() % 997) + state.sound);
    renderRoll();
  }

  /* ---------- knobs ---------- */
  function knobHTML(k) {
    var p = (state.knobs[k.key] - k.min) / (k.max - k.min);
    return '<div class="knob" data-key="' + k.key + '">' +
      '<div class="dial" style="--p:' + p.toFixed(3) + '"></div>' +
      '<div class="val">' + state.knobs[k.key] + '%</div>' +
      '<div class="lab">' + k.label + '</div></div>';
  }

  function renderKnobs() {
    $('#knobs').innerHTML = KNOBS.map(knobHTML).join('');
    bindKnobs($('#knobs'));
  }

  function bindKnobs(root) {
    Array.from(root.querySelectorAll('.knob')).forEach(function (el) {
      var k = KNOBS.filter(function (x) { return x.key === el.dataset.key; })[0];
      if (!k) return;
      var startY = 0, startV = 0;
      el.addEventListener('pointerdown', function (e) {
        startY = e.clientY; startV = state.knobs[k.key];
        el.setPointerCapture(e.pointerId);
        el._drag = true;
      });
      el.addEventListener('pointermove', function (e) {
        if (!el._drag) return;
        var d = (startY - e.clientY) / 140 * (k.max - k.min);
        var v = Math.round((startV + d) / k.step) * k.step;
        state.knobs[k.key] = Math.max(k.min, Math.min(k.max, v));
        el.outerHTML = knobHTML(k);
        bindKnobs(root);
      });
      el.addEventListener('pointerup', function () { el._drag = false; });
    });
  }

  /* ---------- 808 ---------- */
  function setSound(i) {
    state.sound = (i + SOUNDS.length) % SOUNDS.length;
    var name = SOUNDS[state.sound];
    $('#sound').textContent = name;
    $('#hSound').textContent = name;
    $('#hCount').textContent = (state.sound + 1) + ' / ' + SOUNDS.length;
    $('#bpName').textContent = name;
    $('#bpMeta').textContent = KEYS[state.key] + '1 · ' + (43.7 + state.sound * 0.9).toFixed(1) + ' HZ · ' + (1.4 + (state.sound % 5) * 0.2).toFixed(1) + ' S';
    $('#bpRoot').textContent = KEYS[state.key] + '1 · ' + (43.7 + state.sound * 0.9).toFixed(1) + ' HZ';
    $('#bpLen').textContent = (1.4 + (state.sound % 5) * 0.2).toFixed(1) + ' S';
    $('#root').textContent = KEYS[state.key] + '1 · ' + (43.7 + state.sound * 0.9).toFixed(1) + ' HZ';
    markBank();
  }

  function markBank() {
    var cur = document.querySelector('#bankGrid .cur');
    if (cur) cur.classList.remove('cur');
    var el = document.querySelector('#bankGrid [data-i="' + state.sound + '"]');
    if (el) el.classList.add('cur');
  }

  /* ---------- genre, key, tempo ---------- */
  function setGenre(i) {
    state.genre = (i + GENRES.length) % GENRES.length;
    var g = GENRES[state.genre];
    state.bpm = g.bpm;
    $('#genre').textContent = g.n;
    $('#lcdGenre').textContent = g.n;
    setBpm(g.bpm);
    $('#lesson').textContent = g.n + ' USUALLY RUNS ' + g.r + ' BPM · NOW ' + state.bpm;
  }

  function setBody(i) {
    state.body = (i + BODIES.length) % BODIES.length;
    var b = BODIES[state.body];
    $('#body').textContent = b.id;
    $('#plateName').textContent = b.id;
    paintCar();
  }

  function setRims(i) {
    state.rims = (i + RIMS.length) % RIMS.length;
    $('#rims').textContent = RIMS[state.rims] + '"';
  }

  function setBpm(v) {
    state.bpm = Math.max(60, Math.min(180, v));
    $('#bpm').textContent = state.bpm + ' BPM';
  }
  function setKey(i) {
    state.key = (i + KEYS.length) % KEYS.length;
    var k = KEYS[state.key] + ' MINOR';
    $('#key').textContent = k;
    $('#lcdKey').textContent = k;
    $('#rollKey').textContent = k + ' · ' + state.len + ' BARS';
    $('#lineInfo').textContent = k + ' · ' + state.len + ' BARS';
    setSound(state.sound);
  }

  /* ---------- sheets ---------- */
  function openSheet(name) {
    state.sheet = name;
    ['bank', 'themes', 'deck'].forEach(function (id) {
      $('#' + id).classList.toggle('on', id === name);
    });
  }
  function closeSheet() {
    state.sheet = null;
    ['bank', 'themes', 'deck'].forEach(function (id) { $('#' + id).classList.remove('on'); });
  }

  /* ---------- theme bank ---------- */
  function renderThemes() {
    var fams = ['All'].concat(Array.from(new Set(THEMES.map(function (t) { return t.f; }))));
    $('#cats').innerHTML = fams.map(function (f) {
      return '<button data-f="' + f + '"' + (f === state.fam ? ' class="on"' : '') + '>' + f + '</button>';
    }).join('');

    $('#themeGrid').innerHTML = THEMES.map(function (t, i) {
      if (state.fam !== 'All' && t.f !== state.fam) return '';
      return '<button class="tcard' + (i === state.skin ? ' cur' : '') + '" data-i="' + i + '">' +
        '<span class="strip"><i style="background:' + t.bg + '"></i><i style="background:' + t.a + '"></i><i style="background:' + t.a2 + '"></i></span>' +
        '<b>' + t.n + '</b><span>' + t.f.toUpperCase() + '</span></button>';
    }).join('');

    $('#tFoot').textContent = THEMES.length + ' SKINS · ' + (state.fam === 'All' ? 'ALL' : state.fam.toUpperCase());
  }

  /* ---------- 808 bank ---------- */
  function renderBank() {
    $('#bankGrid').innerHTML = SOUNDS.map(function (n, i) {
      return '<button data-i="' + i + '">' + n + '</button>';
    }).join('');
    markBank();
  }

  /* ---------- deck ---------- */
  function renderDeck() {
    $('#toneKnobs').innerHTML = TONE.map(function (n, i) {
      var p = 0.2 + ((i * 37) % 60) / 100;
      return '<div class="knob"><div class="dial" style="--p:' + p.toFixed(2) + '"></div>' +
        '<div class="lab">' + n + '</div></div>';
    }).join('');
    $('#fxRow').innerHTML = FX.map(function (n, i) {
      return '<button' + (i === 0 ? ' class="on"' : '') + '>' + (i + 1) + ' · ' + n + '</button>';
    }).join('');
  }

  /* ---------- animation ---------- */
  var t0 = performance.now();
  function frame(t) {
    var ph = (t - t0) / 260;
    drawScope($('#scope'), ph, 300, 56);
    if (state.sheet === 'deck') drawSpectrum(t);
    if (state.sheet === 'bank') drawScope($('#bpScope'), ph * 1.4, 260, 48);
    requestAnimationFrame(frame);
  }

  function drawScope(cv, ph, w, h) {
    if (!cv) return;
    var ctx = cv.getContext('2d');
    ctx.clearRect(0, 0, w, h);
    ctx.strokeStyle = getComputedStyle(win).getPropertyValue('--acc').trim() || '#e23b2e';
    ctx.lineWidth = 2;
    ctx.beginPath();
    for (var i = 0; i <= 90; i++) {
      var x = i / 90 * w;
      var env = Math.exp(-((i / 90) % 1) * 3.4);
      var y = h / 2 - Math.sin(i * 0.42 + ph) * (h * 0.36) * env;
      if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
    }
    ctx.stroke();
  }

  function drawSpectrum(t) {
    var cv = $('#spectrum');
    var ctx = cv.getContext('2d');
    var w = cv.width, h = cv.height;
    ctx.clearRect(0, 0, w, h);
    var n = 24, bw = w / n;
    for (var i = 0; i < n; i++) {
      var v = 0.25 + 0.75 * Math.abs(Math.sin(t / 420 + i * 0.5) * Math.cos(t / 900 + i * 0.17));
      var bh = v * h;
      ctx.fillStyle = 'rgba(125,255,200,' + (0.35 + v * 0.55) + ')';
      ctx.fillRect(i * bw + 2, h - bh, bw - 4, bh);
    }
  }

  /* ---------- wiring ---------- */
  document.addEventListener('click', function (e) {
    var step = e.target.closest('[data-step]');
    if (step) {
      var parts = step.dataset.step.split(':');
      var d = +parts[1];
      if (parts[0] === 'genre') setGenre(state.genre + d);
      if (parts[0] === 'key') setKey(state.key + d);
      if (parts[0] === 'bpm') setBpm(state.bpm + d * 2);
      if (parts[0] === 'sound') setSound(state.sound + d);
      if (parts[0] === 'body') setBody(state.body + d);
      if (parts[0] === 'rims') setRims(state.rims + d);
      return;
    }
    var tab = e.target.closest('[data-sheet]');
    if (tab) { openSheet(tab.dataset.sheet); return; }
    if (e.target.closest('[data-close]')) { closeSheet(); return; }

    var lock = e.target.closest('[data-lock]');
    if (lock) {
      var b = +lock.dataset.lock;
      state.locks[b] = !state.locks[b];
      renderRoll();
      return;
    }
    var card = e.target.closest('.tcard');
    if (card) { applySkin(+card.dataset.i); return; }
    var sound = e.target.closest('#bankGrid button');
    if (sound) { setSound(+sound.dataset.i); return; }
    var cat = e.target.closest('#cats button');
    if (cat) { state.fam = cat.dataset.f; renderThemes(); return; }
    var fx = e.target.closest('#fxRow button');
    if (fx) { fx.classList.toggle('on'); return; }
    var len = e.target.closest('[data-len]');
    if (len) {
      state.len = +len.dataset.len;
      Array.from(document.querySelectorAll('[data-len]')).forEach(function (x) { x.classList.toggle('on', x === len); });
      $('#lcdLen').textContent = state.len + ' BARS';
      setKey(state.key);
      return;
    }
  });

  $('#newKnokk').onclick = newLine;
  $('#hotNew').onclick = newLine;
  $('#genLine').onclick = newLine;
  $('#toRoll').onclick = function () { newLine(); };
  $('#hotPlay').onclick = function () { newLine(); };
  $('#bpWear').onclick = function () { setSound(state.sound); closeSheet(); };
  $('#tRandom').onclick = function () { applySkin(Math.floor(Math.random() * THEMES.length)); };
  $('#legato').onclick = function () { this.classList.toggle('on'); };
  $('#filter').onclick = function () { this.classList.toggle('on'); };

  document.addEventListener('keydown', function (e) {
    if (e.key === 'Escape') { closeSheet(); return; }
    if (state.sheet) return;
    if (e.key === 'ArrowRight') setSound(state.sound + 1);
    if (e.key === 'ArrowLeft') setSound(state.sound - 1);
  });

  /* ---------- fit ---------- */
  function fit() {
    var s = Math.min(1, (window.innerWidth - 16) / 1240, (window.innerHeight - 16) / 820);
    win.style.transform = 'scale(' + s + ')';
  }
  window.addEventListener('resize', fit);

  /* ---------- the street's weather, moving on the stage ----------
     The same looks the plugin draws: snow falls from three depths, rain streaks and drizzles, a wet street gets
     light rain, fog slides past in bands, a clear night carries motes, and every look has a thin haze on the road
     tinted with the skin's light.
     Each drop wraps over a span that starts and ends outside the stage, so nothing pops in at an edge. */

  /* The 24 Holiday themes keep a photograph shot for the season, and its weather is already in the picture: snow
     on the roofs, fireworks over the street, lanterns in mist. The stage draws no moving weather over those, so a
     frozen flake never sits behind a falling one. WET is the exception: that picture shows a wet street with no
     falling rain in it, so light rain over it is one weather, not two. The list matches OWN_PHOTO in export.html
     and the plugin. */
  var OWN_PHOTO = {};
  ('April Fools,Boxing Day,Christmas,Cinco de Mayo,Day of the Dead,Diwali,Earth Day,Easter,Father\'s Day,Groundhog,' +
   'Halloween,Hanukkah,Independence,Juneteenth,Kwanzaa,Lantern Festival,Lunar New Year,Mardi Gras,Mother\'s Day,' +
   'New Year\'s Eve,New Year,St Patrick,Thanksgiving,Valentine').split(',').forEach(function (n) { OWN_PHOTO[n] = 1; });

  var wxKind = 'CLEAR', wxTint = [208, 220, 238], wxStill = false;

  function setWeather(kind, accent2, ownPhoto) {
    wxStill = !!ownPhoto && kind !== 'WET';   // own snow, fog or fireworks are the only weather those get
    wxKind = kind;                            // WET draws light rain, the same as the plugin
    var c = hx(accent2 || '#c9a227');
    wxTint = [0, 1, 2].map(function (i) { return Math.round(206 + (c[i] - 206) * .45); });
  }

  function wxHash(i) { var x = Math.sin(i * 12.9898 + 78.233) * 43758.5453; return x - Math.floor(x); }
  function wxWrap(v, span) { return ((v % span) + span) % span; }
  function wxRgba(a) { return 'rgba(' + wxTint[0] + ',' + wxTint[1] + ',' + wxTint[2] + ',' + a + ')'; }

  function weatherFrame(now) {
    drawWeather(now);
    requestAnimationFrame(weatherFrame);
  }

  /* one picture of the weather at a moment, so it can also be drawn on demand */
  function drawWeather(now) {
    var W = wx.clientWidth, H = wx.clientHeight;
    if (W > 2 && H > 2) {
      if (wx.width !== W || wx.height !== H) { wx.width = W; wx.height = H; }
      var g = wx.getContext('2d');
      g.clearRect(0, 0, W, H);
      if (wxStill) return;
      var t = now / 1000;
      var wind = .55 + .45 * Math.sin(t * .11) + .3 * Math.sin(t * .31 + 1.7);

      if (wxKind === 'SNOW') {
        var n = Math.max(24, Math.min(220, Math.round(W * H / 2200)));
        for (var i = 0; i < n; i++) {
          var d = wxHash(i * 13 + 5), near = d * d;
          var y = wxWrap(wxHash(i * 11 + 3) * (H + 30) + t * (9 + 42 * near), H + 30) - 15;
          var x = wxWrap(wxHash(i * 3 + 1) * W + t * (7 + 26 * near) * (wind - .35) +
            Math.sin(t * (.8 + .6 * d) + i * .7) * (4 + 10 * near), W + 24) - 12;
          g.fillStyle = 'rgba(240,246,255,' + (.18 + .55 * near) + ')';
          g.beginPath(); g.arc(x, y, .6 + 2.4 * near, 0, 6.2832); g.fill();
        }
      } else if (wxKind === 'RAIN') {
        var m = Math.max(18, Math.min(170, Math.round(W * H / 2600)));
        for (var j = 0; j < m; j++) {
          var nr = wxHash(j * 17 + 9); nr *= nr;
          var ry = wxWrap(wxHash(j * 13 + 7) * (H + 80) + t * (480 + 820 * nr), H + 80) - 40;
          var slant = (4 + 26 * nr) * wind;
          var rx = wxWrap(wxHash(j * 5 + 1) * (W + 80) + slant * (ry / H) - 40, W + 80) - 40;
          g.strokeStyle = 'rgba(206,224,244,' + (.2 + .55 * nr) + ')';
          g.lineWidth = .7 + nr * 1.1;
          g.beginPath(); g.moveTo(rx, ry); g.lineTo(rx + slant, ry + 14 + 66 * nr); g.stroke();
        }
        for (var k = 0; k < 60; k++) {
          var kb = wxHash(k * 59 + 21);
          var dy = wxWrap(wxHash(k * 61 + 31) * (H + 40) + t * (260 + 300 * kb), H + 40) - 20;
          var dx = wxWrap(wxHash(k * 53 + 13) * (W + 40) + wind * (dy / H) * 10 - 20, W + 40) - 20;
          g.strokeStyle = 'rgba(200,218,238,.22)';
          g.lineWidth = .7;
          g.beginPath(); g.moveTo(dx, dy); g.lineTo(dx + wind * 2.2, dy + 3 + 5 * kb); g.stroke();
        }
      } else if (wxKind === 'WET') {
        /* light rain: the photograph already shows a wet street, so the drops are few, short, thin and slow, and
           there are no rings on the road, which the photograph's own reflections carry. The same look as the
           plugin's LightRain. */
        var lw = Math.max(18, Math.min(120, Math.round(W * H / 2600 * .65)));
        for (var l = 0; l < lw; l++) {
          var ln = wxHash(l * 17 + 9); ln *= ln;
          var ly = wxWrap(wxHash(l * 13 + 7) * (H + 60) + t * (360 + 460 * ln), H + 60) - 30;
          var ls = (3 + 14 * ln) * wind;
          var lx = wxWrap(wxHash(l * 5 + 1) * (W + 60) + ls * (ly / H) - 30, W + 60) - 30;
          g.strokeStyle = 'rgba(208,226,246,' + (.12 + .37 * ln) + ')';
          g.lineWidth = .65 + .75 * ln;
          g.beginPath(); g.moveTo(lx, ly); g.lineTo(lx + ls, ly + 10 + 32 * ln); g.stroke();
        }
      } else if (wxKind === 'FOG') {
        for (var b = 0; b < 4; b++) {
          var bw = W * (1.2 + .6 * wxHash(b * 37 + 9)), bh = H * (.19 + .13 * wxHash(b * 31 + 5));
          var by = H * (.20 + .18 * b) + Math.sin(t * .22 + b) * 5;
          var bx = wxWrap(t * (6 + 12 * wxHash(b * 37 + 9)) * (wind + .2) + wxHash(b * 31 + 5) * W, W + bw) - bw;
          g.fillStyle = 'rgba(214,226,236,.05)';
          g.fillRect(bx, by, bw, bh);
        }
      } else {
        for (var q = 0; q < 36; q++) {
          var cy = wxWrap(wxHash(q * 47 + 11) * H + t * (2 + 7 * wxHash(q * 43 + 7)), H + 4) - 2;
          var cx = wxWrap(wxHash(q * 41 + 3) * W + t * 4 * wind, W + 4) - 2;
          g.fillStyle = 'rgba(236,240,246,' + (.12 + .3 * wxHash(q * 43 + 7)) + ')';
          g.fillRect(cx, cy, 1.6, 1.6);
        }
      }

      /* the haze on the road, tinted with the skin's light */
      for (var h = 0; h < 3; h++) {
        g.fillStyle = wxRgba(.02 + h * .012);
        g.fillRect(0, H * (.64 + h * .13), W, H * .1);
      }
    }
  }

  /* ---------- boot ---------- */
  renderThemes();
  renderBank();
  renderDeck();
  renderKnobs();
  setGenre(0);
  setBody(0);
  setRims(3);
  setKey(5);
  setSound(0);
  applySkin(0);
  newLine();
  fit();
  requestAnimationFrame(frame);
  requestAnimationFrame(weatherFrame);

  window.knokkin = { skin: applySkin, sound: setSound, sheet: openSheet, close: closeSheet, weather: drawWeather };
})();
