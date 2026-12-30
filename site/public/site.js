// The television: a drawing of a call that does what MoleCam does. It never touches the visitor's camera.
(() => {
  const $ = id => document.getElementById(id);
  const canvas = $('call'), g = canvas.getContext('2d'), W = 1280, H = 720;
  const calm = matchMedia('(prefers-reduced-motion: reduce)');
  const names = ['room', 'room-blur', 'person', 'blink', 'hand-temple', 'hand-pinch', 'hand-thumb', 'hand-heart', 'hand-clap', 'mole'];
  const pic = {}, says = text => { $('caption').textContent = text; };
  const buttons = [...document.querySelectorAll('[data-do]')];
  const left = () => document.querySelector('[name=leave]:checked').value;
  const LEFT = { mole: 'They see the mole. They can still hear you.', room: 'They see an empty room. They can still hear you.', black: 'They see black. They can still hear you.' };
  const clamp = (v, a = 0, b = 1) => Math.min(b, Math.max(a, v));
  const smooth = (a, b, v) => { v = clamp((v - a) / (b - a)); return v * v * (3 - 2 * v); };
  const chance = (a, b) => { const v = Math.sin(a * 127.1 + b * 311.7) * 43758.5453; return v - Math.floor(v); };

  // act: what the hands are doing. gone: 0 here, 1 vanished. bits: confetti, hearts and clapping hands in the air.
  let act = null, gone = 0, leaving = 0, turn = 0, kind = 'mole', zoom = 1, zoomTo = 1, bits = [], ticking = false, last = 0, seen = true, blinkAt = 3;
  const layer = document.createElement('canvas'); layer.width = W; layer.height = H;
  const p = layer.getContext('2d');

  // Where each elbow ends up, and how far the forearm turns about it to get there. art/draw.mjs has the same elbows. With both, the other arm is its mirror image.
  const SHOULDER = [415, 620], ARMS = {
    temple: { elbow: [206, 640], turn: 2.6 }, thumb: { elbow: [296, 660], turn: 1.95 },
    pinch: { elbow: [290, 760], turn: 1.9, both: true }, heart: { elbow: [380, 790], turn: 1.5, both: true }, clap: { elbow: [376, 776], turn: 1.5, both: true },
  };
  // What the forearm does once it is up: the pinch opens or closes, and clapping hands part, his right one further.
  function sway(name, a, other, up) {
    if (name === 'pinch') { const s = smooth(.45, 1.35, a); return zoomTo > 1 ? .2 - .55 * s : -.35 + .55 * s; }
    if (name === 'clap' && !calm.matches) return (other ? -.17 : -.36) * Math.abs(Math.cos(Math.max(0, a - .4) * 9.5));  // three claps a second
    if (name === 'heart') return -2.2 * (1 - up);  // kept apart until they are up
    return 0;
  }
  function person(t) {
    const arm = act && ARMS[act.name], a = act ? t - act.at : 0, up = !act ? 0 : calm.matches ? 1 : smooth(0, .55, a) * (1 - smooth(act.lasts - .55, act.lasts, a));
    const each = draw => { if (arm?.both) { p.save(); p.translate(W, 0); p.scale(-1, 1); draw(true); p.restore(); } if (arm) draw(false); };
    p.setTransform(1, 0, 0, 1, 0, 0); p.globalCompositeOperation = 'source-over'; p.clearRect(0, 0, W, H);
    let elbow;
    if (arm) {  // from hanging at his side, the upper arm swings out from the shoulder, behind him
      const [x, y] = SHOULDER, dx = arm.elbow[0] - x, dy = arm.elbow[1] - y, long = Math.hypot(dx, dy), b = Math.PI / 2 + (Math.atan2(dy, dx) - Math.PI / 2) * up;
      elbow = [x + Math.cos(b) * long, y + Math.sin(b) * long + 60 * (1 - up)];
      each(other => { p.strokeStyle = other ? '#d9694f' : '#ce6048'; p.lineWidth = 118; p.lineCap = 'round'; p.beginPath(); p.moveTo(x, y); p.lineTo(...elbow); p.stroke(); });
    }
    p.drawImage(t > blinkAt && t < blinkAt + .13 ? pic.blink : pic.person, 0, 0);
    if (t > blinkAt + .13) blinkAt = t + 2.5 + 3 * Math.random();
    // and the forearm folds up about the elbow, in front
    each(other => { p.save(); p.translate(...elbow); p.rotate(arm.turn * (1 - up) + sway(act.name, a, other, up) * up); p.translate(-arm.elbow[0], -arm.elbow[1]); p.drawImage(pic['hand-' + act.name], 0, 0); p.restore(); });
  }
  function tint(colour, much) { if (much <= 0) return; p.globalCompositeOperation = 'source-atop'; p.globalAlpha = much; p.fillStyle = colour; p.fillRect(0, 0, W, H); p.globalAlpha = 1; p.globalCompositeOperation = 'source-over'; }

  // The zap: waves, torn strips, electric blue, then a beam that closes. The room goes dark with them.
  function zap(k, t) {
    const wave = smooth(0, .35, k), thin = 1 - .985 * smooth(.45, .82, k), heat = smooth(.35, .8, k), shrink = smooth(.82, .97, k), beat = Math.floor(t * 12);
    g.fillStyle = `rgba(0,0,0,${smooth(.8, 1, k)})`; g.fillRect(0, 0, W, H);
    tint('#7fd4ff', Math.min(1, .3 * wave + .7 * heat));
    g.save(); g.shadowColor = '#5cc4ff'; g.shadowBlur = 0;
    const top = 110 + 300 * shrink, low = H - 300 * shrink, step = 8;
    for (let y = Math.floor(top / step) * step; y < low; y += step) {
      let s = 58 * wave * (.6 * Math.sin(y / H * 38 + t * 21) + .4 * Math.sin(y / H * 15 - t * 13));
      const band = Math.floor(y * 26 / H);
      if (chance(band, beat) > 1 - .3 * wave) s += (chance(band + 97, beat) - .5) * 200 * wave;
      s *= .15 + .85 * thin;
      if (chance(y, beat) < .5 * smooth(.5, .95, k)) continue;
      const w = W * thin;
      g.globalAlpha = 1; g.drawImage(layer, 0, y, W, step, (W - w) / 2 + s, y, w, step);
      if (wave > 0) { g.globalCompositeOperation = 'lighter'; g.globalAlpha = .28 * wave; g.drawImage(layer, 0, y, W, step, (W - w) / 2 + s + 14 * wave, y, w, step); g.globalCompositeOperation = 'source-over'; }
    }
    g.globalAlpha = 1; g.globalCompositeOperation = 'lighter';
    if (heat > 0) { const r = 40 + 170 * heat, b = g.createRadialGradient(W / 2, 410, 0, W / 2, 410, r * 2); b.addColorStop(0, `rgba(120,210,255,${.5 * heat * (1 - shrink)})`); b.addColorStop(1, 'rgba(60,140,255,0)'); g.fillStyle = b; g.fillRect(0, 0, W, H); }
    g.restore();
  }
  // The gentler one: they fizzle, swell a little and pop, and the room stays.
  function fizzle(k, t) {
    const fizz = smooth(0, .74, k), pop = clamp((k - .74) / .12), after = clamp((k - .81) / .19), size = Math.max(0, 1 + .05 * smooth(.64, .74, k) - 1.05 * pop ** 3), beat = Math.floor(t * 14);
    p.globalCompositeOperation = 'destination-out';
    for (let i = 0; i < 900 * fizz; i++) p.fillRect(Math.floor(chance(i, beat) * 160) * 8, Math.floor(chance(i + 5000, beat) * 90) * 8, 12, 12);
    p.globalCompositeOperation = 'source-over'; tint('#d5f0ff', .4 * fizz);
    if (size > 0) g.drawImage(layer, W / 2 - W * size / 2, 420 - 420 * size, W * size, H * size);
    if (pop > 0 && after < 1) {
      g.save(); g.globalAlpha = 1 - after; g.strokeStyle = '#eafaff'; g.lineWidth = 12 * (1 - after); g.beginPath(); g.arc(W / 2, 420, 60 + 380 * Math.sqrt(after), 0, 7); g.stroke(); g.fillStyle = '#eafaff';
      for (let i = 0; i < 46; i++) { const a = chance(i, 1) * 6.283, r = (90 + 420 * chance(i, 2)) * Math.sqrt(after); g.beginPath(); g.arc(W / 2 + Math.cos(a) * r, 420 + Math.sin(a) * r, 2 + 5 * chance(i, 3) * (1 - after), 0, 7); g.fill(); }
      g.restore();
    }
  }
  function away() { if (kind === 'mole') g.drawImage(pic.mole, 0, 0, W, H); else if (kind === 'black') { g.fillStyle = '#000'; g.fillRect(0, 0, W, H); } }

  // The app's own clapping hands (Clappers in motion/motion.cpp), from wide apart (0) to touching (1).
  const HAND = [[.02, .42, .04, .1, .235], [-.13, .02, -.17, -.44, .078], [.01, 0, .02, -.56, .082], [.14, .02, .2, -.5, .078], [.22, .1, .35, -.32, .07], [-.12, .34, -.33, .04, .08]];
  function clappers(shut) {
    g.lineCap = 'round';
    const lines = (all, more, colour) => { g.strokeStyle = colour; for (const [a, b, c, d, w] of all) { g.lineWidth = 2 * (w + more); g.beginPath(); g.moveTo(a, b); g.lineTo(c, d); g.stroke(); } };
    for (const [side, low, colour] of [[-1, .67, '#f6b22c'], [1, .72, '#ffcd42']]) {
      g.save(); g.scale(side, 1); g.translate(.42 - .26 * shut, low); g.rotate(.42 - .32 * shut); g.translate(-.02, -.62);
      lines(HAND, .038, '#965412'); lines(HAND, 0, colour); g.restore();
    }
    if (shut > .75) lines([[0, -.8, 0, -.98, .032], [-.36, -.74, -.47, -.9, .032], [.36, -.74, .47, -.9, .032]], 0, '#ffec96');
  }

  function draw(t, dt) {
    if (leaving) {
      gone = clamp(gone + leaving * dt / (leaving > 0 ? 1.1 : .8));
      if (gone === 1 && leaving > 0) { leaving = 0; says(LEFT[kind]); }
      if (gone === 0 && leaving < 0) { leaving = 0; says('And you’re back.'); }
    }
    if (act?.name === 'pinch') zoom = act.from + (zoomTo - act.from) * smooth(.45, 1.35, t - act.at);
    g.setTransform(1, 0, 0, 1, 0, 0); g.globalAlpha = 1;
    if (gone === 1 && !leaving && kind !== 'room') away();
    else {
      const y = 300; g.setTransform(zoom, 0, 0, zoom, W / 2 * (1 - zoom), y * (1 - zoom));
      g.drawImage($('blur').checked ? pic['room-blur'] : pic.room, 0, 0);
      if (gone < 1) { person(t); if (gone === 0) g.drawImage(layer, 0, 0); else if (kind === 'room') fizzle(gone, t); else zap(gone, t); }
      g.setTransform(1, 0, 0, 1, 0, 0);
    }
    for (const b of bits) {
      if (b.age < 0) { b.age += dt; continue; }  // not yet
      b.x += b.vx * dt; b.y += b.vy * dt; b.vy += b.fall * dt; b.vx *= 1 - .6 * dt; b.r += b.spin * dt; b.age += dt;
      g.save(); g.translate(b.x + Math.sin(b.age * 3 + b.r) * 12, b.y); g.fillStyle = b.c; g.globalAlpha = clamp((b.life - b.age) * 2);
      if (b.clap) { g.rotate(Math.sin(b.r) * .3); g.scale(b.s, b.s); clappers(1 - Math.abs(Math.cos(b.age * 10 + b.r))); }
      else if (b.heart) { const s = b.s; g.rotate(Math.sin(b.age * 2 + b.spin) * .25); g.beginPath(); g.moveTo(0, s * .9); g.bezierCurveTo(-s * 1.5, -s * .1, -s * .75, -s * 1.1, 0, -s * .35); g.bezierCurveTo(s * .75, -s * 1.1, s * 1.5, -s * .1, 0, s * .9); g.fill(); }
      else { g.rotate(b.r); g.scale(1, Math.cos(b.r * 1.7)); g.fillRect(-b.s / 2, -b.s / 4, b.s, b.s / 2); }
      g.restore();
    }
    bits = bits.filter(b => b.age < b.life && b.y < H + 60);
    if (act && !act.fired && t - act.at > act.fires) { act.fired = true; act.then?.(); }
    if (act && t - act.at > act.lasts) act = null;
  }

  const COLOURS = ['#f5bd57', '#e2574c', '#4fb3a5', '#5b7be0', '#f1ead2', '#c86bb0'];
  const confetti = () => { for (let i = 0; i < 170; i++) { const side = i % 2; bits.push({ x: side ? W + 10 : -10, y: 470, vx: (side ? -1 : 1) * (250 + 850 * Math.random()), vy: -350 - 650 * Math.random(), fall: 820, r: 6 * Math.random(), spin: 8 * Math.random() - 4, s: 14 + 16 * Math.random(), c: COLOURS[i % 6], life: 3.6, age: 0 }); } };
  const hearts = () => { for (let i = 0; i < 34; i++) bits.push({ heart: true, x: 180 + 920 * Math.random(), y: H + 30 + 0 * i, vx: 0, vy: -170 - 330 * Math.random(), fall: 20, r: 6 * Math.random(), spin: 3 * Math.random(), s: 16 + 32 * Math.random(), c: ['#e2574c', '#f08a9b', '#f5bd57'][i % 3], life: 2 + 1.6 * Math.random(), age: 0 }); };
  const applause = () => { for (let i = 0; i < 26; i++) { const a = -2.7 + 2.26 * Math.random(), v = 260 + 620 * Math.random(); bits.push({ clap: true, x: W / 2, y: 470, vx: Math.cos(a) * v, vy: Math.sin(a) * v * .75, fall: 130, r: 6 * Math.random(), spin: 0, s: 34 + 34 * Math.random(), life: 1.6 + 1.1 * Math.random(), age: -.9 * Math.random() }); } };

  function vanish(away) {
    if (away) kind = left();
    if (calm.matches) { gone = away ? 1 : 0; leaving = 0; says(away ? LEFT[kind] : 'And you’re back.'); }
    else { leaving = away ? 1 : -1; says(away ? 'Going…' : 'Coming back…'); }
    pressed();
  }
  const away_ = () => gone === 1 || leaving > 0;
  function pressed() {
    for (const b of buttons) if (b.dataset.do === 'temple') { b.setAttribute('aria-pressed', String(away_())); b.querySelector('strong').textContent = away_() ? 'Come back' : 'Vanish'; }
    const z = buttons.find(b => b.dataset.do === 'pinch'); z.setAttribute('aria-pressed', String(zoomTo > 1)); z.querySelector('strong').textContent = zoomTo > 1 ? 'Zoom out' : 'Zoom';
  }
  function perform(name) {
    turn++;
    if (name === 'temple') { if (away_()) { act = null; vanish(false); } else if (calm.matches) vanish(true); else if (act?.name !== 'temple') { if (leaving < 0) { leaving = 0; gone = 0; } act = { name, at: now(), fires: .9, lasts: 3, then: () => vanish(true) }; says('Two fingers to the temple…'); } return start(); }
    if (away_()) { act = null; leaving = 0; gone = 0; }
    if (name === 'pinch') { zoomTo = zoomTo > 1 ? 1 : 1.9; act = { name, at: now(), fires: .45, lasts: 1.8, from: zoom }; says(zoomTo > 1 ? 'Closer.' : 'And back out again.'); }
    if (name === 'thumb') { act = { name, at: now(), fires: 1, lasts: 2.6, then: calm.matches ? null : confetti }; says('Well done, everyone.'); }
    if (name === 'clap') { act = { name, at: now(), fires: 1.1, lasts: 2.8, then: calm.matches ? null : applause }; says('A standing ovation, sitting down.'); }
    if (name === 'heart') { act = { name, at: now(), fires: .8, lasts: 2.6, then: calm.matches ? null : hearts }; says('With love, from the 3 o’clock meeting.'); }
    pressed(); start();
  }

  const now = () => performance.now() / 1000;
  function tick() {
    const t = now(); draw(t, Math.min(.05, t - last)); last = t;
    if (seen && !document.hidden) requestAnimationFrame(tick); else ticking = false;
  }
  function start() { if (!ticking && pic.person) { ticking = true; last = now(); requestAnimationFrame(tick); } }

  Promise.all(names.map(n => new Promise((ok, no) => { const i = pic[n] = new Image(); i.onload = ok; i.onerror = no; i.src = `/img/${n}.webp`; }))).then(() => {
    $('panel').hidden = false; pressed(); start();
    new IntersectionObserver(([e]) => { seen = e.isIntersecting; start(); }).observe(canvas);
    document.addEventListener('visibilitychange', start);
    // Show the trick once, unless the visitor is already trying things or prefers less movement
    if (!calm.matches) setTimeout(() => { if (turn === 0 && seen) { perform('temple'); const mine = turn; setTimeout(() => { if (turn === mine && away_()) perform('temple'); }, 5200); } }, 1600);
  }).catch(() => says('The demonstration could not load.'));

  for (const b of buttons) b.addEventListener('click', () => {
    perform(b.dataset.do);
    const r = canvas.getBoundingClientRect();
    if (r.top < 0 || r.bottom > innerHeight) canvas.scrollIntoView({ block: 'center', behavior: calm.matches ? 'auto' : 'smooth' });
  });
  $('panel').addEventListener('submit', e => e.preventDefault());
  $('panel').addEventListener('change', e => { turn++; if (e.target.name === 'leave' && gone === 1) { kind = left(); says(LEFT[kind]); } });

  // Copy the check

  // Say so if this clearly isn't a computer it runs on. Only some browsers tell; the rest see nothing.
  navigator.userAgentData?.getHighEntropyValues?.(['architecture']).then(d => { if (d.platform !== 'Windows') $('wrong-pc').hidden = false; }).catch(() => {});
})();
