// Draws every picture the site uses and saves it in public/img. Run: node art/draw.mjs (needs playwright and sharp).
import { chromium } from 'playwright';
import sharp from 'sharp';
import { mkdirSync } from 'node:fs';
const out = new URL('../public/img/', import.meta.url).pathname;
mkdirSync(out, { recursive: true });
let seed = 7;
const rnd = (a = 0, b = 1) => { seed = (seed * 16807) % 2147483647; return a + (b - a) * (seed / 2147483647); };
const pick = a => a[Math.floor(rnd(0, a.length))];

const SKIN = '#c98d6b', FOLD = '#a66c4e', KNIT = '#d9694f', KNIT2 = '#b9503b', HAIR = '#2a1d24';
// A finger: circles along a smooth curve through its joints [x, y, radius], with a thin darker edge.
const finger = (...j) => {
  const at = [], q = [j[0], ...j, j[j.length - 1]];
  for (let i = 1; i < q.length - 2; i++) for (let n = 0; n <= 16; n++) { const t = n / 16; at.push([0, 1, 2].map(k => (.5 * (2 * q[i][k] + (q[i + 1][k] - q[i - 1][k]) * t + (2 * q[i - 1][k] - 5 * q[i][k] + 4 * q[i + 1][k] - q[i + 2][k]) * t * t + (3 * q[i][k] - q[i - 1][k] - 3 * q[i + 1][k] + q[i + 2][k]) * t ** 3)).toFixed(2))); }
  const row = (c, more) => at.map(([x, y, r]) => `<circle cx="${x}" cy="${y}" r="${+r + more}" fill="${c}"/>`).join('');
  return row(FOLD, 2) + row(SKIN, 0);
};
const crease = d => `<path d="${d}" fill="none" stroke="${FOLD}" stroke-width="3.5" stroke-linecap="round"/>`;
// A forearm from off the picture to the wrist, ending in a cuff.
const sleeve = (x1, y1, x2, y2) => { const l = Math.hypot(x2 - x1, y2 - y1), a = Math.atan2(y2 - y1, x2 - x1) * 180 / Math.PI + 90;
  return `<g transform="translate(${x2},${y2}) rotate(${a})"><path d="M-37,-4 L37,-4 L58,${l} L-58,${l} Z" fill="${KNIT}" stroke="${KNIT2}" stroke-width="3"/><rect x="-41" y="-12" width="82" height="32" rx="11" fill="${KNIT2}"/></g>`; };
// The palm, from the wrist at 0,0 up to the knuckles
const palm = `<path d="M-25,34 C-26,2 -50,-24 -51,-62 C-52,-92 -48,-112 -28,-118 L30,-120 C46,-116 50,-96 50,-66 C50,-30 27,-4 26,34 Z" fill="${SKIN}"/>`;
const mirror = s => `<g transform="translate(1280,0) scale(-1,1)">${s}</g>`;

const body = `
  <path d="M330,730 C340,590 395,520 545,492 L735,492 C885,520 940,590 950,730 Z" fill="${KNIT}"/>
  <path d="M330,730 C340,590 395,520 545,492 L580,520 C470,560 440,620 432,730 Z" fill="${KNIT2}" opacity=".35"/>
  <path d="M578,420 L578,500 C600,545 680,545 702,500 L702,420 Z" fill="${FOLD}"/>
  <path d="M552,490 C580,560 700,560 728,490 L744,500 C712,590 568,590 536,500 Z" fill="${KNIT2}"/>`;
const head = `
  <path d="M530,300 C505,150 590,112 650,116 C735,112 775,180 752,300 L742,360 L540,360 Z" fill="${HAIR}"/>
  <ellipse cx="534" cy="312" rx="17" ry="27" fill="${FOLD}"/><ellipse cx="746" cy="312" rx="17" ry="27" fill="${FOLD}"/>
  <path d="M540,250 C540,180 740,180 740,250 L738,345 C730,425 690,462 640,462 C590,462 550,425 542,345 Z" fill="${SKIN}"/>
  <path d="M640,462 C690,462 730,425 738,345 L740,262 C722,330 700,400 610,458 C619,461 630,462 640,462 Z" fill="${FOLD}" opacity=".3"/>
  <path d="M536,262 C540,205 575,196 620,214 C670,232 715,214 744,262 C760,180 720,132 645,132 C565,132 520,185 536,262 Z" fill="${HAIR}"/>
  <path d="M560,150 C600,96 700,98 742,160 C700,140 610,140 560,150 Z" fill="${HAIR}"/>`;
