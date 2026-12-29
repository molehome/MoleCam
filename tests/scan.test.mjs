// tools/release/scan.mjs against a pretend VirusTotal and a pretend clock. Nothing here goes to the real one.
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { GAP, scan, table } from '../tools/release/scan.mjs';

const clean = (n = 60) => Object.fromEntries(['Microsoft', ...Array.from({ length: n - 1 }, (_, i) => `S${i}`)].map(k => [k, { category: 'undetected', result: null }]));
const file = (name, size = 10) => ({ name, bytes: Buffer.alloc(size), hash: name.padEnd(64, '0') });
const json = (status, body) => new Response(JSON.stringify(body), { status });

function pretend(answer, takes = 0) {
    const calls = [];
    let time = 1_800_000_000_000;
    return { calls, now: () => time, options: {
        key: 'secret-key', now: () => time, wait: async ms => { time += ms; }, say: () => {},
        fetch: async (url, options = {}) => {
            calls.push({ at: time, url: String(url), method: options.method ?? 'GET', headers: options.headers });
            time += takes;
            return answer(String(url), options, calls, time);
        } } };
}
function calm(calls) {
    for (let i = 1; i < calls.length; i++) assert.ok(calls[i].at - calls[i - 1].at >= GAP, 'two calls too close');
}

test('finished reports are only read', async () => {
    const vt = pretend(() => json(200, { data: { attributes: { last_analysis_results: clean() } } }));
    const done = await scan([file('a'), file('b')], vt.options);
    assert.deepEqual(vt.calls.map(c => c.method), ['GET', 'GET']);
    calm(vt.calls);
    const { text, good } = table(done);
    assert.ok(good);
    assert.match(text, /All 2 files clean/);
});

test('missing files are given to it, big ones at an address of their own, and slow calls still leave a gap', async () => {
    const vt = pretend((url, { method }) => {
        if (method === 'POST') return json(200, { data: { type: 'analysis', id: 'scan==' } });
        if (url.endsWith('/upload_url')) return json(200, { data: 'http://www.virustotal.com/_ah/upload/x' });
        if (url.includes('/analyses/')) return json(200, { data: { attributes: { status: 'completed', results: clean() } } });
        return json(404, { error: { code: 'NotFoundError' } });
    }, 50_000);
    const done = await scan([file('small'), file('big', 33 * 1024 * 1024)], vt.options);
    assert.ok(table(done).good);
    assert.deepEqual(vt.calls.filter(c => c.method === 'POST').map(c => c.url), ['https://www.virustotal.com/api/v3/files', 'https://www.virustotal.com/_ah/upload/x']);
    for (let i = 1; i < vt.calls.length; i++) assert.ok(vt.calls[i].at - vt.calls[i - 1].at >= 50_000 + GAP);
});

test('the key goes nowhere but VirusTotal', async () => {
    for (const bad of ['https://example.com/x', 'https://notvirustotal.com/x', 'https://virustotal.com.example.com/x']) {
        const vt = pretend(url => url.endsWith('/upload_url') ? json(200, { data: bad }) : json(404, {}));
        const done = await scan([file('big', 33 * 1024 * 1024)], vt.options);
        assert.match(done.stopped, /not VirusTotal/);
        assert.ok(vt.calls.every(c => new URL(c.url).hostname === 'www.virustotal.com'));
        assert.ok(!table(done).good);
        assert.ok(!table(done).text.includes('secret-key'));
    }
});

test('an empty report is not a clean one: it asks for a new scan', async () => {
    let looks = 0;
    const vt = pretend((url, { method }) => method === 'POST' ? json(200, { data: { id: 'x' } })
        : url.includes('/analyses/') ? json(200, { data: { attributes: { status: looks++ < 2 ? 'queued' : 'completed', results: clean() } } })
        : json(200, { data: { attributes: { last_analysis_results: {}, last_submission_date: 1 } } }));
    const done = await scan([file('a')], vt.options);
    assert.ok(vt.calls[1].url.endsWith('/analyse'));
    assert.equal(vt.calls.length, 5);
    assert.ok(table(done).good);
    calm(vt.calls);
});

