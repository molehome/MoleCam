// Asks VirusTotal what it makes of the signed files of a release, and writes one table. See docs/RELEASING.md.
//   node tools/release/scan.mjs FOLDER      with the key in VT_API_KEY
// It only gives VirusTotal files that are public already. Fails if a scanner objects, or if there is not a full answer for every file.
//
// The free key allows 4 calls a minute and 500 a day. This stays well inside both. Every call goes
// through one queue with 20 seconds between them, it looks before it asks for work, and it gives up instead of pressing on.
import { createHash } from 'node:crypto';
import { appendFileSync, readFileSync, readdirSync } from 'node:fs';
import { basename, join } from 'node:path';
import { pathToFileURL } from 'node:url';

const API = 'https://www.virustotal.com/api/v3';
const MINUTE = 60_000;
export const GAP = 20_000;           // between calls: 3 a minute, of the 4 allowed
export const MOST = 200;             // calls in one run, of the 500 allowed in a day
const ROUND = 3 * MINUTE;            // between looks at the same scan
const LONGEST = 45 * MINUTE;         // to wait for the scans altogether
const OLD = 60 * MINUTE;             // a report with a flag in it is asked for again after this
const RECENT = 30 * MINUTE;          // a file given to VirusTotal this lately may still be in its queue
const BIG = 32 * 1024 * 1024;        // above this, VirusTotal wants the file at an address of its own
export const ENOUGH = 40;            // scanners that must have given a verdict. About 55 to 70 usually do

const sleep = ms => new Promise(done => setTimeout(done, ms));

export function read(results) {
    const all = Object.entries(results ?? {});
    const named = (...kinds) => all.filter(([, r]) => kinds.includes(r.category)).map(([name]) => name).sort();
    const flagged = all.filter(([, r]) => ['malicious', 'suspicious'].includes(r.category))
        .map(([name, r]) => `${name}: ${r.result ?? r.category}`).sort();
    const verdicts = flagged.length + named('undetected', 'harmless').length;
    const microsoft = results?.Microsoft?.category;
    const answered = ['undetected', 'harmless', 'malicious', 'suspicious'].includes(microsoft);
    return { flagged, verdicts, microsoft: answered ? results.Microsoft.result ?? microsoft : 'no answer', late: named('timeout', 'confirmed-timeout'),
             full: verdicts >= ENOUGH && answered };
}

