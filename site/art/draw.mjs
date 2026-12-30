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
// These hands, and the one that makes half a heart further down, are Microsoft's Fluent emoji, under the MIT licence (see NOTICE.md), in his colours and all altered: two fingers
// held together, a finger and thumb that meet, and a thumbs up seen from the back. The clapping hands are our own.
// Each is 32 across. Seen from the front, a hand held up on the left is his right one.
const BACK = '#b67a58';
const hands = {
  thumb: `<path fill-rule="evenodd" d="M12.3125 5.53122C12.3125 2.63122 14.4375 1.94789 15.625 1.96872C18.0375 1.96872 18.7073 3.97771 18.9062 5.04681C19.1536 6.37617 18.9115 9.55588 18.8004 11.0156L18.7973 11.0573C18.956 11.0201 19.1274 10.9999 19.3125 10.9999H23.17C24.73 10.9999 26 12.2699 26 13.8299C26 14.636 25.7414 15.3646 25.2346 15.8807C26.2789 16.3414 27 17.3084 27 18.4237C27 19.4466 26.5373 20.3448 25.6357 20.8421C26.4591 21.353 27 22.2078 27 23.1737C27 24.2814 26.4574 25.2429 25.4024 25.7073C25.7767 26.0933 26 26.6677 26 27.5015C26 28.8805 25.0312 30.0031 23.17 30.0031H19.3125C19.2671 30.0031 19.2224 30.0021 19.1783 29.9999H16.0469C5.60938 30.1718 5 23.4062 5 20.6562C5 15.5001 7.29793 13.9674 9.34062 12.605C10.3064 11.9608 11.215 11.3547 11.7969 10.4218C12.285 9.63906 12.3125 8.92181 12.3125 5.53122Z" fill="${SKIN}"/><g fill="none" stroke="${FOLD}" stroke-linecap="round"><path d="M20.6 15.95H25.1M20.9 20.8H25.6M20.6 25.65H25.3" stroke-width="1"/><path d="M18.8 11.1C18.5 12.6 17.6 13.7 16.2 14.3" stroke-width="1"/></g>`,
  temple: `<path d="M10.2179 11.1711C10.6295 9.95904 11.5803 9.51562 12.6875 9.51562C13.3636 9.51562 13.9815 9.75233 14.4538 10.2023L14.125 4.59376C14.0469 3.84375 14.7438 2.21876 16.4688 2.09376C17.3021 2.02085 19.05 2.40625 19.25 4.40625C19.4428 6.33443 19.6415 10.003 19.7395 11.8134L19.75 12.0078L19.9 6.4C19.9 4.5 21 3.4 22.6 3.4C24.3 3.4 25.4 4.6 25.4 6.4L25.1 13.6875C24.8 15.0422 24.7803 16.6451 25.106 20.4291L25.1094 20.4688C25.4375 24.2812 22.7344 29.9062 15.0469 29.9062C10.5938 29.9062 7.12502 27.1875 6.34377 22.0312C5.83297 18.6602 5.99221 16.0547 5.99221 16.0547H6.00304C5.98048 15.9149 5.96875 15.7687 5.96875 15.6161V13.3682C5.96875 11.5189 7.17199 10.5703 8.65625 10.5703C9.28467 10.5703 9.81509 10.7949 10.2179 11.1711Z" fill="${SKIN}"/><path d="M15.1302 4.92717C15.1359 5.04989 15.1413 5.16675 15.1445 5.27544L15.6698 13.004C15.6844 13.219 15.5609 13.4114 15.375 13.4945V12.6898C15.375 11.599 15.0288 10.7651 14.4787 10.2264L14.308 7.71435L14.125 4.59376C14.0503 3.87699 14.6835 2.36111 16.2454 2.11902L16.2483 2.22284C15.8842 2.23287 15.6721 2.35166 15.5301 2.50333C15.3746 2.66938 15.2618 2.92043 15.1924 3.25274C15.0777 3.80182 15.1063 4.4155 15.1302 4.92717Z" fill="${FOLD}"/><path d="M8.65622 18.0625C9.09969 18.0625 9.49436 17.982 9.8298 17.828C9.48133 17.2534 9.17969 16.3916 9.17969 15.5234C9.17969 14.9598 9.20145 14.1944 9.22288 13.4807L9.22854 13.293C9.24806 12.6459 9.26562 12.0635 9.26562 11.7187C9.26562 11.3158 9.32088 10.9679 9.39962 10.6856C9.74843 10.8 10.0511 10.9951 10.2997 11.2515C10.2789 11.3884 10.2656 11.5444 10.2656 11.7187C10.2656 12.0797 10.2476 12.6779 10.2283 13.3171L10.2224 13.5107C10.2009 14.2282 10.1797 14.9777 10.1797 15.5234C10.1797 16.1323 10.3815 16.7581 10.6182 17.1934L10.626 17.1828C11.119 17.8158 11.8595 18.1875 12.6875 18.1875C13.8951 18.1875 14.9167 17.3967 15.2555 16.1578C15.1374 17.9215 14.5677 20 12.6718 20C11.5218 20 10.8281 19.5 10.5138 18.8575C10.1231 19.4697 9.67185 20 8.42185 20C6.4854 20 6.11744 17.6638 6.03064 16.1989C6.29439 17.3855 7.36975 18.0625 8.65622 18.0625Z" fill="${FOLD}"/><path d="M18.5938 19.9241C18.9934 20.0827 19.446 20.1954 19.9375 20.25C22.4688 20.5313 23.4687 22.7735 23.4687 23.4688C23.4687 23.9416 23.2181 24.3056 22.8468 24.4568C22.6097 24.5237 22.3807 24.5415 22.1753 24.5024C22.1017 24.486 22.0268 24.4627 21.9511 24.4323C21.677 24.3083 21.468 24.0529 21.375 23.6406C21.1622 22.6968 20.3804 21.2104 18.7714 20.8902C17.9032 21.0969 17.069 21.5697 16.1734 22.2705C15.2608 22.9848 14.3168 23.909 13.2255 24.9816C13.0286 25.1751 12.712 25.1724 12.5185 24.9755C12.3249 24.7785 12.3276 24.462 12.5246 24.2684C13.6052 23.2063 14.5913 22.2389 15.5571 21.483C16.0123 21.1268 16.4701 20.8117 16.9398 20.5521C15.9268 19.9982 15.7188 18.7533 15.7188 18.1562C15.7188 17.375 16.2516 15.8134 18.1249 15.7344L18.1806 15.7322C15.964 17.2662 16.6315 19.1287 18.5632 19.9119C18.572 19.9098 18.5808 19.9078 18.5896 19.9058L18.5938 19.9241Z" fill="${FOLD}"/><path d="M25.1 13.7 L25.4 6.4 C25.4 4.6 24.3 3.4 22.6 3.4 C21 3.4 19.9 4.5 19.9 6.4 M19.6 7 L19.25 4.4 C19.05 2.4 17.3 2 16.47 2.09 C14.74 2.2 14.05 3.84 14.13 4.59 L14.45 10" fill="none" stroke="${FOLD}" stroke-width=".6" stroke-linecap="round"/><path d="M19.95 6.6 L20.1 14.6" stroke="${FOLD}" stroke-width=".9" stroke-linecap="round"/>`,
  pinch: `<path d="M24.6 13.9C26 12.6 28.4 12.8 29.5 14.4C30.2488 17.6878 27.7538 19.8163 25.85 21.4404C25.3881 21.8344 24.961 22.1987 24.6406 22.5313C23.7696 23.3412 23.065 24.0427 22.4216 24.6835C21.7492 25.353 21.1435 25.9561 20.4844 26.5469C18.0695 28.7115 15.6163 29.9375 12.4062 29.9375C6.03125 29.9375 2.25 25.5625 2.25 18.9463L2.17601 14.905C2.13238 14.7181 2.10938 14.5239 2.10938 14.3246V10.6754C2.10938 9.20002 3.37087 8.00002 4.92188 8.00002C5.80326 8.00002 6.59114 8.38752 7.10717 8.99286C7.43583 7.86017 8.48265 7.03001 9.72 7.03001C10.7524 7.03001 11.6522 7.60322 12.1128 8.44965C12.5979 7.58547 13.5234 7.00002 14.5826 7.00002C15.819 7.00002 16.8732 7.79149 17.2574 8.90149C19.3 5.4 23.4 4.3 26.9 7C28.4 8.2 29.4 10 29.2 11.5C29 13.2 27 13.9 25.7 12.9C24.4 11.4 22.4453 10.1 22.4453 12.2L22.4141 14.4922C22.4141 16.1625 22.9681 15.6439 23.5931 15.059C23.7632 14.8998 24.2 14.3 24.6 13.9Z" fill="${SKIN}"/><path d="M2.15759 14.8197C2.40234 16.0593 3.54861 17 4.92183 17C5.57674 17 6.18003 16.7861 6.65852 16.4278C6.30651 15.8532 6 14.9845 6 14.1094V9.81251C6 9.1658 6.14236 8.66073 6.29565 8.34131C6.60982 8.50926 6.88683 8.73296 7.11176 8.9982L7.10798 9.01071C7.05 9.2048 7 9.47432 7 9.81251V14.1094C7 14.6573 7.16345 15.219 7.36864 15.6431L7.36766 15.6448C7.78614 16.3634 8.52439 16.8737 9.38613 16.9796C9.66667 16.9659 9.96189 16.9537 10.268 16.9445C10.6983 16.8562 11.0919 16.6659 11.4223 16.4001C11.1157 15.836 10.9062 15.0935 10.9062 14.3047C10.9062 13.7455 10.9207 12.6947 10.935 11.6917L10.9388 11.426C10.9517 10.5192 10.9636 9.69274 10.9636 9.34376C10.9636 8.59573 11.133 8.02478 11.4255 7.62848C11.7036 7.85162 11.9368 8.12823 12.1092 8.44283C12.0274 8.6406 11.9636 8.92948 11.9636 9.34376C11.9636 9.70046 11.9516 10.5339 11.9387 11.4354L11.9349 11.706C11.9205 12.7124 11.9062 13.7545 11.9062 14.3047C11.9062 14.7572 11.9949 15.1844 12.1288 15.5426L12.1299 15.5405C12.6195 16.3881 13.5357 16.96 14.5825 16.96C15.9185 16.96 17.0418 16.0286 17.3368 14.7812H17.375C17.375 15.8103 17.3038 16.8282 16.95 17.6097C17.3487 17.7426 17.7224 17.8999 18.0608 18.0857C18.2455 18.187 18.3468 18.3933 18.3141 18.6014C18.2815 18.8095 18.1221 18.9747 17.9154 19.0148L17.9136 19.0151L17.9044 19.017L17.8632 19.0257C17.8258 19.0338 17.769 19.0465 17.6947 19.0644C17.5461 19.1002 17.3275 19.1567 17.0542 19.2384C16.507 19.4018 15.7429 19.6653 14.8817 20.0637C13.1548 20.8625 11.0651 22.1907 9.53878 24.3156C9.37768 24.5399 9.06527 24.5911 8.84099 24.43C8.61671 24.2689 8.5655 23.9565 8.7266 23.7322C10.3877 21.4197 12.6418 19.9979 14.4618 19.1561C14.5599 19.1107 14.6567 19.067 14.7523 19.0249C14.6756 19.0291 14.5967 19.0312 14.5156 19.0312C13.0778 19.0312 12.3582 18.3827 12.1004 17.9333C12.0461 17.9321 11.9918 17.9312 11.9377 17.9303C11.6241 18.5055 10.7169 19.0312 9.79683 19.0312C8.64683 19.0312 7.7187 18.3125 7.4687 17.75C7.07808 18.3125 6.37495 19.0312 5.12495 19.0312C2.77902 19.0312 2.2015 15.8806 2.15759 14.8197Z" fill="${FOLD}"/><path d="M24.7 13.6 C26 12.7 27.6 12.6 28.9 13.5" fill="none" stroke="${FOLD}" stroke-width=".8" stroke-linecap="round"/>`,
};
const hand = (name, x, y, size, turn = 0, flip = 1) => `<g transform="translate(${x},${y}) rotate(${turn}) scale(${size * flip},${size}) translate(-16,-16)">${hands[name]}</g>`;
// A forearm from off the picture to the wrist, ending in a cuff. With `elbow`, it starts at a rounded elbow in the picture instead. The bare wrist goes on to the middle of the hand, behind it.
const arm = (x1, y1, x2, y2, wide, bare, elbow) => { const l = Math.hypot(x2 - x1, y2 - y1), a = Math.atan2(y2 - y1, x2 - x1) * 180 / Math.PI + 90, w = wide / 2, r = w * 1.45;
  return `<g transform="translate(${x2},${y2}) rotate(${a})"><path d="M${-w * .82},10 L${-w * .82},${-bare} H${w * .82} L${w * .82},10 Z" fill="${SKIN}"/><path d="M${-w},4 L${w},4 L${r},${l} ${elbow ? `A${r},${r} 0 0 1 ${-r},${l}` : `L${-r},${l}`} Z" fill="${KNIT}"/><path d="M${-w},4 L${-w * .55},4 ${elbow ? `L${-w * .7},${l + w * 1.27} A${r},${r} 0 0 1` : `L${-w * .7},${l} L`}${-r},${l} Z" fill="${KNIT2}" opacity=".35"/><rect x="${-w - 5}" y="-4" width="${wide + 10}" height="30" rx="11" fill="${KNIT2}"/></g>`; };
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

