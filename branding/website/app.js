/* Simulated waterfall with the same colour scale and channel formula as the firmware (main/web/index.html) */
(() => {
const LO = 2390, HI = 2490, N = 400;
const STOPS = [[0,0,0],[0,0,160],[0,200,220],[255,230,0],[230,20,0]];
const colour = v => {
  const x = Math.min(3.999, Math.max(0, v) * 4), k = x | 0, f = x - k;
  return STOPS[k].map((c, j) => c + (STOPS[k + 1][j] - c) * f);
};
const calm = matchMedia('(prefers-reduced-motion: reduce)');
const css = (el, n) => getComputedStyle(el).getPropertyValue(n).trim();
const rnd = Math.random;

function source(kinds) {
  const nets = [{c: 2412, p: .45, a: .5, on: 0}, {c: 2437, p: .8, a: .78, on: 0}, {c: 2462, p: .35, a: .42, on: 0}];
  let t = 0, oven = kinds.length === 1 ? 1 : 0;
  return () => {
    t++;
    const row = new Float32Array(N), add = (mhz, a) => {
      const i = Math.round((mhz - LO) / (HI - LO) * (N - 1));
      if (i >= 0 && i < N) row[i] = Math.max(row[i], a);
    };
    for (let i = 0; i < N; i++) row[i] = .1 + rnd() * .1;
    if (kinds.includes('wifi')) for (const n of nets) {
      if (rnd() < .3) n.on = rnd() < n.p;
      if (n.on) for (let m = -10; m <= 10; m += .2) add(n.c + m, n.a * (Math.abs(m) > 8.6 ? .6 : 1) * (.82 + rnd() * .3));
    }
    if (kinds.includes('bt')) {
      for (const m of [2402, 2426, 2480]) if (rnd() < .22) for (let d = -.8; d <= .8; d += .2) add(m + d, .72);
      if (rnd() < .75) { const m = 2402 + Math.floor(rnd() * 79); for (let d = -.6; d <= .6; d += .2) add(m + d, .62); }
    }
    if (kinds.includes('oven')) {
      if (kinds.length > 1 && t % 260 === 0) oven = oven ? 0 : 1;
      if (oven && t % 6 < 3) { const c = 2454 + Math.sin(t / 23) * 5; for (let m = -9; m <= 9; m += .2) add(c + m, (.95 - Math.abs(m) / 14) * (.7 + rnd() * .35)); }
    }
    return row;
  };
}
function waterfall(cv, rows) {
  cv.width = N; cv.height = rows;
  const g = cv.getContext('2d'), line = g.createImageData(N, 1);
  return (row, from = LO, to = HI) => {
    g.drawImage(cv, 0, 1);
    for (let i = 0; i < N; i++) {
      const m = LO + i / (N - 1) * (HI - LO), c = m < from || m > to ? [0,0,0] : colour(row[i]);
      line.data.set([c[0], c[1], c[2], 255], i * 4);
    }
    g.putImageData(line, 0, 0);
  };
}
function trace(cv) {
  const g = cv.getContext('2d'), avg = new Float32Array(N);
  return (row, from, to) => {
    for (let i = 0; i < N; i++) avg[i] += ((row ? row[i] : avg[i]) - avg[i]) * .22;
    const d = Math.min(2, devicePixelRatio || 1), w = cv.clientWidth, h = cv.clientHeight;
    if (cv.width !== Math.round(w * d)) { cv.width = Math.round(w * d); cv.height = Math.round(h * d); }
    g.setTransform(d, 0, 0, d, 0, 0); g.clearRect(0, 0, w, h);
    g.beginPath(); let on = false;
    for (let i = 0; i < N; i++) {
      const m = LO + i / (N - 1) * (HI - LO);
      if (m < from || m > to) continue;
      const x = i / (N - 1) * w, y = h - 6 - Math.min(1, avg[i]) * (h - 14);
      on ? g.lineTo(x, y) : g.moveTo(x, y); on = true;
    }
    g.strokeStyle = css(cv, '--ink'); g.lineWidth = 2.5; g.lineJoin = 'round'; g.stroke();
  };
}
function dial(svg) {
  const draw = () => {
    const w = svg.clientWidth, x = m => (m - LO) / (HI - LO) * w, step = w < 700 ? 20 : 10; let s = '';
    for (let m = LO; m <= HI; m++) {
      const big = m % 10 === 0, mid = m % 5 === 0;
      if (w < 700 && !mid) continue;
      s += `<line x1="${x(m)}" x2="${x(m)}" y1="0" y2="${big ? 18 : mid ? 12 : 7}"/>`;
      if (big && m % step === 0 && m > LO && m < HI) s += `<text x="${x(m)}" y="37">${m}</text>`;
    }
    svg.innerHTML = s;
  };
  draw(); addEventListener('resize', draw);
}
function tuner(el, onTune) {
  const fallCv = el.querySelector('.fall'), tr = trace(el.querySelector('.trace')), fall = waterfall(fallCv, 100);
  const next = source(['wifi', 'bt', 'oven']), needle = el.querySelector('.needle');
  dial(el.querySelector('.dial'));
  let mhz = 2437, hop = false, from = 2397, to = 2477;
  const set = m => {
    mhz = Math.max(2400, Math.min(2483, Math.round(m)));
    needle.style.left = (mhz - LO) / (HI - LO) * 100 + '%';
    const ch = Math.max(1, Math.min(13, Math.round((mhz - 2407) / 5)));
    el.setAttribute('aria-valuenow', mhz); el.setAttribute('aria-valuetext', mhz + ' MHz');
    onTune && onTune(mhz, ch);
  };
  const at = e => { const r = el.getBoundingClientRect(); set(LO + (e.clientX - r.left) / r.width * (HI - LO)); };
  let drag = false;
  el.addEventListener('pointerdown', e => { drag = true; el.setPointerCapture(e.pointerId); at(e); });
  el.addEventListener('pointermove', e => drag && at(e));
  for (const n of ['pointerup', 'pointercancel']) el.addEventListener(n, () => drag = false);
  el.addEventListener('keydown', e => {
    const k = {ArrowLeft: -1, ArrowDown: -1, ArrowRight: 1, ArrowUp: 1, PageDown: -10, PageUp: 10}[e.key];
    if (k) { set(mhz + k); e.preventDefault(); }
    else if (e.key === 'Home') { set(2400); e.preventDefault(); }
    else if (e.key === 'End') { set(2483); e.preventDefault(); }
  });
  const step = () => { const r = next(); fall(r, from, to); tr(r, from, to); };
  const fill = () => { for (let i = 0; i < 100; i++) step(); };
  fill(); set(mhz);
  addEventListener('resize', () => tr(null, from, to));
  let last = 0, timer = 0;
  const loop = t => { if (t - last > 90) { last = t; step(); } timer = requestAnimationFrame(loop); };
  const run = () => { cancelAnimationFrame(timer); if (!calm.matches) timer = requestAnimationFrame(loop); };
  run(); calm.addEventListener('change', run);
  return {mode(h) { hop = h; from = hop ? LO : 2397; to = hop ? HI : 2477; if (calm.matches) fill(); }, refresh: () => set(mhz)};
}
function still(cv) { const f = waterfall(cv, 66), n = source([cv.dataset.signal]); for (let i = 0; i < 66; i++) f(n()); }
window.EspSdrTuner = {tuner, still, dial};
})();
