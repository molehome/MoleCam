// Opens the camera in Microsoft Edge the way Meet and Teams on the web do. Run by end_to_end.ps1 with the test pattern showing.
import http from 'node:http';
import puppeteer from 'puppeteer-core';

const server = http.createServer((_, r) => r.setHeader('content-type', 'text/html').end('<video autoplay muted></video>'));
await new Promise(r => server.listen(8123, '127.0.0.1', r));
const browser = await puppeteer.launch({
  executablePath: process.argv[2], headless: true, args: ['--use-fake-ui-for-media-stream', '--no-first-run'],
});
let ok = false;
try {
  const page = await browser.newPage();
  await page.goto('http://localhost:8123');
  for (const height of [720, 1080]) {
    const r = await page.evaluate(async height => {
      (await navigator.mediaDevices.getUserMedia({ video: true })).getTracks().forEach(t => t.stop());
      const found = (await navigator.mediaDevices.enumerateDevices()).find(d => d.kind === 'videoinput' && d.label.startsWith('WinCam Motion'));
      if (!found) return { error: 'not in the list of cameras' };
      const stream = await navigator.mediaDevices.getUserMedia({
        video: { deviceId: { exact: found.deviceId }, height: { ideal: height }, width: { ideal: height * 16 / 9 } } });
      const video = document.querySelector('video');
      video.srcObject = stream;
      await video.play();
      const count = async ms => { let n = 0, on = true; const f = () => { if (on) { n++; video.requestVideoFrameCallback(f); } };
        video.requestVideoFrameCallback(f); await new Promise(r => setTimeout(r, ms)); on = false; return n; };
      await count(1500);
      const fps = await count(4000) / 4;
      const c = Object.assign(document.createElement('canvas'), { width: video.videoWidth, height: video.videoHeight });
      const g = c.getContext('2d');
      g.drawImage(video, 0, 0);
      const at = x => [...g.getImageData(c.width * x, 20, 1, 1).data].slice(0, 3);
      stream.getTracks().forEach(t => t.stop());
      return { label: found.label, size: `${c.width}x${c.height}`, fps, white: at(1 / 16), red: at(11 / 16), blue: at(13 / 16) };
    }, height);
    console.log(JSON.stringify(r));
    if (r.error) throw new Error(r.error);
    if (!(r.fps > 20 && Math.min(...r.white) > 150 && r.red[0] > 150 && r.red[2] < 80 && r.blue[2] > 150 && r.blue[0] < 80 && r.size.endsWith(`x${height}`)))
      throw new Error('The picture is not the test pattern at the right size and speed');
  }
  ok = true;
} finally {
  await browser.close();
  server.close();
}
process.exit(ok ? 0 : 1);
