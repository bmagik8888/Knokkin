/* ============================================================
   OX8 — the car IS the plugin (flat vector, rear view)
   trunk = 808 piano roll · lid = knob deck · bumper = plate
   ============================================================ */

/* INK + colour helpers come from data.js */
function arcAbs(cx, cy, r, a0, a1) {
  var p = function (deg) {
    var a = (deg - 90) * Math.PI / 180;
    return [cx + r * Math.cos(a), cy + r * Math.sin(a)];
  };
  if (Math.abs(a1 - a0) < 0.01) {
    var q = p(a0);
    return 'M' + q[0].toFixed(2) + ' ' + q[1].toFixed(2) + 'L' + q[0].toFixed(2) + ' ' + (q[1] + 0.01).toFixed(2);
  }
  var s = p(a0), e = p(a1);
  var large = Math.abs(a1 - a0) > 180 ? 1 : 0;
  return 'M' + s[0].toFixed(2) + ' ' + s[1].toFixed(2) + 'A' + r + ' ' + r + ' 0 ' + large + ' 1 ' + e[0].toFixed(2) + ' ' + e[1].toFixed(2);
}

function spk(x, y, r, cap, big) {
  var s = '';
  for (var i = 0; i < 4; i++) {
    var a = i * Math.PI / 2 + Math.PI / 4;
    s += '<circle cx="' + (Math.cos(a) * r * 0.86).toFixed(1) + '" cy="' + (Math.sin(a) * r * 0.86).toFixed(1) +
      '" r="' + Math.max(1.1, r * 0.05).toFixed(1) + '" fill="' + INK + '" opacity=".4"/>';
  }
  return '<g class="spk" transform="translate(' + x + ' ' + y + ')">' +
    '<circle r="' + r + '" fill="#F4EFE3" stroke="' + INK + '" stroke-width="' + (big ? 2.4 : 2) + '"/>' +
    '<g class="pump">' +
      '<circle r="' + (r * 0.74).toFixed(1) + '" fill="#2C2B27" stroke="' + INK + '" stroke-width="1.6"/>' +
      '<circle r="' + (r * 0.34).toFixed(1) + '" fill="' + cap + '" stroke="' + INK + '" stroke-width="1.4"/>' +
    '</g>' + s + '</g>';
}

function knobSVG(x, y, r, key, val, accent) {
  var k = KNOB_DEF[key];
  return '<g class="knob" data-key="' + key + '" data-cx="0" data-cy="0" data-r="' + r + '" transform="translate(' + x + ' ' + y + ')">' +
    '<circle r="' + (r + 4) + '" fill="#FBF6EA" stroke="' + INK + '" stroke-width="2"/>' +
    '<path class="k-track" d="' + arcAbs(0, 0, r, -134, 134) + '" fill="none" stroke="' + rgba(INK, 0.15) + '" stroke-width="3.6" stroke-linecap="round"/>' +
    '<path class="k-arc" d="' + arcAbs(0, 0, r, -134, -134) + '" fill="none" stroke="' + accent + '" stroke-width="3.6" stroke-linecap="round"/>' +
    '<circle r="' + (r * 0.6).toFixed(1) + '" fill="#EFE8D8" stroke="' + INK + '" stroke-width="1.2" opacity=".85"/>' +
    '<g class="rot"><line x1="0" y1="' + (-(r - 2)) + '" x2="0" y2="' + (-(r - 9)) + '" stroke="' + INK + '" stroke-width="2.2" stroke-linecap="round"/></g>' +
    '<text class="k-val" x="0" y="3.5" text-anchor="middle" font-size="10" font-weight="600" fill="' + INK + '" font-family="Bahnschrift, sans-serif">' + k.fmt(val) + '</text>' +
    '<text x="0" y="' + (r + 15) + '" text-anchor="middle" font-size="7" letter-spacing="1.6" fill="' + INK + '" opacity=".65" font-family="Bahnschrift, sans-serif">' + k.label + '</text>' +
  '</g>';
}

