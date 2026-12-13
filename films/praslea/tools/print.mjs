#!/usr/bin/env node
// Prints the film (or part of it) through the GPU renderer in Chromium and pipes the frames to ffmpeg.
//   node tools/print.mjs                       whole film, 1920x1080, 2x2 supersampling, with sound
//   node tools/print.mjs --width 960 --ss 1    quicker
//   node tools/print.mjs --shot 04             one shot (picture and its stretch of sound)
//   node tools/print.mjs --frames 780-820      a range
//   node tools/print.mjs --still 800,1500      PNGs in out/stills/
//   add --software on a machine without a GPU (SwiftShader; slow), --show to watch the window
// Run tools/build.sh first: it writes out/gpu/* and out/sound.wav.
import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { spawn } from 'node:child_process';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const require = createRequire(import.meta.url);
let playwright;
for (const p of ['playwright', 'playwright-core', '/opt/node22/lib/node_modules/playwright']) { try { playwright = require(p); break; } catch {} }
if (!playwright) { console.error('Playwright is missing: npm i -D playwright && npx playwright install chromium'); process.exit(1); }

const args = process.argv.slice(2);
const opt = (n, d) => { const i = args.indexOf('--' + n); return i >= 0 ? args[i + 1] : d; };
const flag = n => args.includes('--' + n);
const width = +opt('width', 1920), height = Math.round(width * 9 / 16) & ~1, ss = +opt('ss', width >= 1920 ? 2 : 1);
const meta = JSON.parse(fs.readFileSync(path.join(ROOT, 'out/gpu/meta.json'), 'utf8'));
const fps = meta.fps;
let f0 = 0, f1 = meta.frames - 1, name = `praslea-${width}`;
if (opt('shot')) {
  const s = meta.shots.find(s => s[2].split(' ')[0] === opt('shot'));
  if (!s) { console.error('no shot ' + opt('shot')); process.exit(1); }
  f0 = Math.round(s[0] * fps); f1 = Math.round(s[1] * fps) - 1; name = `shot${opt('shot')}-${width}`;
}
if (opt('frames')) { [f0, f1] = opt('frames').split('-').map(Number); name = `frames${f0}-${f1}-${width}`; }
const still = opt('still');

// a small static server rooted at the film directory
const types = { '.html': 'text/html', '.js': 'text/javascript', '.json': 'application/json', '.frag': 'text/plain', '.glsl': 'text/plain' };
const server = http.createServer((req, res) => {
  const p = path.join(ROOT, decodeURIComponent(req.url.split('?')[0]));
  if (!p.startsWith(ROOT) || !fs.existsSync(p) || fs.statSync(p).isDirectory()) { res.writeHead(404); res.end(); return; }
  res.writeHead(200, { 'Content-Type': types[path.extname(p)] || 'application/octet-stream' });
  fs.createReadStream(p).pipe(res);
}).listen(0);
const port = server.address().port;

const launchArgs = flag('software') ? ['--use-angle=swiftshader', '--enable-unsafe-swiftshader']
  : ['--ignore-gpu-blocklist', '--enable-gpu', '--enable-unsafe-webgpu', '--disable-gpu-watchdog', '--disable-gpu-driver-bug-workarounds'];
const browser = await playwright.chromium.launch({ headless: !flag('show') && flag('software'), args: launchArgs });
const page = await browser.newPage({ viewport: { width: Math.min(width, 1600) + 40, height: Math.min(height, 900) + 120 } });
page.on('console', m => console.error('page:', m.text()));
page.on('pageerror', async e => { console.error('page error:', e.message); await browser.close(); process.exit(1); });
await page.goto(`http://localhost:${port}/gpu/index.html?headless&w=${width}&ss=${ss}`);
await page.waitForFunction(() => window.ready === true, null, { timeout: 600000 });
console.log('renderer:', await page.evaluate(() => { const g = film.gl, d = g.getExtension('WEBGL_debug_renderer_info'); return g.getParameter(d ? d.UNMASKED_RENDERER_WEBGL : g.RENDERER); }));

const grab = f => page.evaluate(f => film.render(f).toDataURL('image/png'), f).then(u => Buffer.from(u.split(',')[1], 'base64'));
fs.mkdirSync(path.join(ROOT, 'out/stills'), { recursive: true });
if (still !== undefined) {
  for (const f of still.split(',')) {          // --still 800 or --still 100,800,1500
    const out = path.join(ROOT, 'out/stills', `f${f}.png`);
    const t0 = Date.now(); fs.writeFileSync(out, await grab(+f));
    console.log(out, `${Date.now() - t0} ms`);
  }
} else {
  fs.mkdirSync(path.join(ROOT, 'out/prints'), { recursive: true });
  const out = path.join(ROOT, 'out/prints', `${name}.mp4`);
  const wav = path.join(ROOT, 'out/sound.wav');
  const audio = fs.existsSync(wav) && !flag('silent') ? ['-ss', String(f0 / fps), '-t', String((f1 - f0 + 1) / fps), '-i', wav] : [];
  const ff = spawn('ffmpeg', ['-loglevel', 'error', '-y', '-f', 'image2pipe', '-framerate', String(fps), '-i', '-', ...audio,
    '-map', '0:v', ...(audio.length ? ['-map', '1:a', '-c:a', 'aac', '-b:a', '256k'] : []),
    '-c:v', 'libx264', '-preset', 'slow', '-crf', '14', '-pix_fmt', 'yuv420p', '-movflags', '+faststart', '-shortest', out], { stdio: ['pipe', 'inherit', 'inherit'] });
  const t0 = Date.now();
  for (let f = f0; f <= f1; f++) {
    const png = await grab(f);
    if (!ff.stdin.write(png)) await new Promise(r => ff.stdin.once('drain', r));
    if ((f - f0) % 24 === 0) { const el = (Date.now() - t0) / 1000, done = f - f0 + 1; console.log(`frame ${f} (${done}/${f1 - f0 + 1}) ${(el / done).toFixed(2)} s/frame`); }
  }
  ff.stdin.end();
  await new Promise(r => ff.on('close', r));
  console.log(out);
}
await browser.close(); server.close();
