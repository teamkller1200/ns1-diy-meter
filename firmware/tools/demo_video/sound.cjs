// 試運転ページの音（web/sound.js）を、記録した回転数とアクセルで録音する: node sound.cjs log.csv engine.wav ブラウザの場所
const { chromium } = require('playwright'), fs = require('fs'), path = require('path');
(async () => {
  const [, , log, wav, exe] = process.argv, row = fs.readFileSync(log, 'utf8').trim().split('\n').slice(1).map(l => l.split(',').slice(1, 3).map(Number));
  const b = await chromium.launch({ executablePath: exe, args: ['--no-sandbox'] }), p = await b.newPage();
  await p.goto('about:blank'); await p.addScriptTag({ path: path.join(__dirname, '../../web/sound.js') });
  const s = await p.evaluate(async row => {
    const n = row.length, c = new OfflineAudioContext(1, 800 * n, 48000), e = NS1Sound(c); e.fade(.45, .001);
    row.forEach(([r, a], i) => e.set(r, a, i / 60));
    const d = (await c.startRendering()).getChannelData(0); let out = '';
    for (let i = 0; i < d.length; i++) { const left = (d.length - i) / 48000, v = Math.max(-1, Math.min(1, d[i] * Math.min(1, left / 1.2))); out += String.fromCharCode(Math.round(v * 32767) & 65535); }   // 最後の1.2秒で小さくして終わる
    return out;
  }, row);
  const h = Buffer.alloc(44), w = Buffer.alloc(s.length * 2); for (let i = 0; i < s.length; i++) w.writeUInt16LE(s.charCodeAt(i), i * 2);
  h.write('RIFF'); h.writeUInt32LE(36 + w.length, 4); h.write('WAVEfmt ', 8); h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20); h.writeUInt16LE(1, 22); h.writeUInt32LE(48000, 24); h.writeUInt32LE(96000, 28); h.writeUInt16LE(2, 32); h.writeUInt16LE(16, 34); h.write('data', 36); h.writeUInt32LE(w.length, 40);
  fs.writeFileSync(wav, Buffer.concat([h, w])); await b.close();
})();