function seqMarkup(t, seq, mini) {
  var X = 278, Y = 226, W = 364, H = 94;
  var colW = W / 8;
  var rows = [251, 273, 295];
  var out = '<rect x="' + X + '" y="' + Y + '" width="' + W + '" height="' + H + '" rx="5" fill="#0F131A" stroke="' + INK + '" stroke-width="2.5"/>';

  for (var i = 0; i < 8; i++) {
    var x = X + i * colW;
    out += '<line x1="' + x + '" y1="' + Y + '" x2="' + x + '" y2="' + (Y + H - 5) + '" stroke="#ffffff" stroke-opacity=".09" stroke-width="1"/>';
    if (!mini) {
      out += '<text x="' + (x + 5) + '" y="' + (Y + 14) + '" font-size="8.5" fill="#E7DFCB" font-family="Bahnschrift, sans-serif">' + seq[i].chord + '</text>';
    }
  }
  rows.forEach(function (ry) {
    out += '<line x1="' + X + '" y1="' + (ry - 8) + '" x2="' + (X + W) + '" y2="' + (ry - 8) + '" stroke="#ffffff" stroke-opacity=".06" stroke-width="1"/>';
  });

  seq.forEach(function (bar, bi) {
    bar.notes.forEach(function (n) {
      var x0 = X + bi * colW + 5 + n.s * (colW - 12);
      var w = Math.max(9, n.l * (colW - 12));
      var y = rows[n.r];
      out += '<rect class="seqBar" x="' + x0.toFixed(1) + '" y="' + (y - 7) + '" width="' + w.toFixed(1) + '" height="6.5" rx="3.2" fill="' + t.accent + '"/>';
      if (!mini) {
        for (var d = 0; d < 3; d++) {
          out += '<circle cx="' + (x0 + w - 9 + d * 3.4).toFixed(1) + '" cy="' + (y - 3.8) + '" r="1.3" fill="' + t.accent + '" opacity=".85"/>';
        }
      }
    });
  });

  out += '<line class="playhead" x1="' + X + '" y1="' + Y + '" x2="' + X + '" y2="' + (Y + H) + '" stroke="#FFF3D2" stroke-width="1.4" opacity=".7"/>';
  return out;
}

function subsMarkup(t) {
  if (t.subs === 'quad') {
    return spk(404, 338, 11, t.accent, true) + spk(432, 338, 11, t.accent, true) +
           spk(488, 338, 11, t.accent, true) + spk(516, 338, 11, t.accent, true);
  }
  if (t.subs === 'solo') {
    return spk(460, 338, 17, t.accent, true) + spk(414, 338, 9, t.accent, false) + spk(506, 338, 9, t.accent, false);
  }
  return spk(424, 338, 15, t.accent, true) + spk(496, 338, 15, t.accent, true);
}

function doorMarkup(t) {
  var card = '<rect x="30" y="262" width="142" height="168" rx="16" fill="' + t.paint + '" stroke="' + INK + '" stroke-width="3.5"/>' +
    '<rect x="42" y="274" width="118" height="144" rx="11" fill="#2F2E2A" stroke="' + INK + '" stroke-width="2.5"/>';
  card += spk(80, 308, 22, t.accent, false);
  card += spk(130, 308, 22, t.accent, false);
  card += spk(80, 358, 11, t.accent, false);
  card += spk(130, 358, 11, t.accent, false);
  card += '<rect x="68" y="390" width="50" height="9" rx="4.5" fill="' + t.lid + '" stroke="' + INK + '" stroke-width="2"/>';
  card += '<line x1="164" y1="276" x2="164" y2="416" stroke="' + INK + '" stroke-width="2.4" opacity=".35"/>';
  var one = '<g transform="rotate(-9 172 350)"><g class="doorL" data-base="-9">' + card + '</g></g>';
  return one + '<g transform="matrix(-1 0 0 1 920 0)">' + one + '</g>';
}

function wheelMarkup(cx, t) {
  return '<g>' +
    '<ellipse cx="' + cx + '" cy="462" rx="54" ry="33" fill="#2A2A26" stroke="' + INK + '" stroke-width="3.5"/>' +
    '<g class="rim" data-cx="' + cx + '" data-cy="462">' +
      '<ellipse cx="' + cx + '" cy="462" rx="33" ry="20" fill="#E7E2D6" stroke="' + INK + '" stroke-width="3"/>' +
      '<g stroke="#938C7C" stroke-width="6" stroke-linecap="round">' +
        '<line x1="' + cx + '" y1="462" x2="' + cx + '" y2="444"/>' +
        '<line x1="' + cx + '" y1="462" x2="' + (cx + 17) + '" y2="468"/>' +
        '<line x1="' + cx + '" y1="462" x2="' + (cx + 11) + '" y2="479"/>' +
        '<line x1="' + cx + '" y1="462" x2="' + (cx - 11) + '" y2="479"/>' +
        '<line x1="' + cx + '" y1="462" x2="' + (cx - 17) + '" y2="468"/>' +
      '</g>' +
      '<circle cx="' + cx + '" cy="462" r="8" fill="' + INK + '"/>' +
    '</g>' +
  '</g>';
}