const face = open => `
  <path d="M568,262 Q592,247 616,260 M664,260 Q688,247 712,262" fill="none" stroke="${HAIR}" stroke-width="9" stroke-linecap="round"/>
  ${open ? `<circle cx="593" cy="301" r="9" fill="${HAIR}"/><circle cx="687" cy="301" r="9" fill="${HAIR}"/>` : `<path d="M581,302 Q593,310 605,302 M675,302 Q687,310 699,302" fill="none" stroke="${HAIR}" stroke-width="5" stroke-linecap="round"/>`}
  <g fill="#fff" fill-opacity=".1" stroke="#2f3b6b" stroke-width="7"><rect x="556" y="272" width="74" height="58" rx="26"/><rect x="650" y="272" width="74" height="58" rx="26"/><path d="M630,296 Q640,288 650,296" fill="none"/></g>
  <path d="M638,312 C634,335 628,350 640,356 C646,358 652,356 655,353" fill="none" stroke="${FOLD}" stroke-width="6" stroke-linecap="round"/>
  <path d="M604,388 Q640,422 678,388 Q640,400 604,388 Z" fill="#fff" stroke="#7a3b34" stroke-width="5" stroke-linejoin="round"/>`;

// Two fingers to the temple, the others folded under the thumb.
const temple = `<g transform="translate(392,396) rotate(43)">
  ${finger([6, -100, 14], [8, -158, 13], [15, -214, 10.5])}${finger([31, -98, 14], [31, -150, 13], [32, -200, 10.5])}${palm}
  ${finger([-40, -100, 12], [-41, -76, 12], [-36, -56, 10])}${finger([-16, -108, 13], [-17, -80, 13], [-13, -56, 11])}
  ${finger([38, -34, 17], [22, -56, 14.5], [-10, -66, 12])}<circle cx="37" cy="-32" r="20" fill="${SKIN}"/></g>` + sleeve(296, 800, 372, 424);
const thumb = `${finger([344, 470, 22], [334, 420, 17], [332, 384, 15], [325, 346, 12.5])}
  <path d="M314,630 C316,570 304,540 303,500 C302,462 318,446 346,444 L376,448 C398,456 402,540 380,556 C370,564 366,590 360,630 Z" fill="${SKIN}"/>
  ${[[350, 464, 402, 466], [350, 491, 406, 492], [350, 517, 402, 518], [350, 541, 392, 541]].map(([a, y, c, z]) => finger([a, y, 12.5], [c, z, 13.5])).join('')}
  ${crease('M343,456 C336,470 332,480 334,494')}` + sleeve(282, 820, 338, 604);
// Finger and thumb pinched together. The page moves the two hands apart.
const pinch = `<g transform="translate(392,590) rotate(10)">
  ${finger([-36, -96, 12], [-44, -138, 11.5], [-36, -174, 9.5])}${finger([-14, -106, 13], [-15, -164, 12.5], [2, -206, 10.5])}${finger([9, -106, 13.5], [18, -166, 13], [44, -202, 10.5])}
  ${finger([33, -98, 13.5], [57, -146, 13], [88, -146, 11.5], [100, -118, 10])}${palm}${finger([28, -34, 19], [58, -58, 15.5], [84, -84, 13], [97, -110, 11])}<circle cx="24" cy="-32" r="23" fill="${SKIN}"/></g>` + sleeve(296, 840, 382, 620);
const halfHeart = `${finger([522, 580, 18], [524, 520, 14.5], [560, 474, 13.5], [606, 474, 12.5], [634, 506, 10.5])}
  <path d="M474,672 C470,630 492,600 506,566 C516,548 548,548 556,570 C562,592 560,612 556,636 C550,664 530,672 516,694 Z" fill="${SKIN}"/>
  ${finger([540, 580, 17], [541, 536, 14], [568, 500, 13.5], [606, 498, 12.5], [631, 528, 10.5])}${finger([536, 622, 20], [570, 638, 16], [606, 662, 14], [635, 694, 11])}<circle cx="530" cy="622" r="24" fill="${SKIN}"/>
  <circle cx="532" cy="598" r="22" fill="${SKIN}"/>` + sleeve(380, 850, 488, 680);
const heart = halfHeart + mirror(halfHeart);

const wrap = (s, defs = '', w = 1280, h = 720) => `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${w} ${h}" width="${w}" height="${h}"><defs>${defs}</defs>${s}</svg>`;

