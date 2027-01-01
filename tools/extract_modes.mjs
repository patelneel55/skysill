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
for (let i = 0; i < 6; i++) for (const t of [.05, 3.4, 47.3]) add('scene', t, i);
// label, days away, days from the start, which of four
const COUNTS = ['NEW YEAR', ...LABELS];
add('count', .4, 0, 6, 30, 0); add('count', 1, 3, 12, 30, 1); add('count', 2, 1, 47, 90, 2); add('count', 3, 2, 0, 30, 3); add('count', .4, 4, 1, 30, 1); add('count', .4, 5, 320, 320, 1);
add('pickday', 0, 7); add('pickday', 0, 76); add('picklabel', 0, 1, 7); add('picklabel', 0, 5, 7);
// minute of the day and on or off; then how far dawn has got, with the minute it is
add('alarm', 0, 420, 1); add('alarm', 0, 1435, 0);
for (const k of [0, .2, .5, .8]) add('dawn', 1.1, k, 430); add('dawn', .5, 1, 430); add('dawn', 2, 1, 430); add('snooze', 0);
// 0 ready, 1 playing, 2 over
add('tower', .5, 0); add('tower', 1, 0); add('tower', 1.3, 1); add('tower', .1, 1); add('tower', 1, 2);
// question, chosen, seconds since the answer or -1
for (let i = 0; i < 8; i++) add('route', 1 + i * .5, i, i % 3, -1); add('route', 3, 0, 0, .5); add('route', 3, 1, 0, .5); add('route', 5, 4, 1, .5);
// stage, players, player, seconds in the stage
add('react', .5, 0, 1); add('react', 1, 0, 3); add('react', 0, 1, 1, 0, 1); add('react', 0, 1, 2, 1, 2.6); add('react', 0, 2, 2, 1, .1); add('react', 0, 3, 2, 0, .9); add('react', 0, 3, 2, 1, .9); add('react', 0, 4, 1); add('react', 0, 4, 3);
// minute of the day, weather
for (const m of [0, 340, 380, 720, 1100, 1160]) add('window', 2.3, m, 0); for (const m of [0, 720, 1120]) add('window', 2.3, m, 1); for (const m of [0, 720]) add('window', 2.3, m, 2);
// kind, seconds since it burst
for (let i = 0; i < 3; i++) for (const k of [.05, .4, 1.6]) add('fire', 2.2, i, k); add('fire', 0, 0, -1); add('firecolor', 0, 3);
let minute = 0;
function paint({screen, t, n: [a, b, c, d]}) {
  if (screen === 'menu') return drawMenu({g: b ? a : null, i: a, j: c}, t);
  if (screen === 'timer') return by('timer').draw({m: a, left: b / 60, run: !!c, done: d < 0 ? null : d}, t);
  if (screen === 'world') { minute = a; return by('world').draw({i: 3, plan: !!b, h: c}, t); }
  if (screen === 'land') return by('land').draw(a === 2 ? {st: 2, r: b ? ['BUTTER!', 'SCORE ' + b, b] : ['GO AROUND', 'MISSED THE RUNWAY', 0]} : a ? {st: 1, x: b, y: c} : by('land').make(), t);
  if (screen === 'tails') return by('tails').draw({q: a, o: b, res: c < 0 ? null : QUIZ[a][2][b] === QUIZ[a][0], k: c, streak: 3, im: {}}, t);
  if (screen === 'count') return by('count').draw({i: d, h: 0, e: 0, L: [0, 1, 2, 3].map(() => [COUNTS[a], dayIn(b), c])}, t);
  if (screen === 'pickday') return by('count').draw({e: 1, n: a, l: 0}, t);
  if (screen === 'picklabel') return by('count').draw({e: 2, n: b, l: a - 1}, t);
  if (screen === 'alarm') return by('alarm').draw({m: a, on: !!b, k: null}, t);
  if (screen === 'dawn') return by('alarm').draw({m: b + 30 - Math.round(30 * a), on: true, k: a, sn: 0}, t);
  if (screen === 'snooze') return by('alarm').draw({k: .5, sn: 1}, t);
  if (screen === 'tower') return by('atc').draw(!a ? by('atc').make() : a === 2 ? {st: 2, m: ['TOO CLOSE!', 'DL42 AND UA88'], sc: 7} : {st: 1, i: 1, sc: 3, p: TOWER}, t);
  if (screen === 'route') return by('route').draw({q: a, o: b, res: c < 0 ? null : ROUTEQ[a][b] === MAPQ[a][0] + '-' + MAPQ[a][1], streak: 3, im: {}, t0: 0}, t);
  if (screen === 'react') return by('react').draw({st: a, n: b, p: c, k: d, r: [251, c === 1 ? 9999 : 198, 312].slice(0, b)}, t);
  if (screen === 'window') return by('window').draw({fix: a, v: 0, o: 0, w: b, hi: 0}, t);
  if (screen === 'fire') return by('fire').draw({c: 0, hi: 0, fx: [{x: 50, y: b < 0 ? 20 : 10, c: '#3ee07f', k: b, up: b < 0, kind: a, r: 1.3}]}, t);
  if (screen === 'firecolor') return by('fire').draw({c: a, hi: 1, fx: []}, t);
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

// Names as in the design: n is the callsign, a the angle, r the ring, f the fuel, h the heading, ok 1 or 2 once cleared.
const before = `
const TOWER = [{n: 'DL42', x: 18, y: 15.5, h: 4.7, f: .9, ok: 0}, {n: 'UA88', x: 38, y: 29, h: 3.1, f: .4, ok: 0}, {n: 'B617', x: 60, y: 8, h: .6, f: .1, ok: 0}, {n: 'AA9', x: 95, y: 16, h: 0, f: .5, ok: 2}];
// A quarter past one on 26 December 2026, wherever this runs.
{ const Real = Date, fixed = new Real(2026, 11, 26, 13, 15).getTime(); globalThis.Date = class extends Real { constructor(...a) { a.length ? super(...a) : super(fixed); } static now() { return fixed; } }; }
`;

const led = readFileSync(join(root, 'docs/knob/led.js'), 'utf8');
const clock = /const minsIn=.*\n/;
const features = readFileSync(join(root, 'docs/knob/features.js'), 'utf8');
const more = readFileSync(join(root, 'docs/knob/features2.js'), 'utf8');
if (!clock.test(features)) throw new Error('features.js changed: expected minsIn on a line of its own');

const tmp = mkdtempSync(join(tmpdir(), 'extract-'));
let data;
try {
  const page = join(tmp, 'page.html');
  writeFileSync(page, `<!DOCTYPE html><meta charset="utf-8"><body><script>${before}\n${led}\n${features.replace(clock, 'const minsIn=()=>minute;\n')}\n${more}\n${harness}</script>`);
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
