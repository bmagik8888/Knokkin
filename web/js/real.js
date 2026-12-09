/* ============================================================
   OX8 — realistic studio render logic
   ============================================================ */
(function () {
  'use strict';

  var $ = function (s) { return document.querySelector(s); };
  var win = $('#win');

  var state = {
    car: 0,
    knobs: { rolls: 30, slide: 5, drive: 0, density: 35 },
    seq: null,
    page: 0,
    cat: 'ALL',
    board: 'studio',
    drum: 0
  };

  var PER_PAGE = 20;

  /* the car lot — every render is the same stage: trunk/bed open on the subs, doors open on the pods */
  var CAR_BODIES = [
    { id: 'BOX SEDAN', src: 'assets/doors.jpg', hue: 178 },
    { id: 'BOAT TAIL', src: 'assets/cars/boat.jpg', hue: 16 },
    { id: 'FASTBACK', src: 'assets/cars/fastback.jpg', hue: 288 },
    { id: 'MUSCLE SEDAN', src: 'assets/cars/sedan.jpg', hue: 356 },
    { id: 'CONVERTIBLE', src: 'assets/cars/vert.jpg', hue: 76 },
    { id: 'WIDEBODY', src: 'assets/cars/wide.jpg', hue: 52 },
    { id: 'DONK', src: 'assets/cars/donk.jpg', hue: 316 },
    { id: 'WAGON', src: 'assets/cars/wagon.jpg', hue: 34 },
    { id: 'TRUCK', src: 'assets/cars/truck.jpg', hue: 190 }
  ];
  var CANDY_BODY = { id: 'CANDY CAR', src: 'assets/candy.jpg', hue: 0 };

  /* presets that wear the painted candy car instead of a studio body */
  var CANDY = ['Candy 808', 'Candy Apple', 'Bubblegum', 'Crayon Box', 'Sunday Funnies', 'Toon Boom', 'Kool-Aid', 'Mango', 'Banana Pudding'];
  function isCandy(c) { return CANDY.indexOf(c.name) >= 0; }

  function hueDist(a, b) {
    var d = Math.abs(a - b) % 360;
    return d > 180 ? 360 - d : d;
  }

  /* each preset wears the body whose own paint is closest, so the repaint stays believable */
  function bodyOf(c) {
    if (isCandy(c)) return CANDY_BODY;
    var p = hslOf(c.paint);
    if (p.s < 0.34) return CAR_BODIES[0];
    var best = CAR_BODIES[0], bd = 999;
    CAR_BODIES.forEach(function (b) {
      var d = hueDist(p.h, b.hue);
      if (d < bd) { bd = d; best = b; }
    });
    return best;
  }
  function photoOf(c) { return bodyOf(c).src; }
  function gradeFor(c) {
    if (isCandy(c)) return { hue: '0deg', sat: '1', bri: '1' };
    return gradeOf(c.paint, bodyOf(c).hue);
  }

  /* ---------- colour grade from paint hex ---------- */
  function hslOf(hex) {
    var c = hex2rgb(hex), r = c[0] / 255, g = c[1] / 255, b = c[2] / 255;
    var max = Math.max(r, g, b), min = Math.min(r, g, b), l = (max + min) / 2, h = 0, s = 0;
    if (max !== min) {
      var d = max - min;
      s = l > 0.5 ? d / (2 - max - min) : d / (max + min);
      if (max === r) h = (g - b) / d + (g < b ? 6 : 0);
      else if (max === g) h = (b - r) / d + 2;
      else h = (r - g) / d + 4;
      h *= 60;
    }
    return { h: h, s: s, l: l };
  }

  /* base is the body's own paint hue — see the CAR_BODIES table above */
  function gradeOf(hex, base) {
    var c = hslOf(hex);
    /* neutral / metallic paints keep the render's own paint, lifted to studio brightness */
    if (c.s < 0.34) {
      return {
        hue: '0deg',
        sat: (0.96 + c.l * 0.28).toFixed(2),
        bri: (1.46 + c.l * 0.22).toFixed(2)
      };
    }
    var shift = ((c.h - (base || 178) + 540) % 360) - 180;
    shift = Math.max(-42, Math.min(42, shift));
    return {
      hue: shift.toFixed(1) + 'deg',
      sat: (0.62 + c.s * 0.72).toFixed(2),
      bri: (0.66 + c.l * 0.62).toFixed(2)
    };
  }

  /* ---------- sequencer line ---------- */
  function makeLine(seed) {
    var out = [];
    for (var i = 0; i < 8; i++) {
      var r = (seed + i * 3) % 3;
      var notes = [{ r: (r + 1) % 3, s: 0.05, l: 0.55 + ((seed + i) % 3) * 0.08 }];
      if ((seed + i) % 4 === 1) notes.push({ r: (r + 2) % 3, s: 0.55, l: 0.38 });
      out.push({ chord: CHORDS[i], notes: notes });
    }
    return out;
  }

  /* ---------- knobs ---------- */
  function knobHTML(key, v) {
    var k = KNOB_DEF[key];
    var p = (v - k.min) / (k.max - k.min);
    return '<div class="knob" data-key="' + key + '">' +
      '<div class="kstack">' +
      '<div class="ring" style="--deg:' + (p * 270).toFixed(1) + 'deg"></div>' +
      '<div class="dial" style="--rot:' + (-135 + p * 270).toFixed(1) + 'deg"></div>' +
      '</div>' +
      '<div class="val">' + k.fmt(v) + '</div>' +
      '<div class="lab">' + k.label + '</div>' +
      '</div>';
  }

  function renderKnobs() {
    $('#knobRow').innerHTML = ['rolls', 'slide', 'drive', 'density'].map(function (k) {
      return knobHTML(k, state.knobs[k]);
    }).join('');
  }

  function bindKnobs(root) {
    root.querySelectorAll('.knob').forEach(function (el) {
      var key = el.dataset.key, k = KNOB_DEF[key];
      if (!k) return;
      var startY = 0, startV = 0;
      el.addEventListener('pointerdown', function (e) {
        startY = e.clientY; startV = state.knobs[key];
        el.setPointerCapture(e.pointerId);
        el._drag = true;
      });
      el.addEventListener('pointermove', function (e) {
        if (!el._drag) return;
        var d = (startY - e.clientY) / 160 * (k.max - k.min);
        var v = Math.round((startV + d) / k.step) * k.step;
        state.knobs[key] = Math.max(k.min, Math.min(k.max, v));
        el.outerHTML = knobHTML(key, state.knobs[key]);
        bindKnobs(root);
      });
      el.addEventListener('pointerup', function () { el._drag = false; });
    });
  }

  /* ---------- roll ---------- */
  function rollMarkup() {
    var html = '';
    for (var i = 0; i < 8; i++) {
      var n = state.seq[i];
      html += '<div class="lane">';
      html += '<span class="ch">' + n.chord + '</span>';
      html += '<span class="gl" style="top:70%"></span><span class="gl" style="top:40%"></span><span class="gl" style="top:10%"></span>';
      n.notes.forEach(function (nt) {
        var bottom = nt.r === 0 ? 70 : nt.r === 1 ? 40 : 10;
        html += '<span class="bar" style="left:' + (nt.s * 100).toFixed(1) + '%;width:' + (nt.l * 100).toFixed(1) + '%;bottom:' + bottom + '%"></span>';
      });
      html += '</div>';
    }
    return html;
  }

  function renderRoll() {
    $('#lanes').innerHTML = rollMarkup();
    var dl = $('#dlanes');
    if (dl) dl.innerHTML = rollMarkup();
  }

  /* ---------- pads ---------- */
  function renderPads() {
    $('#pads').innerHTML = PADS.map(function (p) {
      return '<button class="pad" data-note="' + p.note + '"><b>' + p.note + '</b><span>' + p.freq.toFixed(1) + ' HZ</span></button>';
    }).join('');
  }

  /* ---------- scope ---------- */
  function drawScope(phase) {
    var pts = [];
    for (var i = 0; i <= 60; i++) {
      var x = i / 60 * 300;
      var env = Math.exp(-((i / 60) % 1) * 3.2);
      var y = 20 - Math.sin(i * 0.55 + phase) * 13 * env;
      pts.push(x.toFixed(1) + ',' + y.toFixed(1));
    }
    $('#scope').innerHTML = '<polyline points="' + pts.join(' ') + '"></polyline>';
  }

  /* ---------- apply a preset ---------- */
  function setCar(i) {
    state.car = i;
    var c = CARS[i];
    var g = gradeFor(c);
    var src = photoOf(c);
    $('#photo').src = src;
    $('#pblur').style.backgroundImage = 'url(' + src + ')';
    document.querySelector('.sheet').style.backgroundImage = 'none';
    win.style.setProperty('--hue', g.hue);
    win.style.setProperty('--sat', g.sat);
    win.style.setProperty('--bri', g.bri);
    win.style.setProperty('--acc', mix(c.accent, '#fff', 0.18));

    $('#pname').textContent = c.name;
    $('#pcat').textContent = c.cat + ' · ' + (c.subs === 'quad' ? '15" · 4' : c.subs === 'solo' ? '15" · 1' : '12" · 2');
    if ($('#body')) $('#body').textContent = bodyOf(c).id;
    $('#wearing').textContent = c.name;
    $('#readSub').textContent = PADS[(i % 5)].note;

    state.knobs = {
      rolls: c.drums.rolls,
      slide: c.drums.slide,
      drive: c.drums.drive,
      density: c.drums.density
    };
    state.seq = i === 0 ? LINE : makeLine(i * 97 + 13);
    renderKnobs();
    bindKnobs($('#knobRow'));
    renderRoll();
    markBank();
  }

  /* ---------- bank ---------- */
  function openBank() {
    showBoard('bank');
    markBank();
  }
  function closeBank() {
    $('#bank').classList.remove('on');
    if (state.board === 'bank') state.board = 'studio';
  }
  function markBank() {
    var cur = document.querySelector('#bankGrid .cur');
    if (cur) cur.classList.remove('cur');
    var el = document.querySelector('#bankGrid [data-i="' + state.car + '"]');
    if (el) el.classList.add('cur');
    bankSide(state.car);
  }

  function bankSide(i) {
    var c = CARS[i];
    var g = gradeFor(c);
    var side = document.querySelector('.bankSide');
    document.querySelector('#bpImg').src = photoOf(c);
    side.style.setProperty('--hue', g.hue);
    side.style.setProperty('--sat', g.sat);
    side.style.setProperty('--bri', g.bri);
    $('#bpName').textContent = c.name;
    $('#bpCat').textContent = c.cat + ' · ' + (c.subs === 'quad' ? '15" · 4' : c.subs === 'solo' ? '15" · 1' : '12" · 2');
    $('#bpChips').innerHTML = '<i style="background:' + c.paint + '"></i><i style="background:' + c.accent + '"></i><i style="background:' + c.tail + '"></i>';
    $('#bpDepth').textContent = PADS[i % 5].note;
    $('#bpSubs').textContent = c.subs.toUpperCase();
    if ($('#bpBody')) $('#bpBody').textContent = bodyOf(c).id;
  }

  function renderBank() {
    $('#bankGrid').innerHTML = CARS.map(function (c, i) {
      return '<button data-i="' + i + '">' + c.name + '</button>';
    }).join('');
    $('#bankGrid').addEventListener('click', function (e) {
      var b = e.target.closest('button');
      if (!b) return;
      setCar(+b.dataset.i);
      closeBank();
    });
    $('#bankGrid').addEventListener('mouseover', function (e) {
      var b = e.target.closest('button');
      if (b) bankSide(+b.dataset.i);
    });
    $('#bpWear').addEventListener('click', function () {
      setCar(state.car);
      closeBank();
    });
  }

  /* ---------- theme bank ---------- */
  function renderThemes() {
    var list = state.cat === 'ALL' ? CARS : CARS.filter(function (c) { return c.cat === state.cat; });
    var pages = Math.max(1, Math.ceil(list.length / PER_PAGE));
    if (state.page >= pages) state.page = 0;
    var slice = list.slice(state.page * PER_PAGE, state.page * PER_PAGE + PER_PAGE);
    $('#themeGrid').innerHTML = slice.map(function (c) {
      var g = gradeFor(c);
      return '<div class="tcard' + (c.i === state.car ? ' cur' : '') + '" data-i="' + c.i + '" style="--h:' + g.hue + ';--s:' + g.sat + ';--b:' + g.bri + '">' +
        '<img src="' + photoOf(c) + '" alt="">' +
        '<div class="tn">' + c.name + '<span>' + c.cat + '</span></div></div>';
    }).join('');
    $('#tFoot').textContent = list.length + ' CARS · PAGE ' + (state.page + 1) + '/' + pages;
    document.querySelectorAll('#cats button').forEach(function (b) {
      b.classList.toggle('on', b.dataset.c === state.cat);
    });
  }

  function renderCats() {
    $('#cats').innerHTML = CATS.map(function (c) {
      return '<button data-c="' + c + '">' + c + '</button>';
    }).join('');
    $('#cats').addEventListener('click', function (e) {
      var b = e.target.closest('button');
      if (!b) return;
      state.cat = b.dataset.c;
      state.page = 0;
      renderThemes();
    });
    $('#themeGrid').addEventListener('click', function (e) {
      var card = e.target.closest('.tcard');
      if (!card) return;
      setCar(+card.dataset.i);
      showBoard('studio');
    });
  }

  /* ---------- dragon ---------- */
  function renderDragon() {
    var eng = {};
    ENGINE_ORDER.forEach(function (k) { eng[k] = ENGINE_DEFAULT[k]; });
    $('#engine').innerHTML = ENGINE_ORDER.map(function (k) { return knobHTML(k, eng[k]); }).join('');
    bindKnobs($('#engine'));
    $('#fx').innerHTML = FX.map(function (f, i) { return '<span class="' + (i < 1 ? 'on' : '') + '">' + f + '</span>'; }).join('');
    $('#dGenre').innerHTML = GENRES.map(function (g) { return '<option>' + g + '</option>'; }).join('');
    $('#dKey').innerHTML = KEYS.map(function (k) { return '<option>' + k + '</option>'; }).join('');
    $('#dGenre').value = 'Trap';
    $('#dKey').value = 'F minor';
    if ($('#dlanes')) $('#dlanes').innerHTML = rollMarkup();
  }

  /* ---------- boards ---------- */
  function showBoard(name) {
    state.board = name;
    ['bank', 'themes', 'dragon'].forEach(function (id) {
      $('#' + id).classList.toggle('on', id === name);
    });
    if (name === 'themes') renderThemes();
    if (name === 'dragon') renderDragon();
    $('#bThemes').classList.toggle('on', name === 'themes');
    $('#bDragon').classList.toggle('on', name === 'dragon');
  }

  /* ---------- wiring ---------- */
  $('#prev').onclick = function () { setCar((state.car - 1 + CARS.length) % CARS.length); };
  $('#next').onclick = function () { setCar((state.car + 1) % CARS.length); };
  $('#bBank').onclick = openBank;
  $('#bankClose').onclick = function () { closeBank(); showBoard('studio'); };
  $('#bThemes').onclick = function () { showBoard(state.board === 'themes' ? 'studio' : 'themes'); };
  $('#bDragon').onclick = function () { showBoard(state.board === 'dragon' ? 'studio' : 'dragon'); };
  $('#dragonClose').onclick = function () { showBoard('studio'); };
  $('#tPrev').onclick = function () {
    var n = Math.ceil(CARS.length / PER_PAGE);
    state.page = (state.page - 1 + n) % n; renderThemes();
  };
  $('#tNext').onclick = function () {
    var n = Math.ceil(CARS.length / PER_PAGE);
    state.page = (state.page + 1) % n; renderThemes();
  };
  $('#tRandom').onclick = function () {
    setCar(Math.floor(Math.random() * CARS.length));
    state.page = 0; renderThemes();
  };
  $('#newLine').onclick = function () {
    state.seq = makeLine(Date.now() % 997);
    renderRoll();
  };

  window.addEventListener('keydown', function (e) {
    if (e.key === 'Escape') { closeBank(); showBoard('studio'); }
    if (state.board !== 'studio') return;
    if (e.key === 'ArrowRight') $('#next').click();
    if (e.key === 'ArrowLeft') $('#prev').click();
  });

  /* ---------- fit to viewport ---------- */
  function fit() {
    var s = Math.min(1, (window.innerWidth - 16) / 1220, (window.innerHeight - 16) / 800);
    win.style.transform = 'scale(' + s + ')';
  }
  window.addEventListener('resize', fit);

  /* ---------- boot ---------- */
  CAR_BODIES.concat([CANDY_BODY]).forEach(function (b) { var im = new Image(); im.src = b.src; });
  renderBank();
  renderCats();
  renderPads();
  setCar(0);
  fit();

  var t0 = performance.now();
  (function frame(t) {
    drawScope((t - t0) / 260);
    var ph = ((t - t0) / 3200) % 1;
    var head = $('#playhead');
    head.style.left = (10 + ph * (head.parentElement.clientWidth - 24)) + 'px';
    requestAnimationFrame(frame);
  })(t0);

  window.setCar = setCar;
  window.showBoard = showBoard;
  window.openBank = openBank;
  window.closeBank = closeBank;
})();
