// Finds the newest release and checks molehome's signature on it, as MoleCam itself does before it installs one (update/main.cpp).
// Nothing on GitHub's page is believed: someone able to edit a release could change the setup program and its notes together.
const RELEASES = 'https://github.com/molehome/MoleCam/releases';
export const KEY = '1c1ff4e27f9823cdf33c5573d4c1c3c4d25b83c4637059ca3499b1416efebb0f2222dd60e662595f9d9dedd1011c02e0703a37a0751ff71ee3f4a96c9ab88247';  // the same as in update/key.h

// Releases from before site.txt was published with each one. The signature is checked here too.
const BEFORE = { '0.5.1': {
  text: 'MoleCam update 1\nversion 0.5.1\nfile MoleCam-setup.exe\nsize 60183849\nsha256 d7a779634be81a3d12964b125a24ec4d7dfc920faff0c48cf33df3bd077b7226\n',
  signature: '0a0c757bfb905cdac81a7627444745df6aa502980ef8bfb52e736adf97b91713a39c7a9105121bae3642987515e62ea2b57aa79f66b9425b0bed2a133a04f6b4',
} };

// Whether a part of the page marked data-from or data-until belongs with this version. So the news of a release can be written along with
// it, and appears by itself when the release does.
export function belongs(version, from, until) {
  const order = (a, b) => { const [x, y] = [a, b].map(v => v.split('.').map(Number)); return x[0] - y[0] || x[1] - y[1] || x[2] - y[2]; };
  return (!from || order(version, from) >= 0) && (!until || order(version, until) < 0);
}

const bytes = hex => Uint8Array.from(hex.match(/../g) ?? [], pair => parseInt(pair, 16));

// The version, size and SHA-256 that were signed for this version, or null if anything at all is wrong.
export async function verify(version, text, signature, key = KEY) {
  if (text.length > 4096 || signature.length !== 64) return null;
  const pub = await crypto.subtle.importKey('raw', bytes('04' + key), { name: 'ECDSA', namedCurve: 'P-256' }, false, ['verify']);
  if (!await crypto.subtle.verify({ name: 'ECDSA', hash: 'SHA-256' }, pub, signature, text)) return null;
  const said = new TextDecoder().decode(text).match(/^MoleCam update 1\nversion (\d+\.\d+\.\d+)\nfile MoleCam-setup\.exe\nsize (\d{1,10})\nsha256 ([0-9a-f]{64})\n$/);
  return said && said[1] === version ? { version, size: Number(said[2]), sha256: said[3].toUpperCase() } : null;
}

// { state: 'good', version, size, sha256 }  signed by molehome
// { state: 'bad', version }                 there is a release, and it is not signed as it should be
// null                                      GitHub did not answer properly, so nothing is known
export async function newest(get = fetch, key = KEY, before = BEFORE) {
  const ask = address => get(address, { headers: { 'User-Agent': 'molecam.fyi' }, signal: AbortSignal.timeout(6000) });
  try {
    const page = await ask(`${RELEASES}/latest`);
    const tag = page.ok && page.url.startsWith(`${RELEASES}/tag/`) ? page.url.slice(RELEASES.length + 5) : null;
    if (!tag) return null;
    const version = tag.match(/^v(\d+\.\d+\.\d+)$/)?.[1];
    if (!version) return { state: 'bad', version: '' };
    let text, signature;
    if (Object.hasOwn(before, version)) {
      text = new TextEncoder().encode(before[version].text);
      signature = bytes(before[version].signature);
    } else {
      // Copies of update.txt and update.sig. Not those two: GitHub counts each fetch of them as a copy of MoleCam in use.
      const files = await Promise.all(['site.txt', 'site.sig'].map(name => ask(`${RELEASES}/download/v${version}/${name}`)));
      if (files.some(f => f.status === 404)) return { state: 'bad', version };
      if (files.some(f => !f.ok)) return null;
      [text, signature] = await Promise.all(files.map(async f => new Uint8Array(await f.arrayBuffer())));
    }
    const good = await verify(version, text, signature, key);
    return good ? { state: 'good', ...good } : { state: 'bad', version };
  } catch { return null; }
}