const books = (x, y, w, h) => { let s = '', at = x; while (at < x + w - 14) { const t = rnd(14, 30), tall = rnd(h * .62, h * .94), c = pick(['#d8a23c', '#8f3d3f', '#4f7a63', '#dcd3bd', '#35507f', '#a65f3a', '#6d5a86', '#243352']); if (at + t > x + w) break; s += `<rect x="${at}" y="${y + h - tall}" width="${t - 2}" height="${tall}" rx="2" fill="${c}"/><rect x="${at + 3}" y="${y + h - tall + 14}" width="${t - 8}" height="5" fill="#fff" opacity=".35"/>`; at += t; } return s; };
const shelf = (x, y, w) => `<rect x="${x}" y="${y}" width="${w}" height="13" fill="#6f4327"/><rect x="${x}" y="${y + 13}" width="${w}" height="9" fill="#000" opacity=".2"/>`;
const room = `<rect width="1280" height="720" fill="url(#wall)"/>
  <rect y="560" width="1280" height="160" fill="#2f5257"/><rect y="554" width="1280" height="8" fill="#5d8a88"/>
  <g>${books(40, 86, 250, 112)}${shelf(24, 198, 330)}<circle cx="322" cy="172" r="26" fill="#e8c9a0"/><rect x="306" y="186" width="32" height="12" fill="#e8c9a0"/>
  ${books(110, 262, 230, 108)}${shelf(24, 370, 330)}<rect x="40" y="296" width="54" height="74" rx="6" fill="#dcd3bd"/><circle cx="67" cy="326" r="17" fill="#35507f"/>
  ${books(40, 430, 170, 106)}${shelf(24, 536, 330)}<path d="M236,536 L244,486 H300 L308,536 Z" fill="#c4563f"/><g fill="none" stroke="#6fa673" stroke-width="13" stroke-linecap="round"><path d="M270,486 C262,440 236,430 222,410"/><path d="M272,486 C274,430 280,410 276,390"/><path d="M276,486 C290,446 312,440 326,424"/></g></g>
  <g><rect x="925" y="70" width="270" height="300" fill="#e7dfcb"/><rect x="940" y="85" width="240" height="270" fill="url(#night)"/><circle cx="1118" cy="146" r="27" fill="#f4eed8"/><path d="M940,320 C980,290 1020,310 1050,294 S1130,300 1180,284 V355 H940 Z" fill="#14203c"/><rect x="1055" y="85" width="10" height="270" fill="#e7dfcb"/><rect x="940" y="212" width="240" height="10" fill="#e7dfcb"/><rect x="910" y="368" width="300" height="16" fill="#f4eed8"/></g>
  <circle cx="1090" cy="470" r="230" fill="url(#lamp)"/><rect x="1086" y="500" width="9" height="150" fill="#d8a23c"/><path d="M1034,506 L1060,420 H1122 L1148,506 Z" fill="#f9d98a"/><path d="M1034,506 L1040,488 H1142 L1148,506 Z" fill="#e9b95a"/>
  <path d="M950,720 V655 Q950,640 966,640 H1280 V720 Z" fill="#7b4a2b"/><rect x="950" y="640" width="330" height="12" fill="#96603a"/>`;
const roomDefs = `<linearGradient id="wall" x2="1" y2="1"><stop stop-color="#4d8083"/><stop offset="1" stop-color="#7fa79a"/></linearGradient><linearGradient id="night" x2="0" y2="1"><stop stop-color="#1b2a5c"/><stop offset="1" stop-color="#5c6fa8"/></linearGradient><radialGradient id="lamp"><stop stop-color="#ffe9a8" stop-opacity=".75"/><stop offset="1" stop-color="#ffe9a8" stop-opacity="0"/></radialGradient>`;

// The field at night: one wide strip of grass, drawn blade by blade, with a line of trees behind.
const W = 2400, H = 420;
let trees = `M0,${H} L0,120`; for (let x = 0; x <= W; x += 16) trees += ` L${x},${(105 + 28 * Math.sin(x / 210) + 16 * Math.sin(x / 67 + 1) + rnd(-9, 9)).toFixed(0)}`; trees += ` L${W},${H} Z`;
let grass = '';
for (let row = 0; row < 15; row++) { const y = 200 + row * row * 1.05, tall = 9 + row * 3.2, n = 900 - row * 34, c = row / 14;
  grass += `<rect y="${y.toFixed(0)}" width="${W}" height="${H}" fill="rgb(${(24 + 14 * c).toFixed()},${(48 + 26 * c).toFixed()},${(46 - 2 * c).toFixed()})"/>`;
  for (let i = 0; i < n; i++) { const x = rnd(0, W), h = tall * rnd(.5, 1.3), lean = rnd(-.5, .5) * h, l = rnd(-10, 26), w = 1.3 + c * 3.4;
    grass += `<path d="M${(x - w).toFixed(1)},${(y + 34).toFixed(1)} Q${x.toFixed(1)},${(y - h * .5).toFixed(1)} ${(x + lean).toFixed(1)},${(y - h).toFixed(1)} Q${(x + w).toFixed(1)},${(y - h * .4).toFixed(1)} ${(x + w).toFixed(1)},${(y + 34).toFixed(1)}Z" fill="rgb(${(32 + 34 * c + l).toFixed()},${(66 + 52 * c + l).toFixed()},${(54 + 6 * c + l * .4).toFixed()})"/>`; } }