test('a file given to it lately is waited for, not queued twice', async () => {
    let looks = 0;
    const vt = pretend((url, options, calls, time) => json(200, { data: { attributes: { last_analysis_results: looks++ ? clean() : {}, last_submission_date: time / 1000 - 60 } } }));
    const done = await scan([file('a')], vt.options);
    assert.ok(vt.calls.every(c => c.method === 'GET'));
    assert.ok(vt.calls[1].at - vt.calls[0].at >= 300_000);
    assert.ok(table(done).good);
});

test('a flag, too few scanners, or silence from Microsoft is not good', async () => {
    for (const [results, words] of [
        [{ ...clean(), Bad: { category: 'malicious', result: 'Wacapew|<b>' } }, /1 of 1 files flagged/],
        [{ ...clean(), Microsoft: { category: 'timeout' } }, /Not a full answer/],
        [clean(5), /Not a full answer/], [{}, /Not a full answer/],
    ]) {
        const vt = pretend((url, { method }) => method === 'POST' ? json(200, { data: { id: 'x' } })
            : json(200, { data: { attributes: { status: 'completed', results, last_analysis_results: results } } }));
        const { text, good } = table(await scan([file('a')], vt.options));
        assert.ok(!good);
        assert.match(text, words);
        assert.ok(!text.includes('<b>'));
    }
});

test('told to slow down, it waits longer each time and then stops', async () => {
    const vt = pretend(() => json(429, { error: { code: 'QuotaExceededError' } }));
    const done = await scan([file('a'), file('b')], vt.options);
    assert.equal(vt.calls.length, 3);
    assert.ok(vt.calls[1].at - vt.calls[0].at >= 180_000);
    assert.ok(vt.calls[2].at - vt.calls[1].at >= 300_000);
    assert.match(done.stopped, /429/);
    assert.ok(!table(done).good);
});

test('scans that never finish are given up', async () => {
    const vt = pretend((url, { method }) => method === 'POST' ? json(200, { data: { id: 'x' } })
        : url.includes('/analyses/') ? json(200, { data: { attributes: { status: 'queued' } } }) : json(404, {}));
    const done = await scan(Array.from({ length: 7 }, (_, i) => file(`f${i}`)), vt.options);
    assert.match(done.stopped, /not finished/);
    assert.ok(vt.calls.length < 130, `${vt.calls.length} calls`);
    calm(vt.calls);
});

test('a flag that is an hour old is looked at again, and a new one is not', async () => {
    const flagged = { ...clean(), Microsoft: { category: 'malicious', result: 'X!ml' } };
    for (const [minutes, asks] of [[90, 1], [10, 0]]) {
        const vt = pretend((url, { method }, calls, time) => method === 'POST' ? json(200, { data: { id: 'x' } })
            : url.includes('/analyses/') ? json(200, { data: { attributes: { status: 'completed', results: clean() } } })
            : json(200, { data: { attributes: { last_analysis_results: flagged, last_analysis_date: time / 1000 - minutes * 60, last_submission_date: time / 1000 - 60 } } }));
        const { good } = table(await scan([file('a')], vt.options));
        assert.equal(vt.calls.filter(c => c.method === 'POST').length, asks);
        assert.equal(good, asks === 1);
        calm(vt.calls);
    }
});

test('a flag stays when the new scan does not finish', async () => {
    const flagged = { ...clean(), Microsoft: { category: 'malicious', result: 'X!ml' } };
    const vt = pretend((url, { method }) => method === 'POST' ? json(200, { data: { id: 'x' } })
        : url.includes('/analyses/') ? json(200, { data: { attributes: { status: 'queued' } } })
        : json(200, { data: { attributes: { last_analysis_results: flagged, last_analysis_date: 1 } } }));
    const { text, good } = table(await scan([file('a')], vt.options));
    assert.ok(!good);
    assert.match(text, /1 of 1 files flagged/);
});
