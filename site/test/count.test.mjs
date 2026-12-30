// The counted download button.  node --test site/test/count.test.mjs
import assert from 'node:assert/strict';
import test from 'node:test';
import { DatabaseSync } from 'node:sqlite';
import { clicked, count, link, wanted } from '../src/count.mjs';
const click = { 'Sec-Fetch-Site': 'same-origin', 'Sec-Fetch-Mode': 'navigate' };
const ask = (headers, method = 'GET') => clicked({ method, headers: { get: k => headers[k] ?? null } });
// The same calls as Cloudflare's database
const database = () => {
  const d = new DatabaseSync(':memory:');
  d.exec('CREATE TABLE counts (date TEXT NOT NULL, version TEXT NOT NULL, source TEXT NOT NULL, n INTEGER NOT NULL, PRIMARY KEY (date, version, source))');
  return { d, prepare: sql => ({ bind: (...v) => ({ run: async () => d.prepare(sql).run(...v) }) }) };
};
test('the address on the page is the one that is counted, and nothing else is', () => {
  assert.equal(wanted(link('0.8.2')), '0.8.2');
  for (const p of ['/get', '/get/', '/get/latest', '/get/0.8.2/x', '/get/../0.8.2', '/download/0.8.2/MoleCam-setup.exe']) assert.equal(wanted(p), null, p);
});
test('a click on the page counts; bots, other sites, looks and fetching ahead do not', () => {
  assert.equal(ask(click), true);
  assert.equal(ask({}), false);
  assert.equal(ask({ ...click, 'Sec-Fetch-Site': 'cross-site' }), false);
  assert.equal(ask({ ...click, 'Sec-Fetch-Site': 'none' }), false);
  assert.equal(ask({ ...click, 'Sec-Fetch-Mode': 'cors' }), false);
  assert.equal(ask({ ...click, 'Sec-Purpose': 'prefetch;prerender' }), false);
  assert.equal(ask(click, 'HEAD'), false);
});
test('clicks add up by day and version, and nothing else is kept', async () => {
  const db = database();
  for (const [v, at] of [['0.8.2', '2026-12-30T23:59:59Z'], ['0.8.2', '2026-12-30T10:00:00Z'], ['0.8.2', '2026-12-31T00:00:00Z'], ['1.0.0', '2026-12-31T00:00:00Z']]) await count(db, v, 'website', new Date(at));
  assert.deepEqual(db.d.prepare('SELECT * FROM counts ORDER BY date, version').all().map(r => Object.values(r)), [['2026-12-30', '0.8.2', 'website', 2], ['2026-12-31', '0.8.2', 'website', 1], ['2026-12-31', '1.0.0', 'website', 1]]);
});
test('a database that fails, or is missing, never stops the download', async () => {
  await count({ prepare() { throw new Error('down'); } }, '0.8.2', 'website');
  await count(undefined, '0.8.2', 'website');
});
