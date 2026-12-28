// What the website believes about a release.  node --test site/test/release.test.mjs
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import test from 'node:test';
import { belongs, KEY, newest, verify } from '../src/release.mjs';
import { lit, phase, south } from '../public/moon.mjs';

const R = 'https://github.com/molehome/MoleCam/releases';
const make = async () => {
  const pair = await crypto.subtle.generateKey({ name: 'ECDSA', namedCurve: 'P-256' }, true, ['sign', 'verify']);
  const key = Buffer.from(await crypto.subtle.exportKey('raw', pair.publicKey)).toString('hex').slice(2);
  const sign = async text => new Uint8Array(await crypto.subtle.sign({ name: 'ECDSA', hash: 'SHA-256' }, pair.privateKey, Buffer.from(text)));
  return { key, sign };
};
const ours = await make(), theirs = await make();
const says = (version, hash = 'ab'.repeat(32)) => `MoleCam update 1\nversion ${version}\nfile MoleCam-setup.exe\nsize 60000000\nsha256 ${hash}\n`;
// A pretend GitHub, whose newest release is `tag`
const github = (tag, text, signature, asked = []) => async address => {
  asked.push(address);
  const answer = (body, status = 200, url = address) => { const r = new Response(body, { status }); Object.defineProperty(r, 'url', { value: url }); return r; };
  if (address === `${R}/latest`) return answer('SHA-256: <code>' + 'ff'.repeat(32) + '</code>', 200, tag ? `${R}/tag/${tag}` : R);
  const body = address === `${R}/download/${tag}/site.txt` ? text : address === `${R}/download/${tag}/site.sig` ? signature : undefined;
  return typeof body === 'number' ? answer('', body) : body === undefined ? answer('Not Found', 404) : answer(body);
};
const look = get => newest(get, ours.key, {});

test('the key is the one that MoleCam trusts', () => {
  assert.equal(KEY, readFileSync(new URL('../../update/key.h', import.meta.url), 'utf8').match(/MOLECAM_UPDATE_KEY "([0-9a-f]{128})"/)[1]);
});
test('a signed release is good, and only site.txt and site.sig are fetched', async () => {
  const asked = [], text = says('1.2.3');
  assert.deepEqual(await look(github('v1.2.3', text, await ours.sign(text), asked)), { state: 'good', version: '1.2.3', size: 60000000, sha256: 'AB'.repeat(32) });
  assert.deepEqual(asked, [`${R}/latest`, `${R}/download/v1.2.3/site.txt`, `${R}/download/v1.2.3/site.sig`]);
});
test('v0.5.1, from before site.txt, is good with the real key', async () => {
  const r = await newest(github('v0.5.1'));
  assert.equal(r.state, 'good');
  assert.equal(r.sha256, 'D7A779634BE81A3D12964B125A24EC4D7DFC920FAFF0C48CF33DF3BD077B7226');
});
test('forgeries are bad', async t => {
  const text = says('1.2.3'), signature = await ours.sign(text), bad = { state: 'bad', version: '1.2.3' };
  const broken = signature.slice(); broken[10] ^= 1;
  const old = says('1.0.0');
  for (const [what, a, b] of [
    ['signed with another key', text, await theirs.sign(text)],
    ['another SHA-256 under a real signature', says('1.2.3', 'cd'.repeat(32)), signature],
    ['a damaged signature', text, broken],
    ['half a signature', text, signature.slice(0, 32)],
    ['an empty signature', text, new Uint8Array()],
    ['all zeros for a signature', text, new Uint8Array(64)],
    ['a line added', text + '\n', signature],
    ['an older release passed off as new', old, await ours.sign(old)],
    ['no site.txt', undefined, signature],
    ['no site.sig', text, undefined],
    ['neither', undefined, undefined],
  ]) await t.test(what, async () => assert.deepEqual(await look(github('v1.2.3', a, b)), bad));
});
test('signed, but not in the words expected', async () => {
  for (const text of ['', says('1.2.3') + 'more\n', says('1.2.3').replace('MoleCam-setup.exe', 'other.exe'), says('1.2.3').replace(/\n/g, '\r\n'), says('1.2.3', "'; calc; '")])
    assert.equal(await verify('1.2.3', Buffer.from(text), await ours.sign(text), ours.key), null);
});
test('a tag that is not a version is bad', async () => {
  for (const tag of ['v1.2', 'v1.2.3-beta', 'nightly', 'v1.2.3/../x']) assert.equal((await look(github(tag))).state, 'bad');
});
test('no answer is not an answer', async () => {
  assert.equal(await look(async () => { throw new Error('offline'); }), null);
  assert.equal(await look(async () => new Response('', { status: 503 })), null);
  assert.equal(await look(github(null)), null);  // no releases
  const text = says('1.2.3');
  assert.equal(await look(github('v1.2.3', 503, await ours.sign(text))), null);
  assert.equal(await look(github('v1.2.3', text, 429)), null);
});

