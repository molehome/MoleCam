// The setup program for the Microsoft Store, which refuses an address that redirects, as GitHub's do. It is passed on from GitHub as it is.
// The file at an address must never change once it is submitted, so each version is listed here with its size, and a file of another size is not sent.
export const FILES = {
  '0.8.2': { size: 65942744, sha256: '2c91ac3a30e14ad12200281e33c98a4626542da7a645e064231deaf4eda93bf3' },
};
// One file is for both kinds of processor, but the Store wants a different address for each: the plain one is x64's.
const PATH = /^\/download\/(\d+\.\d+\.\d+)\/(?:arm64\/)?MoleCam-setup\.exe$/;

export async function setup(request, get = fetch) {
  const version = new URL(request.url).pathname.match(PATH)?.[1], file = Object.hasOwn(FILES, version) ? FILES[version] : null;
  if (!file) return null;
  const range = request.headers.get('Range'), etag = `"${file.sha256}"`;
  const ask = range && (!request.headers.has('If-Range') || request.headers.get('If-Range') === etag) ? { Range: range } : {};
  const r = await get(`https://github.com/molehome/MoleCam/releases/download/v${version}/MoleCam-setup.exe`, { method: request.method, headers: ask, redirect: 'follow' }).catch(() => null);
  if (r?.status === 416) return new Response(null, { status: 416, headers: { 'Content-Range': `bytes */${file.size}` } });
  const part = r?.status === 206, total = Number(part ? r.headers.get('Content-Range')?.split('/')[1] : r?.headers.get('Content-Length'));
  if (!(r?.status === 200 || part) || total !== file.size) {
    await r?.body?.cancel();
    return new Response('The download is not available just now. Please try again in a few minutes.', { status: 503, headers: { 'Retry-After': '120', 'Cache-Control': 'no-store' } });
  }
  const headers = { 'Content-Type': 'application/octet-stream', 'Content-Disposition': 'attachment; filename="MoleCam-setup.exe"', 'Content-Length': r.headers.get('Content-Length'), 'Accept-Ranges': 'bytes', ETag: etag, 'Cache-Control': 'no-store' };
  if (part) headers['Content-Range'] = r.headers.get('Content-Range');
  return new Response(r.body, { status: r.status, headers });
}
