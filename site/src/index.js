// molecam.fyi: serves public/, and puts the newest release's version, size and SHA-256 on the page.
const RELEASES = 'https://github.com/molehome/MoleCam/releases';
const FRESH = 5 * 60, KEEP = 7 * 24 * 3600;  // seconds: when to look again, and how long to rely on an old answer

// update.txt is the small file, made with every release, that MoleCam's own updater reads.
export function parse(text) {
  const all = Object.fromEntries(text.split(/\r?\n/).map(l => l.trim().split(' ')).filter(l => l.length === 2));
  if (!/^\d+\.\d+\.\d+$/.test(all.version) || all.file !== 'MoleCam-setup.exe' || !/^\d{6,10}$/.test(all.size) || !/^[0-9a-f]{64}$/i.test(all.sha256)) return null;
  return { version: all.version, size: Number(all.size), sha256: all.sha256.toUpperCase() };
}

async function release(ctx) {
  const cache = caches.default, key = new Request('https://molecam.fyi/_release');
  const kept = await cache.match(key).then(r => r?.json()).catch(() => null);
  const look = async () => {
    try {
      const r = await fetch(`${RELEASES}/latest/download/update.txt`, { headers: { 'User-Agent': 'molecam.fyi' }, signal: AbortSignal.timeout(4000) });
      const found = r.ok ? parse((await r.text()).slice(0, 2000)) : null;
      if (found) await cache.put(key, Response.json({ ...found, at: Date.now() }, { headers: { 'Cache-Control': `max-age=${KEEP}` } }));
      return found;
    } catch { return null; }
  };
  if (!kept) return look();
  if (Date.now() - kept.at > FRESH * 1000) ctx.waitUntil(look());
  return kept;
}

const text = value => ({ element: e => { e.setInnerContent(value); } });
function fill(page, r) {
  if (!r) return page;  // the page then sends people to GitHub's newest release instead
  const file = `${RELEASES}/download/v${r.version}/MoleCam-setup.exe`;
  return new HTMLRewriter()
    .on('[data-download]', { element: e => { e.setAttribute('href', file); } })
    .on('[data-version]', text(`Version ${r.version}, for`))
    .on('[data-file]', text(`Version ${r.version}, ${Math.round(r.size / 1e6)} MB, from GitHub.`))
    .on('[data-expect]', text('It must answer True.'))
    .on('[data-command]', text(`(Get-FileHash .\\MoleCam-setup.exe).Hash -eq '${r.sha256}'`))
    .transform(page);
}

function secure(from, nonce) {
  const r = new Response(from.body, from), h = r.headers;
  // The nonce is for the script that Cloudflare's bot check adds to the page.
  h.set('Content-Security-Policy', `default-src 'none'; script-src 'self'${nonce ? ` 'nonce-${nonce}'` : ''}; style-src 'self'; img-src 'self'; font-src 'self'; connect-src 'self'; frame-src 'self'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'`);
  h.set('X-Content-Type-Options', 'nosniff');
  h.set('X-Frame-Options', 'DENY');
  h.set('Referrer-Policy', 'strict-origin-when-cross-origin');
  h.set('Permissions-Policy', 'camera=(), microphone=(), geolocation=(), payment=(), usb=()');
  h.set('Cross-Origin-Opener-Policy', 'same-origin');
  return r;
}

export default {
  async fetch(request, env, ctx) {
    const url = new URL(request.url);
    if (request.method !== 'GET' && request.method !== 'HEAD') return secure(new Response('Not allowed', { status: 405, headers: { Allow: 'GET, HEAD' } }));
    if (url.hostname === 'www.molecam.fyi') return secure(new Response(null, { status: 301, headers: { Location: `https://molecam.fyi${url.pathname}${url.search}` } }));
    if (url.pathname === '/.well-known/security.txt') {
      const until = new Date(Date.now() + 180 * 864e5).toISOString().slice(0, 10);
      return secure(new Response(`Contact: https://github.com/molehome/MoleCam/security/advisories/new\nExpires: ${until}T00:00:00Z\nPreferred-Languages: en\nCanonical: https://molecam.fyi/.well-known/security.txt\nPolicy: https://github.com/molehome/MoleCam/blob/main/SECURITY.md\n`, { headers: { 'Content-Type': 'text/plain; charset=utf-8' } }));
    }
    if (url.pathname !== '/') return secure(await env.ASSETS.fetch(request));
    // Always the whole page: its text changes with each release, though the file does not.
    const [page, r] = await Promise.all([env.ASSETS.fetch(new Request(url, { method: 'GET' })), release(ctx)]);
    const done = secure(fill(page, r), btoa(String.fromCharCode(...crypto.getRandomValues(new Uint8Array(16)))));
    done.headers.set('Cache-Control', 'no-cache');
    done.headers.delete('ETag');
    return request.method === 'HEAD' ? new Response(null, done) : done;
  },
};
