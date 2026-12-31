// molecam.fyi: serves public/, and puts the newest release's version and SHA-256 on the page once its signature has been checked.
import { post } from './contact.mjs';
import { clicked, count, link, wanted } from './count.mjs';
import { belongs, newest } from './release.mjs';
import { setup } from './store.mjs';

const RELEASES = 'https://github.com/molehome/MoleCam/releases';
const FRESH = 5 * 60, KEEP = 7 * 24 * 3600;  // seconds: when to look again, and how long to rely on an old answer

async function release(ctx) {
  // Give the key a new number when a release is withdrawn, or each place that remembers it offers it once more.
  const cache = caches.default, key = new Request('https://molecam.fyi/_release5');
  const kept = await cache.match(key).then(r => r?.json()).catch(() => null);
  const look = async () => {
    const found = await newest();
    if (found?.state === 'bad') console.error(`Release ${found.version} is not signed as it should be`);
    if (found) await cache.put(key, Response.json({ ...found, at: Date.now() }, { headers: { 'Cache-Control': `max-age=${KEEP}` } }));
    return found;
  };
  // An old good answer can wait: its SHA-256 was signed, so at worst it is a version behind. A bad one is looked at again first.
  if (!kept) return look();
  if (Date.now() - kept.at < FRESH * 1000) return kept;
  if (kept.state === 'bad') return await look() ?? kept;
  ctx.waitUntil(look());
  return kept;
}

const text = value => ({ element: e => { e.setInnerContent(value); } });
const show = { element: e => { e.removeAttribute('hidden'); } }, remove = { element: e => { e.remove(); } };
const RELEASED = '0.8.2';  // to go by if GitHub does not answer: at least this has been released
// While this is true the page offers no download, and says why (the parts marked data-held). While it is false, those are left out.
const HELD = false;
function fill(page, r) {
  const version = r?.version || RELEASED;
  page = new HTMLRewriter().on('[data-from], [data-until]', { element: e => {
    if (!belongs(version, e.getAttribute('data-from'), e.getAttribute('data-until'))) e.remove();
  } }).transform(page);
  if (HELD) return new HTMLRewriter().on('[data-held]', show).on('[data-get]', remove).on('[data-steps]', remove).transform(page);
  page = new HTMLRewriter().on('[data-held]', remove).transform(page);
  if (!r) return page;  // the page then sends people to GitHub, and asks them to come back before running it
  if (r.state !== 'good') return new HTMLRewriter().on('[data-warning]', show).on('[data-get]', remove).on('[data-check]', remove).transform(page);
  return new HTMLRewriter()
    .on('[data-download]', { element: e => { e.setAttribute('href', link(r.version)); } })
    .on('[data-version]', text(`Version ${r.version}, for`))
    .on('[data-file]', text(`Version ${r.version}, about ${Math.round(r.size / 1e6)} MB, from GitHub.`))
    .on('[data-wait]', remove)
    .on('[data-ready]', show)
    .on('[data-hash]', text(r.sha256))
    .on('[data-scan]', { element: e => { e.setAttribute('href', `https://www.virustotal.com/gui/file/${r.sha256.toLowerCase()}`); } })
    .transform(page);
}

// Puts what someone wrote back in the support form, with what was wrong. setInnerContent and setAttribute escape it.
function again(page, { v = {}, errors = {}, failed }) {
  const r = new HTMLRewriter().on('[data-failed]', { element: e => { e.removeAttribute('hidden'); e.setInnerContent(failed); } });
  for (const k of ['message', 'name', 'email']) r.on(`#${k}`, { element: e => {
    if (k === 'message') e.setInnerContent(`\n${v[k] ?? ''}`); else e.setAttribute('value', v[k] ?? '');
    if (errors[k]) { e.setAttribute('aria-invalid', 'true'); e.setAttribute('aria-describedby', `${k}-error`); }
  } }).on(`#${k}-error`, { element: e => { if (errors[k]) { e.removeAttribute('hidden'); e.setInnerContent(errors[k]); } } });
  return r.transform(page);
}