const field = `<g filter="url(#soft)"><path d="${trees}" fill="#111a38"/></g><rect y="150" width="${W}" height="70" fill="url(#mist)"/>${grass}`;
const fieldDefs = `<filter id="soft" x="0" width="1"><feGaussianBlur stdDeviation="3"/></filter><linearGradient id="mist" x2="0" y2="1"><stop stop-color="#5a6fa6" stop-opacity="0"/><stop offset="1" stop-color="#5a6fa6" stop-opacity=".4"/></linearGradient>`;
const wood = `<rect width="1200" height="800" fill="#6b3d22"/><rect width="1200" height="800" filter="url(#g)"/><rect width="1200" height="800" fill="url(#s)"/>`;
const woodDefs = `<filter id="g"><feTurbulence type="fractalNoise" baseFrequency=".003 .085" numOctaves="4" seed="4"/><feColorMatrix values="0 0 0 0 .16  0 0 0 0 .07  0 0 0 0 .03  1.9 0 0 0 -.62"/></filter><linearGradient id="s" x2="0" y2="1"><stop stop-color="#e2a06a" stop-opacity=".28"/><stop offset=".2" stop-color="#e2a06a" stop-opacity="0"/><stop offset="1" stop-color="#1a0b05" stop-opacity=".45"/></linearGradient>`;

const earth = `<rect width="900" height="900" fill="#2b1913"/><rect width="900" height="900" filter="url(#e)"/>`;
const earthDefs = `<filter id="e" x="0" y="0" width="1" height="1"><feTurbulence type="fractalNoise" baseFrequency=".035 .05" numOctaves="4" seed="9" stitchTiles="stitch" result="n"/><feDiffuseLighting in="n" lighting-color="#54372a" surfaceScale="3.2"><feDistantLight azimuth="250" elevation="52"/></feDiffuseLighting></filter>`;

const browser = await chromium.launch();
const page = await browser.newPage();
async function save(name, svg, w, h, opt = {}) {
  await page.setViewportSize({ width: w, height: h });
  await page.setContent(`<style>*{margin:0}body{background:transparent}svg{display:block}</style>${svg}`);
  let img = sharp(await page.screenshot({ omitBackground: true }));
  if (opt.blur) img = img.blur(opt.blur);
  if (opt.crop) img = sharp(await img.extract(opt.crop).toBuffer()).resize(opt.to);
  await img.webp({ quality: 82, alphaQuality: 90 }).toFile(`${out}${name}.webp`);
}
await save('room', wrap(room, roomDefs), 1280, 720);
await save('room-blur', wrap(room, roomDefs), 1280, 720, { blur: 17 });
await save('person', wrap(body + head + face(true)), 1280, 720);
await save('blink', wrap(body + head + face(false)), 1280, 720);
for (const [n, s] of Object.entries({ temple, thumb, heart, pinch })) await save(`hand-${n}`, wrap(s), 1280, 720);
// The four signals as small pictures
const all = body + head + face(true);
const sign = (n, s, crop) => save(`sign-${n}`, wrap(`<rect width="1280" height="720" fill="#8fb3a6"/>${all}${s}`), 1280, 720, { crop, to: { width: 480, height: 360 } });
await sign('temple', temple, { left: 250, top: 100, width: 600, height: 450 });
await sign('pinch', `<g transform="translate(-40,-60)">${pinch}</g><g transform="translate(40,-60)">${mirror(pinch)}</g>`, { left: 240, top: 100, width: 800, height: 600 });
await sign('thumb', thumb, { left: 220, top: 100, width: 640, height: 480 });
await sign('heart', heart, { left: 240, top: 100, width: 800, height: 600 });
await save('field', wrap(field, fieldDefs, W, H), W, H);
await save('soil', wrap(earth, earthDefs, 900, 900), 900, 900);
await save('wood', wrap(wood, woodDefs, 1200, 800), 1200, 800);
await browser.close();
await sharp(new URL('../../docs/gone-underground.jpg', import.meta.url).pathname).webp({ quality: 84 }).toFile(`${out}mole.webp`);
// The picture shown when the site is shared, and the icon (the tray icon's ring)
await sharp(new URL('../../docs/gone-underground.jpg', import.meta.url).pathname).resize(1200, 630).jpeg({ quality: 86 }).toFile(`${out}share.jpg`);
const icon = `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64"><rect width="64" height="64" rx="14" fill="#17204a"/><circle cx="32" cy="32" r="18" fill="none" stroke="#f1ead2" stroke-width="7"/><circle cx="32" cy="32" r="7.5" fill="#f08a4b"/></svg>`;
await sharp(Buffer.from(icon), { density: 400 }).resize(180).png().toFile(`${out}icon-180.png`);
