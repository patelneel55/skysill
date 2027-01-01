// Draws reference frames of the menu and the modes from their design in
// docs/knob, so test_modes can compare ours with them. Rerun after changing the
// design:  make extract
//
// Needs Node and Google Chrome. Set CHROME to use another Chromium build.
import { execFileSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const chrome = process.env.CHROME || '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome';

// Cases are: screen, seconds, then up to four numbers that test_modes.cpp turns
// into the same state.
const harness = `
const cases = [], by = id => F.find(f => f.id === id);
const add = (screen, t, a = 0, b = 0, c = 0, d = 0) => cases.push({screen, t, n: [a, b, c, d]});
for (let i = 0; i < 4; i++) { add('menu', .3 + i, i); for (let j = 0; j < MENU[i].items.length; j++) add('menu', 1.7, i, 1, j); }
// minutes, seconds left, running, seconds since done or -1
add('timer', 0, 25, 1500, 0, -1); add('timer', 0, 25, 1100, 1, -1); add('timer', 0, 25, 1100, 0, -1); add('timer', 0, 50, 61, 1, -1); add('timer', 0, 5, 300, 1, -1); add('timer', 0, 25, 0, 0, .8); add('timer', 0, 95, 0, 0, 3.3);
// minute of the day, planning, hours ahead
for (const m of [0, 389, 390, 765, 1139, 1140, 1300]) add('world', 2, m);
add('world', 2, 600, 1, 0); add('world', 2, 600, 1, 3); add('world', 2, 600, 1, -9);
add('land', .5); add('land', 1); add('land', 2, 1, 30, 9); add('land', 3.3, 1, 90, 26.5); add('land', 1, 2, 95); add('land', 1, 2, 0);
for (const i of [0, 1, 2, 4]) { add('tails', 0, i, 0, -1); add('tails', 0, i, 2, .5); }
for (let i = 0; i < 3; i++) for (const t of [.05, 3.4, 47.3]) add('scene', t, i);
let minute = 0;
function paint({screen, t, n: [a, b, c, d]}) {
  if (screen === 'menu') return drawMenu({g: b ? a : null, i: a, j: c}, t);
  if (screen === 'timer') return by('timer').draw({m: a, left: b / 60, run: !!c, done: d < 0 ? null : d}, t);
  if (screen === 'world') { minute = a; return by('world').draw({i: 3, plan: !!b, h: c}, t); }
  if (screen === 'land') return by('land').draw(a === 2 ? {st: 2, r: b ? ['BUTTER!', 'SCORE ' + b, b] : ['GO AROUND', 'MISSED THE RUNWAY', 0]} : a ? {st: 1, x: b, y: c} : by('land').make(), t);
  if (screen === 'tails') return by('tails').draw({q: a, o: b, res: c < 0 ? null : QUIZ[a][2][b] === QUIZ[a][0], k: c, streak: 3, im: {}}, t);
  by('scenes').draw({i: a, c: false}, t);
}
const sheet = mk(128, 32);
g = sheet.getContext('2d', {willReadFrequently: true});
for (const c of cases) {
  g.globalAlpha = 1; g.fillStyle = '#000'; g.fillRect(0, 0, 128, 32);
  T = c.t; paint(c);
  const px = g.getImageData(0, 0, 128, 32).data; let s = '';
  for (let i = 0; i < px.length; i += 4) s += String.fromCharCode(px[i], px[i + 1], px[i + 2]);
  c.rgb = btoa(s);
}
const pre = document.createElement('pre'); pre.id = 'extracted'; pre.textContent = btoa(JSON.stringify({cases, quiz: QUIZ.map(q => q[2])})); document.body.append(pre);
`;

const led = readFileSync(join(root, 'docs/knob/led.js'), 'utf8');
const clock = /const minsIn=.*\n/;
const features = readFileSync(join(root, 'docs/knob/features.js'), 'utf8');
if (!clock.test(features)) throw new Error('features.js changed: expected minsIn on a line of its own');

const tmp = mkdtempSync(join(tmpdir(), 'extract-'));
let data;
try {
  const page = join(tmp, 'page.html');
  writeFileSync(page, `<!DOCTYPE html><meta charset="utf-8"><body><script>${led}\n${features.replace(clock, 'const minsIn=()=>minute;\n')}\n${harness}</script>`);
  const args = ['--headless=new', '--disable-gpu', '--no-first-run', '--force-color-profile=srgb', `--user-data-dir=${join(tmp, 'profile')}`, '--virtual-time-budget=2000', '--dump-dom', `file://${page}`];
  const dom = execFileSync(chrome, [...(process.env.CHROME_FLAGS?.split(' ') ?? []), ...args], { encoding: 'utf8', maxBuffer: 1 << 28, stdio: ['ignore', 'pipe', 'ignore'], timeout: 60000 });
  const m = dom.match(/<pre id="extracted">([^<]+)<\/pre>/);
  if (!m) throw new Error('The design did not produce any output. Open docs/knob/index.html in a browser and check for errors.');
  data = JSON.parse(Buffer.from(m[1], 'base64').toString());
} finally {
  rmSync(tmp, { recursive: true, force: true, maxRetries: 5 });
}

const golden = join(root, 'test/golden_modes');
rmSync(golden, { recursive: true, force: true });
mkdirSync(golden, { recursive: true });
let index = '# file screen seconds four-numbers names\n';
const numbers = {};
for (const c of data.cases) {
  const file = `${c.screen}_${numbers[c.screen] = (numbers[c.screen] ?? 0) + 1}.ppm`;
  writeFileSync(join(golden, file), Buffer.concat([Buffer.from('P6\n128 32\n255\n'), Buffer.from(c.rgb, 'base64')]));
  index += `${file} ${c.screen} ${c.t} ${c.n.join(' ')}${c.screen === 'tails' ? ' ' + data.quiz[c.n[0]].join(' ') : ''}\n`;
}
writeFileSync(join(golden, 'cases.txt'), index);
console.log(`Drew ${data.cases.length} reference frames of the menu and modes.`);