// Every arm must be seen to start at his own shoulder or in front of his body, and bend at an elbow. One that comes in from the edge of the picture looks like somebody else's.
// Every pose was checked against photographs or video of people doing it. The page draws the sleeve above the elbow, behind him, and swings the forearm about the elbow.
// The elbows, the shoulder and the colours are in site.js too: keep them the same. Where both hands are used, this is his right, and the page mirrors it.
const ELBOW = { temple: [206, 640], thumb: [296, 660], pinch: [290, 760], heart: [380, 790], clap: [376, 776] };
const upper = ([x, y], colour = '#ce6048') => `<path d="M415,620 L${x},${y}" stroke="${colour}" stroke-width="118" stroke-linecap="round"/>`;
const uppers = at => upper(at) + mirror(upper(at, KNIT));
const turned = (s, [x, y], by) => `<g transform="rotate(${by} ${x} ${y})">${s}</g>`;
// Two fingers to the temple, elbow out to the side.
const temple = arm(...ELBOW.temple, 380, 362, 88, 60, true) + hand('temple', 460, 276, 7.4, 46);
// A thumbs up in front of his chest: elbow out, forearm folded back across. We see the back of his right hand, with the fingers curling in towards him.
const thumb = arm(...ELBOW.thumb, 446, 612, 80, 40, true) + hand('thumb', 530, 562, 6.6, 4);
// Finger and thumb pinched together. The page turns the two forearms apart.
const pinch = arm(...ELBOW.pinch, 376, 590, 88, 60, true) + hand('pinch', 400, 482, 7.2, 6);
// Half a heart: the first finger curls over to meet the other hand's at its tip, with the other fingers behind it, and the thumb points down to meet the other thumb.
// It is one hand of the Fluent emoji for this, with its tips rounded, so that the two can come together.
const heart = `<g transform="translate(640,548) scale(-9.6,9.6) translate(-16,-16)">
  <path d="M16.7 11.7C17.2 9.6 20.4 7.6 24.3 9.9C27.1 11.6 28.3 14.6 28.5 17.4L24 18Z" fill="${FOLD}"/>
  <path d="M16.3 12.6C16.6 10.7 20 8.9 23.7 11.1C26.3 12.7 27.3 15.3 27.6 17.8L22 18Z" fill="${BACK}"/>
  <path d="M16 14.3C16 13 16.7 12.2 17.6 11.8C18.3 11.5 19.1 11.4 20 11.5C22.24 11.82 23.72 13.49 25.13 15.08C25.75 15.78 26.35 16.46 27 17C30 19.5 30 21 30 23V29.4H24C22.94 29 22.24 28.73 21.63 28.49C20.8 28.18 20.15 27.92 19 28.5C18.4 28.8 18 29.1 17.7 29.3C16.8 29.7 16 29 16 27.4C16 25.9 16.3 24.8 17 24C17.35 23.65 17.7 23.43 18.05 23.21C18.68 22.82 19.46 22.33 20.5 21.5C23.32 19.25 21.5 15.5 19.5 15.5C18.43 15.5 17.93 15.79 17.47 16.05C16.6 16.5 16 15.7 16 14.3Z" fill="${SKIN}"/>
  <path d="M20.5 21.5C21.6 20.6 22 19.5 21.9 18.4M21.2 20.9C22.2 21.7 23.4 22.1 24.6 21.9M22.3 13.1C22.1 13.7 21.7 14.2 21.2 14.5" fill="none" stroke="${FOLD}" stroke-width=".55" stroke-linecap="round"/></g>` + arm(...ELBOW.heart, 531, 668, 74, 0, true);
