// The setup program for the Microsoft Store, which refuses an address that redirects, as GitHub's do. It comes from our own copy of GitHub's file,
// in the private R2 bucket molecam-releases. The first request for a version makes that copy. Until it is there, or if R2 fails, GitHub's is passed on.
// The file at an address must never change once it is submitted, so each version is listed here with its size, and a file of another size is not sent.
export const FILES = {
  '0.8.2': { size: 65942744, sha256: '2c91ac3a30e14ad12200281e33c98a4626542da7a645e064231deaf4eda93bf3' },
};
// One file is for both kinds of processor, but the Store wants a different address for each: the plain one is x64's.
const PATH = /^\/download\/(\d+\.\d+\.\d+)\/(?:arm64\/)?MoleCam-setup\.exe$/;

const NAME = version => `${version}/MoleCam-setup.exe`;

// Who is asking, by the name the browser gives, which is not kept. Microsoft's checker calls itself a Firefox from 2013, and curl is our own testing.
export const who = agent => /Firefox\/19\.0$/.test(agent ?? '') ? 'checker' : /^curl\//.test(agent ?? '') ? null : 'store';

// The one piece that was asked for: { offset, length }. null: all of it, as for anything we do not understand. false: there is no such piece.
export function piece(range, size) {
  const m = range?.match(/^bytes=(\d*)-(\d*)$/);
  if (!m || !(m[1] || m[2])) return null;
  if (!m[1]) { const length = Math.min(Number(m[2]), size); return length ? { offset: size - length, length } : false; }
  const offset = Number(m[1]), end = m[2] ? Math.min(Number(m[2]), size - 1) : size - 1;
  if (m[2] && Number(m[2]) < offset) return null;
  return offset < size ? { offset, length: end - offset + 1 } : false;
}

// R2 refuses the copy unless its SHA-256 is the one listed above, so a wrong file is never kept.
async function copy(bucket, version, file, address, get) {
  try {
    const r = await get(address, { redirect: 'manual' });
    if (r.status !== 200 || Number(r.headers.get('Content-Length')) !== file.size) { await r.body?.cancel(); throw new Error(`GitHub answered ${r.status}`); }
    await bucket.put(NAME(version), r.body, { sha256: file.sha256 });
  } catch (e) { console.error(`${version} not copied: ${e.message}`); }
}

// GitHub counts each request to a release's address as a whole download: a look at the size, and every piece when Windows fetches the file in pieces
// (tried on 30 December 2026). The owner's dashboards read that count. So only the start of a file asks GitHub. That gives an address in GitHub's
// storage, good for half an hour, which is remembered for the other pieces: asking there is not counted. A look at the size asks nobody.
const KEEP = 20 * 60, STORAGE = /^https:\/\/[a-z-]+\.githubusercontent\.com\//;
const memory = {
  key: version => new Request(`https://molecam.fyi/_storage/${version}`),
  async get(version) { return (await caches.default.match(this.key(version)))?.text(); },
  put(version, address) { return caches.default.put(this.key(version), new Response(address, { headers: { 'Cache-Control': `max-age=${KEEP}` } })); },
};

// bucket: the copies. count(version, source) adds one. wait: finish this after the answer has gone.
export async function setup(request, { bucket, count = () => {}, wait = () => {} } = {}, get = fetch, kept = memory) {
  const version = new URL(request.url).pathname.match(PATH)?.[1], file = Object.hasOwn(FILES, version) ? FILES[version] : null;
  if (!file) return null;
  const etag = `"${file.sha256}"`, same = { 'Accept-Ranges': 'bytes', ETag: etag, 'Cache-Control': 'no-store', 'Content-Type': 'application/octet-stream', 'Content-Disposition': 'attachment; filename="MoleCam-setup.exe"' };
  if (request.method === 'HEAD') return new Response(null, { headers: { ...same, 'Content-Length': String(file.size) } });
  let range = request.headers.get('Range');
  if (range && request.headers.has('If-Range') && request.headers.get('If-Range') !== etag) range = null;
  const want = piece(range, file.size);
  if (want === false) return new Response(null, { status: 416, headers: { 'Content-Range': `bytes */${file.size}` } });
  let missing = false;
  try {
    const o = await bucket.get(NAME(version), want ? { range: want } : {});
    if (o && o.size !== file.size) { await o.body?.cancel(); throw new Error('wrong size'); }
    if (o) {
      // A download counts once, at its start. A peek at the first few bytes is not a start. What GitHub answers below is in GitHub's own count instead.
      const source = who(request.headers.get('User-Agent'));
      if (source && (!want || (want.offset === 0 && want.length >= 1024))) count(version, source);
      if (!want) return new Response(o.body, { headers: { ...same, 'Content-Length': String(file.size) } });
      return new Response(o.body, { status: 206, headers: { ...same, 'Content-Length': String(want.length), 'Content-Range': `bytes ${want.offset}-${want.offset + want.length - 1}/${file.size}` } });
    }
    missing = true;
  } catch (e) { console.error(`${version} not read from R2: ${e.message}`); }  // the download matters more
  const later = !!range && !/^bytes=0+-/.test(range);
  const counted = async () => {
    const r = await get(`https://github.com/molehome/MoleCam/releases/download/v${version}/MoleCam-setup.exe`, { redirect: 'manual' });
    const address = r.headers.get('Location');
    await r.body?.cancel();
    if (!STORAGE.test(address ?? '')) return null;
    await kept.put(version, address).catch(() => {});
    return address;
  };
  const from = address => get(address, { headers: range ? { Range: range } : {}, redirect: 'manual' });
  let r = null;
  try {
    const known = later && await kept.get(version).catch(() => null);
    if (known) { r = await from(known); if (![200, 206, 416].includes(r.status)) { await r.body?.cancel(); r = null; } }
    if (!r) { const address = await counted(); r = address && await from(address); if (address && missing) wait(copy(bucket, version, file, address, get)); }
  } catch { r = null; }
  if (r?.status === 416) return new Response(null, { status: 416, headers: { 'Content-Range': `bytes */${file.size}` } });
  const part = r?.status === 206, total = Number(part ? r.headers.get('Content-Range')?.split('/')[1] : r?.headers.get('Content-Length'));
  if (!(r?.status === 200 || part) || total !== file.size) {
    await r?.body?.cancel();
    return new Response('The download is not available just now. Please try again in a few minutes.', { status: 503, headers: { 'Retry-After': '120', 'Cache-Control': 'no-store' } });
  }
  const headers = { ...same, 'Content-Length': r.headers.get('Content-Length') };
  if (part) headers['Content-Range'] = r.headers.get('Content-Range');
  return new Response(r.body, { status: r.status, headers });
}
