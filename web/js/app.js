/* ============================================================
   OX8 — app
   ============================================================ */

const $ = (s, r = document) => r.querySelector(s);
const $$ = (s, r = document) => Array.prototype.slice.call(r.querySelectorAll(s));

const state = {
  car: 0,
  knobs: {},
  seq: null,
  playing: false,
  env: 0,
  sub: 0,
  rim: 0,
  head: 0,
  cat: 'ALL',
  page: 0,
  fx: {},
  genre: 'Trap',
  key: 'F minor',
  bars: 8,
  bpm: 140,
  tweenId: 0
};

let refs = {};
const mount = document.getElementById('carMount');
const stage = document.getElementById('stage');
const shell = document.getElementById('shell');
const waveCv = document.getElementById('wave');
const waveCtx = waveCv.getContext('2d');

/* ---------------- rng ---------------- */
function mulberry(seed) {
  var a = seed >>> 0;
  return function () {
    a |= 0; a = (a + 0x6D2B79F5) | 0;
    var t = Math.imul(a ^ (a >>> 15), 1 | a);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

function makeLine(seed) {
  var rnd = mulberry(seed || 7);
  return CHORDS.map(function (c) {
    var notes = [];
    var base = rnd() > 0.32 ? 1 : 0;
    notes.push({ r: base, s: +(rnd() * 0.08).toFixed(2), l: 0.32 + rnd() * 0.45 });
    if (rnd() > 0.5) notes.push({ r: rnd() > 0.5 ? 0 : 2, s: 0.48 + rnd() * 0.12, l: 0.24 + rnd() * 0.3 });
    return { chord: c, notes: notes };
  });
}
function cloneLine(l) {
  return l.map(function (b) { return { chord: b.chord, notes: b.notes.map(function (n) { return { r: n.r, s: n.s, l: n.l }; }) }; });
}

/* ---------------- theme vars ---------------- */
function applyVars(t) {
  var r = document.documentElement.style;
  r.setProperty('--accent', t.accent);
  r.setProperty('--accent2', t.accent2);
  r.setProperty('--wash', rgba(t.accent, 0.22));
}

/* ---------------- car mount ---------------- */
function mountCar() {
  var t = CARS[state.car];
  mount.innerHTML = carSVG(t, { seq: state.seq });
  refs = {
    root: mount.querySelector('.carRoot'),
    lid: mount.querySelector('.lid'),
    plateG: mount.querySelector('.plateG'),
    shadow: mount.querySelector('.shadow'),
    glow: mount.querySelector('.glow'),
    pumps: $$('.pump', mount),
    tls: $$('.tl', mount),
    rims: $$('.rim', mount),
    doors: $$('.doorL', mount),
    head: mount.querySelector('.playhead'),
    led: mount.querySelector('.led'),
    hex: mount.querySelector('.hexBtn')
  };
  $$('.knob', mount).forEach(bindKnob);
  $$('.knob', mount).forEach(paintKnob);
  if (refs.hex) {
    refs.hex.addEventListener('pointerdown', function (e) {
      e.stopPropagation();
      newLine();
    });
  }
}

/* ---------------- knobs ---------------- */
function paintKnob(el) {
  var key = el.dataset.key;
  var k = KNOB_DEF[key];
  if (!k) return;
  var cx = +el.dataset.cx || 0, cy = +el.dataset.cy || 0, r = +el.dataset.r || 24;
  var n = (state.knobs[key] - k.min) / (k.max - k.min);
  n = Math.max(0, Math.min(1, n));
  var arc = el.querySelector('.k-arc');
  if (arc) arc.setAttribute('d', arcAbs(cx, cy, r, -134, -134 + 268 * n));
  var rot = el.querySelector('.rot');
  if (rot) rot.setAttribute('transform', 'rotate(' + (-134 + 268 * n).toFixed(1) + ' ' + cx + ' ' + cy + ')');
  var v = el.querySelector('.k-val');
  if (v) v.textContent = k.fmt(state.knobs[key]);
}

function bindKnob(el) {
  var key = el.dataset.key;
  var k = KNOB_DEF[key];
  if (!k) return;
  var drag = null;

  el.addEventListener('pointerdown', function (e) {
    drag = { y: e.clientY, v: state.knobs[key] };
    el.setPointerCapture(e.pointerId);
    e.preventDefault();
    e.stopPropagation();
  });
  el.addEventListener('pointermove', function (e) {
    if (!drag) return;
    e.stopPropagation();
    var speed = e.shiftKey ? 640 : 165;
    var v = drag.v + (drag.y - e.clientY) / speed * (k.max - k.min);
    v = Math.max(k.min, Math.min(k.max, v));
    v = Math.round(v / k.step) * k.step;
    state.knobs[key] = +v.toFixed(2);
    paintKnob(el);
  });
  var stop = function (e) {
    if (!drag) return;
    drag = null;
    try { el.releasePointerCapture(e.pointerId); } catch (err) {}
  };
  el.addEventListener('pointerup', stop);
  el.addEventListener('pointercancel', stop);
}

function tweenTo(target) {
  var from = {};
  Object.keys(target).forEach(function (k) { from[k] = state.knobs[k]; });
  var t0 = performance.now();
  cancelAnimationFrame(state.tweenId);
  function step(now) {
    var p = Math.min(1, (now - t0) / 380);
    var e = 1 - Math.pow(1 - p, 3);
    Object.keys(target).forEach(function (k) { state.knobs[k] = from[k] + (target[k] - from[k]) * e; });
    $$('.knob', mount).forEach(paintKnob);
    if (p < 1) state.tweenId = requestAnimationFrame(step);
  }
  state.tweenId = requestAnimationFrame(step);
}

/* ---------------- loading a car ---------------- */
function setCar(i, silent) {
  state.car = ((i % CARS.length) + CARS.length) % CARS.length;
  var t = CARS[state.car];

  applyVars(t);
  state.seq = state.car === 0 ? cloneLine(LINE) : makeLine(state.car * 97 + 13);
  mountCar();

  document.getElementById('presetName').textContent = t.name;
  document.getElementById('presetCat').textContent = t.cat;
  document.getElementById('stageTag').textContent = 'NOW WEARING \u00b7 ' + t.name.toUpperCase() + ' (' + t.cat + ')';
  document.title = t.name + ' \u2014 OX8 808 engine';
  document.getElementById('demoLine').textContent =
    'DEMO \u00b7 ' + state.key.toUpperCase() + ' \u00b7 ' + state.bars + ' BARS \u00b7 ' + state.bpm + ' BPM';
  document.getElementById('bpmRead').textContent = state.bpm;

  tweenTo({
    rolls: t.drums.rolls, slide: t.drums.slide,
    drive: t.drums.drive, density: t.drums.density
  });

  if (refs.hex) { /* rebuilt above */ }
  markBank();
  markThemes();
  if ($('#engineGrid')) buildEngine();
  if (!silent) hit(41.2, 1);
}

/* ---------------- bank overlay ---------------- */
function buildBank() {
  var grid = $('#bankGrid');
  grid.innerHTML = CARS.map(function (c, i) {
    return '<div class="ov-item" data-i="' + i + '"><i class="dot"></i><span>' + c.name + '</span></div>';
  }).join('') + '<div class="ov-item"><i class="dot"></i><span style="opacity:.5">+ ADD YOUR 808\u2026</span></div>';
  $$('.ov-item[data-i]', grid).forEach(function (el) {
    el.addEventListener('click', function () {
      setCar(+el.dataset.i);
      closeBank();
    });
  });
  $('#bankCount').textContent = CARS.length;
  $('#ovCount').textContent = CARS.length;
}
function markBank() {
  $$('#bankGrid .ov-item[data-i]').forEach(function (el) {
    el.classList.toggle('is-on', +el.dataset.i === state.car);
  });
}
function openBank() { $('#bankOverlay').classList.add('is-open'); }
function closeBank() { $('#bankOverlay').classList.remove('is-open'); }

/* ---------------- theme bank ---------------- */
function buildCats() {
  $('#catRow').innerHTML = CATS.map(function (c) {
    return '<button class="chip' + (c === state.cat ? ' on' : '') + '" data-cat="' + c + '">' + c + '</button>';
  }).join('');
  $$('.chip').forEach(function (el) {
    el.addEventListener('click', function () {
      state.cat = el.dataset.cat;
      state.page = 0;
      buildCats();
      renderThemes();
    });
  });
}

function filtered() {
  return state.cat === 'ALL' ? CARS : CARS.filter(function (c) { return c.cat === state.cat; });
}

function renderThemes() {
  var list = filtered();
  var per = 20;
  var pages = Math.max(1, Math.ceil(list.length / per));
  if (state.page > pages - 1) state.page = pages - 1;
  if (state.page < 0) state.page = 0;
  var slice = list.slice(state.page * per, state.page * per + per);

  $('#themeGrid').innerHTML = slice.map(function (c) {
    return '<article class="tcard' + (c.i === state.car ? ' is-on' : '') + '" data-i="' + c.i + '">' +
      '<div class="tmini">' + carSVG(c, { mini: true, seq: LINE }) + '</div>' +
      '<div class="tbody"><h4>' + c.name + '</h4><div class="tcat">' + c.cat + ' \u00b7 ' + SUBS_short(c.subs) + '</div>' +
      '<div class="tstrip"><i style="background:' + c.paint + '"></i><i style="background:' + c.accent + '"></i><i style="background:' + c.tail + '"></i></div></div>' +
    '</article>';
  }).join('');

  $$('.tcard').forEach(function (el) {
    el.addEventListener('click', function () { setCar(+el.dataset.i); });
  });

  $('#themeInfo').textContent = list.length + ' CARS \u00b7 PAGE ' + (state.page + 1) + '/' + pages +
    ' \u00b7 NOW WEARING ' + CARS[state.car].name.toUpperCase();
  window.__pages = pages;
}

function SUBS_short(s) { return s === 'quad' ? '10" \u00d7 4' : s === 'solo' ? '15" + 6.5"' : '12" \u00d7 2'; }

function markThemes() {
  $$('.tcard').forEach(function (el) { el.classList.toggle('is-on', +el.dataset.i === state.car); });
}

/* ---------------- dragon ---------------- */
function buildDragon() {
  var sel = $('#dGenre');
  sel.innerHTML = GENRES.map(function (g) {
    return '<option' + (g === state.genre ? ' selected' : '') + '>' + g + '</option>';
  }).join('');
  sel.addEventListener('change', function () { state.genre = sel.value; refreshDemo(); });

  var ks = $('#dKey');
  ks.innerHTML = KEYS.map(function (k) {
    return '<option' + (k === state.key ? ' selected' : '') + '>' + k + '</option>';
  }).join('');
  ks.addEventListener('change', function () { state.key = ks.value; refreshDemo(); });

  $$('#dLen button').forEach(function (b) {
    b.addEventListener('click', function () {
      $$('#dLen button').forEach(function (x) { x.classList.toggle('on', x === b); });
      state.bars = +b.dataset.bars;
      refreshDemo();
    });
  });

  buildEngine();

  $('#fxRow').innerHTML = FX.map(function (f) {
    return '<button class="fx" data-fx="' + f + '">' + f + '</button>';
  }).join('');
  $$('.fx').forEach(function (b) {
    b.addEventListener('click', function () {
      state.fx[b.dataset.fx] = !state.fx[b.dataset.fx];
      b.classList.toggle('on', !!state.fx[b.dataset.fx]);
    });
  });
}

function buildEngine() {
  var t = CARS[state.car];
  $('#engineGrid').innerHTML = ENGINE_ORDER.map(function (key) {
    return '<div class="knob-box"><svg viewBox="-44 -38 88 100">' +
      knobSVG(0, 0, 24, key, state.knobs[key], t.accent) + '</svg></div>';
  }).join('');
  $$('#engineGrid .knob').forEach(bindKnob);
  $$('#engineGrid .knob').forEach(paintKnob);
}

function refreshDemo() {
  document.getElementById('demoLine').textContent =
    'DEMO \u00b7 ' + state.key.toUpperCase() + ' \u00b7 ' + state.bars + ' BARS \u00b7 ' + state.bpm + ' BPM';
}

/* ---------------- pads + hits ---------------- */
function buildPads() {
  $('#padRow').innerHTML = PADS.map(function (p, i) {
    return '<div class="pad" data-i="' + i + '"><b>' + p.note + '</b><span>' + p.freq.toFixed(1) + ' HZ</span></div>';
  }).join('');
  $$('.pad').forEach(function (el) {
    el.addEventListener('pointerdown', function (e) {
      e.preventDefault();
      hit(PADS[+el.dataset.i].freq, 1);
      el.classList.add('is-hit');
      setTimeout(function () { el.classList.remove('is-hit'); }, 140);
    });
  });
}

function hit(freq, vel) {
  state.env = Math.min(1.2, state.env + vel * 0.85);
  state.sub = Math.min(1.2, state.sub + vel * 0.8);
  var hz = document.getElementById('scopeHz');
  if (hz && freq) hz.textContent = freq.toFixed(1) + ' HZ';
}

function newLine() {
  state.seq = makeLine((Math.random() * 1e6) | 0);
  mountCar();
  hit(41.2, 1);
}

/* ---------------- boards ---------------- */
function showBoard(id) {
  var current = $('.board.is-active');
  if (current && current.id === 'board-' + id) id = 'studio';
  $$('.board').forEach(function (b) { b.classList.toggle('is-active', b.id === 'board-' + id); });
  $$('.tbtn[data-board]').forEach(function (b) { b.classList.toggle('on', b.dataset.board === id); });
}

/* ---------------- scope ---------------- */
function drawWave(now) {
  var w = waveCv.clientWidth, h = waveCv.clientHeight;
  if (!w || !h) return;
  var dpr = Math.min(2, window.devicePixelRatio || 1);
  if (waveCv.width !== Math.round(w * dpr) || waveCv.height !== Math.round(h * dpr)) {
    waveCv.width = Math.round(w * dpr);
    waveCv.height = Math.round(h * dpr);
  }
  var ctx = waveCtx;
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  ctx.clearRect(0, 0, w, h);

  var t = CARS[state.car];
  ctx.strokeStyle = rgba(INK, 0.14);
  ctx.lineWidth = 1;
  ctx.beginPath(); ctx.moveTo(0, h / 2); ctx.lineTo(w, h / 2); ctx.stroke();

  var k = state.knobs;
  var amp = (h / 2 - 3) * (0.18 + Math.min(1.2, state.env) * 0.82);
  var cycles = 2 + (k.slide / 100) * 3;
  var tau = 0.35 + k.density / 160;
  var drive = 1 + k.drive / 20;
  var n = Math.max(2, Math.floor(w / 2));
  var pts = [];
  for (var i = 0; i <= n; i++) {
    var tt = i / n;
    var v = Math.sin(2 * Math.PI * cycles * tt + now * 0.0011) * Math.exp(-tt / tau);
    v = Math.tanh(v * drive);
    pts.push([i / n * w, h / 2 - v * amp]);
  }
  ctx.beginPath();
  ctx.moveTo(pts[0][0], h / 2);
  pts.forEach(function (p) { ctx.lineTo(p[0], p[1]); });
  ctx.lineTo(w, h / 2);
  ctx.closePath();
  ctx.fillStyle = rgba(t.accent, 0.32);
  ctx.fill();
  ctx.beginPath();
  pts.forEach(function (p, idx) { idx ? ctx.lineTo(p[0], p[1]) : ctx.moveTo(p[0], p[1]); });
  ctx.strokeStyle = rgba(INK, 0.85);
  ctx.lineWidth = 1.4;
  ctx.stroke();
}

/* ---------------- animation ---------------- */
var last = performance.now();

function frame(now) {
  var dt = Math.min(0.05, (now - last) / 1000);
  last = now;
  var k = state.knobs;

  state.env *= Math.exp(-dt / (0.05 + (k.slide / 100) * 0.7));
  state.sub *= Math.exp(-dt / (0.09 + (k.density / 100) * 0.8));
  state.rim = (state.rim + dt * k.rolls * 1.6) % 360;

  var env = Math.min(1.2, state.env);

  if (refs.root) {
    var punch = state.sub * (1.6 + k.density * 0.09) + env * 3.4;
    refs.root.setAttribute('transform', 'translate(0 ' + (-punch + Math.sin(now / 42) * env * 0.5).toFixed(2) + ')');

    if (refs.shadow) {
      var sc = 1 - punch * 0.0011;
      refs.shadow.setAttribute('transform', 'translate(460 524) scale(' + sc.toFixed(3) + ') translate(-460 -524)');
    }
    if (refs.glow) refs.glow.setAttribute('opacity', (0.08 + state.sub * 0.26).toFixed(3));

    var cone = 1 + env * (0.04 + (k.density / 100) * 0.09) + state.sub * 0.02;
    refs.pumps.forEach(function (c, i) {
      c.setAttribute('transform', 'scale(' + (cone + Math.sin(now / 22 + i) * env * 0.02).toFixed(3) + ')');
    });

    refs.tls.forEach(function (l) { l.setAttribute('opacity', (0.9 + env * 0.1).toFixed(3)); });

    if (refs.lid) refs.lid.setAttribute('transform', 'rotate(' + (env * 0.9 + Math.sin(now / 60) * env * 0.5).toFixed(2) + ' 460 208)');
    if (refs.plateG) refs.plateG.setAttribute('transform', 'rotate(' + (Math.sin(now / 19) * env * k.drive * 0.012).toFixed(2) + ' 460 486)');
    refs.rims.forEach(function (r) {
      r.setAttribute('transform', 'rotate(' + state.rim.toFixed(1) + ' ' + r.dataset.cx + ' ' + r.dataset.cy + ')');
    });
    refs.doors.forEach(function (d) {
      var wob = Math.sin(now / 70) * env * 2;
      d.setAttribute('transform', 'rotate(' + ((+d.dataset.base) + wob).toFixed(2) + ' 196 372)');
    });

    if (refs.head) {
      var p = state.playing ? (((now / 1000) * (state.bpm / 60) / 32) % 1) : 0;
      var x = 272 + p * 376;
      refs.head.setAttribute('x1', x.toFixed(1));
      refs.head.setAttribute('x2', x.toFixed(1));
      refs.head.setAttribute('opacity', state.playing ? 0.9 : 0.25);
    }
    if (refs.led) refs.led.setAttribute('opacity', (0.25 + env * 0.75).toFixed(3));
  }

  drawWave(now);
  requestAnimationFrame(frame);
}

/* ---------------- fit ---------------- */
function fit() {
  var s = Math.min(1, (window.innerWidth - 24) / 1220, (window.innerHeight - 24) / 800);
  shell.style.transform = 'scale(' + s.toFixed(3) + ')';
}

/* ---------------- boot ---------------- */
function boot() {
  state.knobs = Object.assign({}, ENGINE_DEFAULT);
  var d = CARS[0].drums;
  state.knobs.rolls = d.rolls;
  state.knobs.slide = d.slide;
  state.knobs.drive = d.drive;
  state.knobs.density = d.density;
  state.seq = cloneLine(LINE);

  buildBank();
  buildCats();
  renderThemes();
  buildDragon();
  buildPads();
  setCar(0, true);
  fit();
  requestAnimationFrame(frame);
}

/* ---------------- events ---------------- */
document.getElementById('prevCar').addEventListener('click', function () { setCar(state.car - 1); });
document.getElementById('nextCar').addEventListener('click', function () { setCar(state.car + 1); });
document.getElementById('openBank').addEventListener('click', function () {
  openBank();
  var cur = $('#bankGrid .is-on');
  if (cur) cur.scrollIntoView({ block: 'center' });
});
document.getElementById('closeBank').addEventListener('click', closeBank);
document.getElementById('bankOverlay').addEventListener('click', function (e) {
  if (e.target.id === 'bankOverlay') closeBank();
});

$$('.tbtn[data-board]').forEach(function (b) {
  b.addEventListener('click', function () { showBoard(b.dataset.board); });
});

document.getElementById('playBtn').addEventListener('click', function () {
  state.playing = !state.playing;
  this.classList.toggle('on', state.playing);
  this.textContent = state.playing ? 'STOP' : 'PLAY';
});

document.getElementById('randomBtn').addEventListener('click', function () {
  setCar(Math.floor(Math.random() * CARS.length));
});

document.getElementById('randCar').addEventListener('click', function () {
  setCar(Math.floor(Math.random() * CARS.length));
});
document.getElementById('shuffleCars').addEventListener('click', function () {
  state.cat = 'ALL';
  state.page = 0;
  buildCats();
  renderThemes();
  setCar(Math.floor(Math.random() * CARS.length));
});
document.getElementById('prevPage').addEventListener('click', function () {
  state.page = Math.max(0, state.page - 1);
  renderThemes();
});
document.getElementById('nextPage').addEventListener('click', function () {
  state.page = Math.min((window.__pages || 1) - 1, state.page + 1);
  renderThemes();
});

document.getElementById('genLine').addEventListener('click', newLine);
document.getElementById('legatoBtn').addEventListener('click', function () {
  this.classList.toggle('on');
  this.textContent = this.classList.contains('on') ? 'LEGATO \u00b7 ON' : 'LEGATO \u00b7 SLIDES';
  hit(41.2, 0.7);
});
document.getElementById('filterBtn').addEventListener('click', function () {
  this.classList.toggle('on');
  this.textContent = this.classList.contains('on') ? 'FILTER \u00b7 ON' : 'FILTER \u00b7 OFF';
});

stage.addEventListener('pointerdown', function () { hit(41.2, 1); });

window.addEventListener('resize', fit);
window.addEventListener('keydown', function (e) {
  if (e.code === 'Space') { e.preventDefault(); hit(41.2, 1); }
  if (e.key === 'ArrowRight') setCar(state.car + 1);
  if (e.key === 'ArrowLeft') setCar(state.car - 1);
  if (e.key === 'Escape') closeBank();
  if (e.key === 'r' || e.key === 'R') setCar(Math.floor(Math.random() * CARS.length));
});

boot();
