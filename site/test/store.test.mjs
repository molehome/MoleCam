// The Store's copy of the setup program.  node --test site/test/store.test.mjs
import assert from 'node:assert/strict';
import test from 'node:test';
import { readFileSync } from 'node:fs';
import { FILES, piece, setup, who } from '../src/store.mjs';
const at = (path, init) => new Request(`https://molecam.fyi${path}`, init), size = FILES['0.8.2'].size;
const good = '/download/0.8.2/MoleCam-setup.exe', arm = '/download/0.8.2/arm64/MoleCam-setup.exe', there = 'https://release-assets.githubusercontent.com/file';
// A pretend GitHub that notes how often it would count a download, and a pretend memory
const world = ({ answer, address = there, bucket } = {}) => {
  const w = { counted: 0, asked: [], notes: new Map(), sources: [], work: [] };
  w.kept = { get: async v => w.notes.get(v), put: async (v, a) => { w.notes.set(v, a); } };
  w.get = async (url, { headers = {} } = {}) => {
    w.asked.push(url);
    if (url.startsWith('https://github.com/')) { w.counted++; return new Response(null, { status: 302, headers: address ? { Location: address } : {} }); }
    if (answer) return answer(url);
    const m = headers.Range?.match(/^bytes=(\d*)-(\d*)$/);
    return m ? new Response('x', { status: 206, headers: { 'Content-Length': '1', 'Content-Range': `bytes ${m[1] || 0}-${m[2] || size - 1}/${size}` } }) : new Response('x', { headers: { 'Content-Length': String(size) } });
  };
  w.ask = (path, headers, method = 'GET') => setup(at(path, { headers, method }), { bucket, count: (v, s) => w.sources.push(`${v} ${s}`), wait: p => w.work.push(p) }, w.get, w.kept);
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
  for (const p of ['/download/9.9.9/MoleCam-setup.exe', '/download/0.8.2/other.exe', '/download/0.8.2/x86/MoleCam-setup.exe', '/', '/download/constructor/MoleCam-setup.exe']) assert.equal(await setup(at(p), {}, () => assert.fail()), null, p);
});
test('a file of another size, from elsewhere, or none, is refused', async () => {
  for (const o of [{ answer: () => new Response('x', { headers: { 'Content-Length': '5' } }) }, { answer: () => new Response('', { status: 404 }) }, { answer: () => { throw new Error(); } }, { address: 'https://example.net/x' }, { address: null }])
    assert.equal((await world(o).ask(good)).status, 503);
});

// A pretend R2. full: it has the file already
const store = full => ({ puts: [], has: !!full,
  async get(name, { range } = {}) { assert.equal(name, '0.8.2/MoleCam-setup.exe'); return this.has ? { size, body: new Response(range ? `${range.offset}+${range.length}` : 'all').body } : null; },
  async put(name, body, { sha256 }) { this.puts.push([name, sha256]); this.has = true; },
});
const DO = { 'User-Agent': 'Microsoft-Delivery-Optimization/10.1' }, FF = { 'User-Agent': 'Mozilla/5.0 (Windows NT 6.2; WOW64; rv:19.0) Gecko/20100101 Firefox/19.0' };
test('the first request comes from GitHub and makes our copy, and the next never asks GitHub', async () => {
  const bucket = store(), w = world({ bucket });
  assert.equal((await w.ask(good, DO)).status, 200); await Promise.all(w.work);
  assert.deepEqual(bucket.puts, [['0.8.2/MoleCam-setup.exe', FILES['0.8.2'].sha256]]);
  assert.equal(w.counted, 1); assert.deepEqual(w.sources, []);  // GitHub counted it, so we do not
  const n = w.asked.length;
  for (const path of [good, arm]) assert.equal(await (await w.ask(path, DO)).text(), 'all');
  assert.equal(w.asked.length, n); assert.deepEqual(w.sources, ['0.8.2 store', '0.8.2 store']);
});
test('our copy answers just as GitHub\u2019s did: whole, in pieces, and for a piece that is not there', async () => {
  const ours = world({ bucket: store(true) }), theirs = world(), heads = r => [r.status, ...['Content-Length', 'Content-Range', 'Accept-Ranges', 'ETag', 'Content-Type', 'Content-Disposition', 'Cache-Control', 'Location'].map(h => r.headers.get(h))];
  assert.deepEqual(heads(await ours.ask(good)), heads(await theirs.ask(good)));
  assert.deepEqual(heads(await ours.ask(good, {}, 'HEAD')), heads(await theirs.ask(good, {}, 'HEAD')));
  const r = await ours.ask(good, { Range: 'bytes=0-1048575' });
  assert.deepEqual([r.status, r.headers.get('Content-Length'), r.headers.get('Content-Range'), await r.text()], [206, '1048576', `bytes 0-1048575/${size}`, '0+1048576']);
  const none = await ours.ask(good, { Range: `bytes=${size}-` });
  assert.deepEqual([none.status, none.headers.get('Content-Range')], [416, `bytes */${size}`]);
  assert.equal((await ours.ask(good, { Range: 'bytes=5-9', 'If-Range': '"other"' })).status, 200);
});
test('pieces are worked out as the standard says', () => {
  for (const [range, want] of [['bytes=0-9', [0, 10]], ['bytes=90-', [90, 10]], ['bytes=95-500', [95, 5]], ['bytes=-10', [90, 10]], ['bytes=-500', [0, 100]]]) assert.deepEqual(Object.values(piece(range, 100)), want, range);
  for (const range of [null, 'bytes=-', 'bytes=9-5', 'bytes=0-1,5-6', 'lines=1-2']) assert.equal(piece(range, 100), null, range);
  for (const range of ['bytes=100-', 'bytes=-0']) assert.equal(piece(range, 100), false, range);
});
test('only the start of a file counts, the checker apart, and our own tests not at all', async () => {
  const w = world({ bucket: store(true) });
  for (let i = 0; i < 63; i++) await w.ask(good, { ...DO, Range: `bytes=${i * 1048576}-${(i + 1) * 1048576 - 1}` });
  await w.ask(good, { ...DO, Range: 'bytes=0-0' }); await w.ask(good, DO, 'HEAD'); await w.ask(good, { 'User-Agent': 'curl/8.5.0' });
  await w.ask(arm, FF);
  assert.deepEqual(w.sources, ['0.8.2 store', '0.8.2 checker']);
  assert.deepEqual([undefined, '', 'Mozilla/5.0 Firefox/190.0'].map(who), ['store', 'store', 'store']);
});
test('if R2 fails, or has another file, GitHub\u2019s is passed on and nothing is copied', async () => {
  for (const bucket of [undefined, { get() { throw new Error('down'); } }, { get: async () => ({ size: 5, body: null }) }]) {
    const w = world({ bucket });
    assert.equal((await w.ask(good, DO)).status, 200); assert.equal(w.counted, 1); assert.deepEqual([w.work.length, w.sources.length], [0, 0]);
  }
});
test('a copy that R2 refuses does not matter to the download', async () => {
  const bucket = { get: async () => null, put: async () => { throw new Error('wrong SHA-256'); } }, w = world({ bucket });
  assert.equal((await w.ask(good, DO)).status, 200); await Promise.all(w.work);
});