// One of two clapping hands, seen from the side with the palm to the right: the edge of the first finger, the others just behind it, and the thumb in front. The heel of the hand goes into the cuff.
const clap = `<g transform="translate(604,652) rotate(5)">
  <path d="M-30,-60 C-48,-100 -58,-138 -52,-160 C-47,-176 -28,-176 -22,-162 L0,-70 Z" fill="${FOLD}"/>
  <path d="M-30,-60 C-42,-100 -49,-146 -43,-172 C-38,-188 -18,-188 -12,-174 L0,-70 Z" fill="${BACK}"/>
  <path d="M-34,26 C-40,-10 -40,-50 -34,-88 C-30,-120 -30,-150 -24,-172 C-18,-190 8,-190 12,-170 C16,-140 14,-112 18,-88 C28,-60 30,-20 20,18 C6,40 -20,44 -34,26 Z" fill="${SKIN}"/>
  <path d="M-10,-22 C-6,-50 2,-72 16,-94" fill="none" stroke="${FOLD}" stroke-width="35" stroke-linecap="round"/><path d="M-4,-14 C0,-46 8,-70 20,-92" fill="none" stroke="${SKIN}" stroke-width="32" stroke-linecap="round"/></g>` + arm(...ELBOW.clap, 588, 672, 66, 0, true);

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
for (const [n, s] of Object.entries({ temple, thumb, heart, pinch, clap })) await save(`hand-${n}`, wrap(s), 1280, 720);
// The signals as small pictures
const all = body + head + face(true);
const sign = (n, s, crop, behind = '') => save(`sign-${n}`, wrap(`<rect width="1280" height="720" fill="#8fb3a6"/>${behind}${all}${s}`), 1280, 720, { crop, to: { width: 480, height: 360 } });
const both = (s, at, one, other = one) => mirror(turned(s, at, other)) + turned(s, at, one);
await sign('temple', temple, { left: 120, top: 108, width: 816, height: 612 }, upper(ELBOW.temple));
await sign('thumb', thumb, { left: 216, top: 108, width: 816, height: 612 }, upper(ELBOW.thumb));
const wide = { left: 216, top: 84, width: 848, height: 636 };
await sign('pinch', both(pinch, ELBOW.pinch, -10), wide, uppers(ELBOW.pinch));
await sign('heart', both(heart, ELBOW.heart, 0), wide, uppers(ELBOW.heart));
await sign('clap', both(clap, ELBOW.clap, -15, -7), wide, uppers(ELBOW.clap));
await save('field', wrap(field, fieldDefs, W, H), W, H);
await save('soil', wrap(earth, earthDefs, 900, 900), 900, 900);
await save('wood', wrap(wood, woodDefs, 1200, 800), 1200, 800);
await browser.close();
await sharp(new URL('../../docs/gone-underground.jpg', import.meta.url).pathname).webp({ quality: 84 }).toFile(`${out}mole.webp`);
// The picture shown when the site is shared, and the icon (the tray icon's ring)
await sharp(new URL('../../docs/gone-underground.jpg', import.meta.url).pathname).resize(1200, 630).jpeg({ quality: 86 }).toFile(`${out}share.jpg`);
const icon = `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64"><rect width="64" height="64" rx="14" fill="#17204a"/><circle cx="32" cy="32" r="18" fill="none" stroke="#f1ead2" stroke-width="7"/><circle cx="32" cy="32" r="7.5" fill="#f08a4b"/></svg>`;
await sharp(Buffer.from(icon), { density: 400 }).resize(180).png().toFile(`${out}icon-180.png`);
