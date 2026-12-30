// The Store's copy of the setup program.  node --test site/test/store.test.mjs
import assert from 'node:assert/strict';
import test from 'node:test';
import { readFileSync } from 'node:fs';
import { FILES, setup } from '../src/store.mjs';
const at = (path, init) => new Request(`https://molecam.fyi${path}`, init), size = FILES['0.8.2'].size;
const good = '/download/0.8.2/MoleCam-setup.exe', arm = '/download/0.8.2/arm64/MoleCam-setup.exe', there = 'https://release-assets.githubusercontent.com/file';
// A pretend GitHub that notes how often it would count a download, and a pretend memory
const world = ({ answer, address = there } = {}) => {
  const w = { counted: 0, asked: [], notes: new Map() };
  w.kept = { get: async v => w.notes.get(v), put: async (v, a) => { w.notes.set(v, a); } };
  w.get = async (url, { headers = {} } = {}) => {
    w.asked.push(url);
    if (url.startsWith('https://github.com/')) { w.counted++; return new Response(null, { status: 302, headers: address ? { Location: address } : {} }); }
    if (answer) return answer(url);
    const m = headers.Range?.match(/^bytes=(\d*)-(\d*)$/);
    return m ? new Response('x', { status: 206, headers: { 'Content-Length': '1', 'Content-Range': `bytes ${m[1] || 0}-${m[2] || size - 1}/${size}` } }) : new Response('x', { headers: { 'Content-Length': String(size) } });
  };
  w.ask = (path, headers, method = 'GET') => setup(at(path, { headers, method }), w.get, w.kept);
  return w;
};
test('a listed version is passed on without a redirect, and counts once', async () => {
  for (const path of [good, arm]) {
    const w = world(), r = await w.ask(path);
    assert.equal(r.status, 200); assert.equal(r.headers.get('Location'), null); assert.equal(r.headers.get('Content-Length'), String(size)); assert.equal(w.counted, 1);
  }
});
test('a file fetched in pieces counts once, and a look at its size not at all', async () => {
  const w = world(), h = await w.ask(good, {}, 'HEAD');
  assert.equal(h.status, 200); assert.equal(h.headers.get('Content-Length'), String(size)); assert.equal(w.counted, 0);
  for (let i = 0; i < 66; i++) assert.equal((await w.ask(good, { Range: `bytes=${i * 1e6}-${i * 1e6 + 999999}` })).status, 206);
  assert.equal(w.counted, 1);
});
test('a remembered address that has run out is looked up again', async () => {
  const w = world({ answer: url => url === there ? new Response('x', { status: 206, headers: { 'Content-Length': '1', 'Content-Range': `bytes 9-9/${size}` } }) : new Response('', { status: 403 }) });
  w.notes.set('0.8.2', 'https://release-assets.githubusercontent.com/old');
  assert.equal((await w.ask(good, { Range: 'bytes=9-9' })).status, 206); assert.equal(w.counted, 1);
});
test('the release that the website offers has its addresses for the Store', () => {
  const now = readFileSync(new URL('../src/index.js', import.meta.url), 'utf8').match(/const RELEASED = '([\d.]+)'/)[1];
  assert.ok(Object.hasOwn(FILES, now), `Add ${now} to site/src/store.mjs: see "Each release" in docs/RELEASING.md`);
});
test('anything else is not passed on', async () => {
  for (const p of ['/download/9.9.9/MoleCam-setup.exe', '/download/0.8.2/other.exe', '/download/0.8.2/x86/MoleCam-setup.exe', '/', '/download/constructor/MoleCam-setup.exe']) assert.equal(await setup(at(p), () => assert.fail()), null, p);
});
test('a file of another size, from elsewhere, or none, is refused', async () => {
  for (const o of [{ answer: () => new Response('x', { headers: { 'Content-Length': '5' } }) }, { answer: () => new Response('', { status: 404 }) }, { answer: () => { throw new Error(); } }, { address: 'https://example.net/x' }, { address: null }])
    assert.equal((await world(o).ask(good)).status, 503);
});
