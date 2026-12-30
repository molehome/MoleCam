// The Store's copy of the setup program.  node --test site/test/store.test.mjs
import assert from 'node:assert/strict';
import test from 'node:test';
import { readFileSync } from 'node:fs';
import { FILES, setup } from '../src/store.mjs';
const at = (path, init) => new Request(`https://molecam.fyi${path}`, init), size = FILES['0.8.2'].size, good = '/download/0.8.2/MoleCam-setup.exe';
const github = (status, headers) => async () => new Response('x', { status, headers });
test('a listed version is passed on, without a redirect', async () => {
  const r = await setup(at(good), github(200, { 'Content-Length': String(size) }));
  assert.equal(r.status, 200); assert.equal(r.headers.get('Location'), null); assert.equal(r.headers.get('Content-Length'), String(size));
});
test('ARM has an address of its own, for the same file', async () => {
  const asked = [], get = async address => { asked.push(address); return new Response('x', { headers: { 'Content-Length': String(size) } }); };
  assert.equal((await setup(at('/download/0.8.2/arm64/MoleCam-setup.exe'), get)).status, 200); await setup(at(good), get);
  assert.equal(asked[0], asked[1]);
});
test('the release that the website offers has its addresses for the Store', () => {
  const now = readFileSync(new URL('../src/index.js', import.meta.url), 'utf8').match(/const RELEASED = '([\d.]+)'/)[1];
  assert.ok(Object.hasOwn(FILES, now), `Add ${now} to site/src/store.mjs: see "Each release" in docs/RELEASING.md`);
});
test('anything else is not', async () => { for (const p of ['/download/9.9.9/MoleCam-setup.exe', '/download/0.8.2/other.exe', '/download/0.8.2/x86/MoleCam-setup.exe', '/', '/download/constructor/MoleCam-setup.exe']) assert.equal(await setup(at(p), () => assert.fail()), null, p); });
test('a file of another size, or none, is refused', async () => {
  assert.equal((await setup(at(good), github(200, { 'Content-Length': '5' }))).status, 503);
  assert.equal((await setup(at(good), github(404, {}))).status, 503);
  assert.equal((await setup(at(good), async () => { throw new Error(); })).status, 503);
});
test('part of the file can be asked for', async () => {
  const r = await setup(at(good, { headers: { Range: 'bytes=0-0' } }), github(206, { 'Content-Length': '1', 'Content-Range': `bytes 0-0/${size}` }));
  assert.equal(r.status, 206); assert.equal(r.headers.get('Content-Range'), `bytes 0-0/${size}`);
});