function secure(from, nonce, form = "'none'") {
  const r = new Response(from.body, from), h = r.headers;
  // The nonce is for the script that Cloudflare's bot check adds to the page.
  h.set('Content-Security-Policy', `default-src 'none'; script-src 'self' https://static.cloudflareinsights.com${nonce ? ` 'nonce-${nonce}'` : ''}; style-src 'self'; img-src 'self'; font-src 'self'; connect-src 'self' https://cloudflareinsights.com; frame-src 'self'; base-uri 'none'; form-action ${form}; frame-ancestors 'none'`);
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
    if (request.method === 'POST' && url.pathname === '/support' && url.hostname !== 'www.molecam.fyi') {
      const r = await post(request, env);
      if (r.sent) return secure(new Response(null, { status: 303, headers: { Location: '/sent' } }));
      const page = again(await env.ASSETS.fetch(new Request(url)), r);
      const answer = secure(new Response(page.body, { status: r.status, headers: page.headers }), null, "'self'");
      answer.headers.set('Cache-Control', 'no-store');
      answer.headers.delete('ETag');
      return answer;
    }
    if (request.method !== 'GET' && request.method !== 'HEAD') return secure(new Response('Not allowed', { status: 405, headers: { Allow: 'GET, HEAD' } }));
    if (url.hostname === 'www.molecam.fyi') return secure(new Response(null, { status: 301, headers: { Location: `https://molecam.fyi${url.pathname}${url.search}` } }));
    const program = await setup(request, { bucket: env.RELEASES, count: (v, source) => ctx.waitUntil(count(env.COUNTS, v, source)), wait: p => ctx.waitUntil(p) });
    if (program) return secure(program);
    const version = wanted(url.pathname);
    if (version) {
      // The button on the page. Only the release that the page offers now: anything else goes back to the page.
      const r = HELD ? null : await release(ctx), good = r?.state === 'good' && r.version === version;
      if (good && clicked(request)) ctx.waitUntil(count(env.COUNTS, version, 'website'));
      return secure(new Response(null, { status: 302, headers: { Location: good ? `${RELEASES}/download/v${version}/MoleCam-setup.exe` : '/', 'Cache-Control': 'no-store' } }));
    }
    if (url.pathname === '/.well-known/security.txt') {
      const until = new Date(Date.now() + 180 * 864e5).toISOString().slice(0, 10);
      return secure(new Response(`Contact: https://github.com/molehome/MoleCam/security/advisories/new\nExpires: ${until}T00:00:00Z\nPreferred-Languages: en\nCanonical: https://molecam.fyi/.well-known/security.txt\nPolicy: https://github.com/molehome/MoleCam/blob/main/SECURITY.md\n`, { headers: { 'Content-Type': 'text/plain; charset=utf-8' } }));
    }
    const nonce = btoa(String.fromCharCode(...crypto.getRandomValues(new Uint8Array(16))));
    if (['/privacy', '/support', '/sent'].includes(url.pathname)) {
      const page = secure(await env.ASSETS.fetch(new Request(url, { method: request.method })), nonce, url.pathname === '/support' ? "'self'" : "'none'");
      page.headers.set('Cache-Control', 'no-cache');
      page.headers.delete('ETag');
      return page;
    }
    if (url.pathname !== '/') return secure(await env.ASSETS.fetch(request));
    // Always the whole page: its text changes with each release, though the file does not.
    const [page, r] = await Promise.all([env.ASSETS.fetch(new Request(url, { method: 'GET' })), HELD ? null : release(ctx)]);
    const done = secure(fill(page, r), nonce);
    done.headers.set('Cache-Control', 'no-cache');
    done.headers.delete('ETag');
    return request.method === 'HEAD' ? new Response(null, done) : done;
  },
};