function tailLights(t) {
  var c = t.tail;
  function unit(x) {
    var s = '';
    if (t.tailType === 'round') {
      s += '<circle class="tl" cx="' + (x + 38) + '" cy="320" r="26" fill="' + c + '" stroke="' + INK + '" stroke-width="3"/>';
      s += '<circle class="tl" cx="' + (x + 38) + '" cy="372" r="26" fill="' + c + '" stroke="' + INK + '" stroke-width="3"/>';
      s += '<circle cx="' + (x + 38) + '" cy="320" r="11" fill="none" stroke="#F4EFE3" stroke-width="3" opacity=".5"/>';
      s += '<circle cx="' + (x + 38) + '" cy="372" r="11" fill="none" stroke="#F4EFE3" stroke-width="3" opacity=".5"/>';
    } else if (t.tailType === 'split') {
      s += '<rect class="tl" x="' + x + '" y="298" width="76" height="42" rx="9" fill="' + c + '" stroke="' + INK + '" stroke-width="3"/>';
      s += '<rect class="tl" x="' + x + '" y="352" width="76" height="42" rx="9" fill="' + c + '" stroke="' + INK + '" stroke-width="3"/>';
    } else {
      s += '<rect class="tl" x="' + x + '" y="298" width="76" height="96" rx="12" fill="' + c + '" stroke="' + INK + '" stroke-width="3"/>';
      s += '<line x1="' + (x + 6) + '" y1="330" x2="' + (x + 70) + '" y2="330" stroke="' + INK + '" stroke-width="2" opacity=".3"/>';
      s += '<line x1="' + (x + 6) + '" y1="362" x2="' + (x + 70) + '" y2="362" stroke="' + INK + '" stroke-width="2" opacity=".3"/>';
    }
    return s;
  }
  return unit(172) + unit(672);
}