export async function scan(files, { key, fetch = globalThis.fetch, wait = sleep, now = Date.now, say = console.log }) {
    let last = -Infinity, calls = 0;
    async function call(what, url, options = {}, again = 2) {
        if (calls >= MOST) throw new Error(`Stopped after ${MOST} calls, to leave VirusTotal alone`);
        const early = last + GAP - now();
        if (early > 0) await wait(early);
        last = now();
        calls++;
        let answer;
        try {
            answer = await fetch(url, { ...options, headers: { 'x-apikey': key, accept: 'application/json' }, redirect: 'manual' });
        } catch {
            // Not what went wrong: it could hold the address of an upload. An upload is not repeated blindly, because it may have arrived
            if (options.method === 'POST' || !again) throw new Error(`${what}: no answer from VirusTotal`);
            await wait(2 * MINUTE);
            return call(what, url, options, again - 1);
        } finally {
            last = now();  // counted from the end, so a long upload is not followed at once by another call
        }
        if (answer.status === 404) return null;
        const body = await answer.json().catch(() => ({}));
        if (answer.ok) return body.data;
        const code = String(body.error?.code ?? '').replace(/[^A-Za-z]/g, '');
        if (again && (answer.status === 429 || (answer.status >= 500 && options.method !== 'POST'))) {
            say(`${what}: VirusTotal says ${answer.status} ${code}. Waiting`);
            await wait((4 - again) * 2 * MINUTE - MINUTE);
            return call(what, url, options, again - 1);
        }
        throw new Error(`${what}: VirusTotal says ${answer.status} ${code}`);
    }
    const look = file => call(`Looking for ${file.name}`, `${API}/files/${file.hash}`);

    async function upload(file) {
        let to = `${API}/files`;
        if (file.bytes.length > BIG) {
            const given = new URL(await call(`An address for ${file.name}`, `${API}/files/upload_url`));
            given.protocol = 'https:';
            // The key goes with the file, so only to VirusTotal
            if (given.hostname !== 'virustotal.com' && !given.hostname.endsWith('.virustotal.com')) throw new Error(`${file.name}: not VirusTotal's address`);
            to = given.href;
        }
        const form = new FormData();
        form.append('file', new Blob([file.bytes]), file.name);
        return call(`Giving it ${file.name}`, to, { method: 'POST', body: form });
    }

    const rows = files.map(file => ({ file, ...read(null) }));
    const settle = (row, results) => { Object.assign(row, read(results)); return row.full; };
    const waiting = [], young = [];
    const ask = async (row, known) => {
        const made = known ? await call(`A new scan of ${row.file.name}`, `${API}/files/${row.file.hash}/analyse`, { method: 'POST' })
                           : await upload(row.file);
        if (!made?.id) throw new Error(`${row.file.name}: VirusTotal did not start a scan`);
        row.scan = made.id;
        waiting.push(row);
        say(`${row.file.name}: ${known ? 'asked for a new scan' : 'given to VirusTotal'}`);
    };

    let stopped;
    try {
        const todo = [];
        for (const row of rows) {
            const found = await look(row.file);
            const full = found && settle(row, found.attributes.last_analysis_results);
            // A flag may have been put right since: scanners do not go back and change old reports
            const stale = full && row.flagged.length && now() - (found.attributes.last_analysis_date ?? 0) * 1000 > OLD;
            if (full && !stale) say(`${row.file.name}: it has a report`);
            else if (stale) todo.push([row, true]);
            else if (found && now() - (found.attributes.last_submission_date ?? 0) * 1000 < RECENT) young.push(row);
            else todo.push([row, !!found]);
        }
        for (const [row, known] of todo) await ask(row, known);
        if (young.length) {  // somebody has just given it these. Do not put them in the queue twice
            say(`Waiting for ${young.map(r => r.file.name).join(', ')}: given to VirusTotal not long ago`);
            await wait(5 * MINUTE);
            for (const row of young) {
                const found = await look(row.file);
                if (!settle(row, found?.attributes.last_analysis_results)) await ask(row, !!found);
            }
        }
        const until = now() + LONGEST;
        while (waiting.length && now() < until) {
            await wait(ROUND);
            for (const row of [...waiting]) {
                const found = await call(`The scan of ${row.file.name}`, `${API}/analyses/${encodeURIComponent(row.scan)}`);
                if (found?.attributes.status !== 'completed') continue;
                settle(row, found.attributes.results);
                waiting.splice(waiting.indexOf(row), 1);
                say(`${row.file.name}: scanned`);
            }
        }
        if (waiting.length) stopped = 'Some scans were not finished in time. Run this again later: it only asks for what is missing.';
    } catch (error) {
        stopped = error.message;
    }
    return { rows, stopped, calls };
}

export function table({ rows, stopped, calls }) {
    const safe = text => String(text).replace(/[|`<>\[\]\\\r\n]/g, ' ').slice(0, 200);
    const flagged = rows.filter(r => r.flagged.length), missing = rows.filter(r => !r.full);
    const verdict = flagged.length ? `**${flagged.length} of ${rows.length} files flagged.** Do not make this release the latest yet.`
        : missing.length ? `**Not a full answer yet for ${missing.length} of ${rows.length} files.** None flagged so far.`
        : `**All ${rows.length} files clean.**`;
    const lines = [verdict, '', '| File | Flagged | Microsoft | Ran out of time |', '|---|---|---|---|'];
    for (const r of rows) {
        const score = r.verdicts ? `${r.flagged.length} of ${r.verdicts}` : 'no result';
        lines.push(`| [${safe(r.file.name)}](https://www.virustotal.com/gui/file/${r.file.hash}) | ${score}${r.flagged.length ? `: ${r.flagged.map(safe).join('; ')}` : ''} | `
            + `${safe(r.microsoft)} | ${r.late.map(safe).join(', ') || 'none'} |`);
    }
    if (stopped) lines.push('', safe(stopped));
    lines.push('', `${calls} calls to VirusTotal. A clean report is not a promise: scanners change their minds, and Defender on a PC can differ.`);
    return { text: lines.join('\n'), good: !flagged.length && !missing.length };
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
    const key = (process.env.VT_API_KEY ?? '').trim();
    if (!/^[0-9a-f]{64}$/i.test(key)) {
        console.error(key ? 'VT_API_KEY does not look like a VirusTotal key' : 'There is no VT_API_KEY');
        process.exit(1);
    }
    const folder = process.argv[2];
    const files = readdirSync(folder).filter(n => /\.(exe|dll)$/i.test(n)).sort().map(name => {
        const bytes = readFileSync(join(folder, name));
        return { name: basename(name), bytes, hash: createHash('sha256').update(bytes).digest('hex') };
    });
    if (files.length !== 7) throw new Error(`${files.length} files, not 7`);
    const { text, good } = table(await scan(files, { key }));
    console.log(text);
    if (process.env.GITHUB_STEP_SUMMARY) appendFileSync(process.env.GITHUB_STEP_SUMMARY, text + '\n');
    process.exitCode = good ? 0 : 1;
}