test('the page has the news of the version about to be released', () => {
  const here = name => readFileSync(new URL(`../../${name}`, import.meta.url), 'utf8');
  const version = here('CMakeLists.txt').match(/project\(MoleCam VERSION (\d+\.\d+\.\d+)/)[1];
  const page = here('site/public/index.html'), paper = page.slice(page.indexOf('class="editions"'));
  const first = paper.match(/<article data-from="([^"]+)">[\s\S]*?<p class="edition">Version (\d+\.\d+\.\d+)/);
  assert.equal(first?.[1], version, `Write what is new in ${version} at the top of "What's new", in site/public/index.html`);
  assert.equal(first[2], version);
  for (const [, v] of page.matchAll(/data-(?:from|until)="([^"]*)"/g)) assert.match(v, /^\d+\.\d+\.\d+$/);
});

test('news appears with its release, and not before', () => {
  assert.equal(belongs('0.5.2', '0.5.3', null), false);
  assert.equal(belongs('0.5.3', '0.5.3', null), true);
  assert.equal(belongs('0.10.0', '0.9.9', null), true);
  assert.equal(belongs('0.5.2', null, '0.5.3'), true);
  assert.equal(belongs('0.5.3', null, '0.5.3'), false);
  assert.equal(belongs('1.0.0', null, null), true);
});

test('while the download is held, the page can say so and take every way to it away', () => {
  const page = readFileSync(new URL('../public/index.html', import.meta.url), 'utf8');
  assert.equal(page.match(/ data-held hidden>/g).length, 3);  // the note and the way to GitHub at the top, and the longer note under Install
  // What is left without the parts that are taken away has no link to the setup program.
  const left = page.replace(/<ol data-steps>[^]*?<\/ol>/, '').replace(/<p[^>]* data-get[^]*?<\/p>/g, '');
  assert.doesNotMatch(left, /data-download|releases\/latest/);
});
test('the privacy policy is there, dated, and linked from the home page', () => {
  const here = name => readFileSync(new URL(`../public/${name}`, import.meta.url), 'utf8');
  assert.match(here('privacy.html'), /Last changed \d{1,2} [A-Z][a-z]+ \d{4}/);
  assert.match(here('index.html').split('<footer')[1], /href="\/privacy"/);
});

test("the moon is tonight's", () => {
  const off = (when, want) => Math.abs((phase(Date.parse(when)) - want + 540) % 360 - 180);
  // Eclipses happen only at new moon and full moon, so their times are well known.
  for (const [when, want] of [['2024-04-08T18:21Z', 0], ['2025-03-14T06:55Z', 180], ['2026-08-12T17:37Z', 0], ['2000-01-06T18:14Z', 0], ['2000-01-21T04:41Z', 180], ['2025-03-06T16:32Z', 90]])
    assert.ok(off(when, want) < 2, `${when}: ${phase(Date.parse(when))}`);
  assert.match(lit(45), /0 0 1 50 100A35.36 50 0 0 0/);   // a crescent, lit on the right
  assert.match(lit(135), /0 0 1 50 100A35.36 50 0 0 1/);  // more than half, lit on the right
  assert.match(lit(225), /0 0 0 50 100A35.36 50 0 0 0/);  // more than half, lit on the left
  assert.match(lit(315), /0 0 0 50 100A35.36 50 0 0 1/);
  assert.ok(south('Australia/Sydney') && south('America/Argentina/Cordoba') && !south('Europe/London') && !south('America/New_York') && !south(undefined));
});