function carSVG(t, opts) {
  var mini = !!(opts && opts.mini);
  var seq = (opts && opts.seq) || LINE;

  var body =
    'M168 470 Q168 400 186 372 Q176 350 176 300 Q178 224 224 216 L696 216 Q742 224 744 300 ' +
    'Q744 350 734 372 Q752 400 752 470 Q752 490 720 490 L200 490 Q168 490 168 470 Z';

  var deck = '';
  if (!mini) {
    deck += '<rect x="300" y="88" width="320" height="102" rx="9" fill="#FBF6EA" stroke="' + INK + '" stroke-width="2.4"/>';
    [[308, 96], [612, 96], [308, 182], [612, 182]].forEach(function (p) {
      deck += '<circle cx="' + p[0] + '" cy="' + p[1] + '" r="2.4" fill="' + INK + '" opacity=".3"/>';
    });
    deck += '<text x="312" y="104" font-size="6.5" letter-spacing="2.2" fill="' + INK + '" opacity=".45" font-family="Bahnschrift, sans-serif">OX8 \u00b7 TRUNK DECK</text>';
    deck += knobSVG(346, 138, 22, 'rolls', t.drums.rolls, t.accent);
    deck += knobSVG(416, 138, 22, 'slide', t.drums.slide, t.accent);
    deck += knobSVG(486, 138, 22, 'drive', t.drums.drive, t.accent);
    deck += knobSVG(556, 138, 22, 'density', t.drums.density, t.accent);
  }

  var newLine = mini ? '' :
    '<g class="hexBtn">' +
      '<polygon points="' + [0, 1, 2, 3, 4, 5].map(function (i) {
        var a = (i * 60 - 90) * Math.PI / 180;
        return (460 + 30 * Math.cos(a)).toFixed(1) + ',' + (392 + 30 * Math.sin(a)).toFixed(1);
      }).join(' ') + '" fill="' + t.accent + '" stroke="' + INK + '" stroke-width="3"/>' +
      '<text x="460" y="389" text-anchor="middle" font-size="7.5" letter-spacing=".8" fill="' + INK + '" font-family="Bahnschrift, sans-serif" font-weight="600">NEW LINE</text>' +
      '<text x="460" y="398" text-anchor="middle" font-size="5.5" letter-spacing=".6" fill="' + INK + '" opacity=".65" font-family="Bahnschrift, sans-serif">GENERATE</text>' +
    '</g>' +
    '<circle class="led" cx="512" cy="376" r="3.4" fill="' + t.accent + '" stroke="' + INK + '" stroke-width="1.4"/>';

  return '<svg viewBox="0 0 920 540" preserveAspectRatio="xMidYMid meet" xmlns="http://www.w3.org/2000/svg">' +
    '<ellipse class="glow" cx="460" cy="500" rx="250" ry="20" fill="' + t.accent + '" opacity=".12"/>' +
    '<ellipse class="shadow" cx="460" cy="496" rx="216" ry="15" fill="' + INK + '" opacity=".16"/>' +

    '<g class="carRoot">' +
      wheelMarkup(158, t) + wheelMarkup(762, t) +
      (mini ? '' : doorMarkup(t)) +

      '<path d="' + body + '" fill="' + t.paint + '" stroke="' + INK + '" stroke-width="3.5" stroke-linejoin="round"/>' +
      /* bumper */
      '<rect x="168" y="428" width="584" height="46" rx="14" fill="' + t.shade + '" stroke="' + INK + '" stroke-width="3.5"/>' +
      '<line x1="196" y1="440" x2="724" y2="440" stroke="' + INK + '" stroke-width="2" opacity=".2"/>' +

      /* mirrors */
      '<rect x="140" y="226" width="32" height="13" rx="6" fill="' + t.shade + '" stroke="' + INK + '" stroke-width="2.6" transform="rotate(-12 172 232)"/>' +
      '<g transform="matrix(-1 0 0 1 920 0)"><rect x="140" y="226" width="32" height="13" rx="6" fill="' + t.shade + '" stroke="' + INK + '" stroke-width="2.6" transform="rotate(-12 172 232)"/></g>' +

      /* roof */
      '<rect x="300" y="40" width="320" height="38" rx="15" fill="' + t.shade + '" stroke="' + INK + '" stroke-width="3.5"/>' +
      '<line x1="318" y1="58" x2="602" y2="58" stroke="' + INK + '" stroke-width="2" opacity=".18"/>' +

      /* trunk cavity */
      '<rect x="268" y="218" width="384" height="142" rx="12" fill="' + t.deck + '" stroke="' + INK + '" stroke-width="3.5"/>' +
      seqMarkup(t, seq, mini) + subsMarkup(t) +

      tailLights(t) + newLine +

      /* plate on the bumper */
      '<g class="plateG">' +
        '<rect x="384" y="434" width="152" height="34" rx="5" fill="#FBF6EA" stroke="' + INK + '" stroke-width="2.6"/>' +
        '<text class="plateMain" x="460" y="450" text-anchor="middle" font-size="12.5" fill="' + INK + '" font-family="Bahnschrift, sans-serif" font-weight="600">' + t.plate + '</text>' +
        '<text x="460" y="462" text-anchor="middle" font-size="5.6" letter-spacing="1.8" fill="' + INK + '" opacity=".55" font-family="Bahnschrift, sans-serif">' + t.city + '</text>' +
      '</g>' +

      /* exhaust */
      '<ellipse cx="330" cy="478" rx="12" ry="9" fill="#3A3A35" stroke="' + INK + '" stroke-width="2.8"/>' +
      '<ellipse cx="590" cy="478" rx="12" ry="9" fill="#3A3A35" stroke="' + INK + '" stroke-width="2.8"/>' +

      /* lid + deck */
      '<g class="lid" transform="rotate(0 460 216)">' +
        '<path d="M252 216 L270 84 Q274 70 294 70 L626 70 Q646 70 650 84 L668 216 Z" fill="' + t.lid + '" stroke="' + INK + '" stroke-width="3.5" stroke-linejoin="round"/>' +
        deck +
        '<rect x="432" y="196" width="56" height="12" rx="6" fill="' + t.shade + '" stroke="' + INK + '" stroke-width="2.4"/>' +
      '</g>' +
    '</g>' +
  '</svg>';
}
