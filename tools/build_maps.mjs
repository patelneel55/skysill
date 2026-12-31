// Turns public map data into a compact table for flash:  make maps
// Borders: Natural Earth (public domain). Airports: OurAirports (public domain).
// Airport time zones: mwgg/Airports (MIT).
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..'), cache = join(root, 'build/mapdata');
const NE = 'https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/';
async function fetched(name, url) {
  const file = join(cache, name);
  if (!existsSync(file)) {
    mkdirSync(cache, { recursive: true });
    const r = await fetch(url);
    if (!r.ok) throw new Error(`${url}: ${r.status}`);
    writeFileSync(file, Buffer.from(await r.arrayBuffer()));
  }
  return readFileSync(file, 'utf8');
}
const layer = async name => JSON.parse(await fetched(`${name}.geojson`, `${NE}${name}.geojson`)).features.filter(f => f.geometry);

const UNIT = 182;  // steps per degree, so 180 degrees fits an int16_t
const WITH_STATES = ['USA', 'CAN', 'AUS', 'BRA', 'IND', 'CHN'];
const MAX_NAME = 12;  // what fits beside the time left on the Flight screen
const SHORT = {
  'UNITED STATES OF AMERICA': 'USA', 'UNITED KINGDOM': 'UK', 'UNITED ARAB EMIRATES': 'UAE', "PEOPLE'S REPUBLIC OF CHINA": 'CHINA',
  'CZECH REPUBLIC': 'CZECHIA', 'DEMOCRATIC REPUBLIC OF THE CONGO': 'DR CONGO', 'REPUBLIC OF THE CONGO': 'CONGO', 'DOMINICAN REPUBLIC': 'DOMINICAN R',
  'CENTRAL AFRICAN REPUBLIC': 'C AFRICAN R', 'BOSNIA AND HERZEGOVINA': 'BOSNIA', 'PAPUA NEW GUINEA': 'PAPUA N G', 'EQUATORIAL GUINEA': 'EQ GUINEA',
  'TURKISH REPUBLIC OF NORTHERN CYPRUS': 'N CYPRUS', 'LIECHTENSTEIN': 'LIECHTENST.', 'NORTH MACEDONIA': 'N MACEDONIA', 'SOLOMON ISLANDS': 'SOLOMON IS',
  'NEWFOUNDLAND AND LABRADOR': 'NEWFOUNDLAND', 'NORTHWEST TERRITORIES': 'NW TERR.', 'PRINCE EDWARD ISLAND': 'PEI', 'BRITISH COLUMBIA': 'BR COLUMBIA',
  'MASSACHUSETTS': 'MASS.', 'NEW HAMPSHIRE': 'N HAMPSHIRE', 'DISTRICT OF COLUMBIA': 'WASHINGTON', 'NEW BRUNSWICK': 'N BRUNSWICK',
  'NEW SOUTH WALES': 'NSW', 'NORTHERN TERRITORY': 'N TERRITORY', 'WESTERN AUSTRALIA': 'W AUSTRALIA', 'AUSTRALIAN CAPITAL TERRITORY': 'CANBERRA',
  'MEDITERRANEAN SEA': 'MED SEA', 'PHILIPPINE SEA': 'PHILIPP. SEA', 'GULF OF MEXICO': 'GULF OF MEX.', 'SOUTH CHINA SEA': 'S CHINA SEA',
  'GULF OF ALASKA': 'GULF ALASKA', 'SEA OF OKHOTSK': 'OKHOTSK SEA', 'BAY OF BENGAL': 'BENGAL BAY', 'ATLANTIC OCEAN': 'ATLANTIC', 'PACIFIC OCEAN': 'PACIFIC',
  'INDIAN OCEAN': 'INDIAN OCEAN', 'SOUTHERN OCEAN': 'S OCEAN', 'JAMMU AND KASHMIR': 'KASHMIR', 'INNER MONGOLIA': 'I MONGOLIA', 'MADHYA PRADESH': 'MADHYA PR.', 'UTTAR PRADESH': 'UTTAR PR.',
  'ANDHRA PRADESH': 'ANDHRA PR.', 'HIMACHAL PRADESH': 'HIMACHAL PR.',
};
function label(raw) {
  const name = raw.normalize('NFD').replace(/[\u0300-\u036f]/g, '').toUpperCase().replace(/[\u2018\u2019\u02bb]/g, "'").replace(/ AUTONOMOUS REGION$/, '');
  let s = SHORT[name] || name.replace(/^NORTH /, 'N ').replace(/^SOUTH /, 'S ').replace(/^WEST(ERN)? /, 'W ').replace(/^EAST(ERN)? /, 'E ');
  while (s.length > MAX_NAME && s.includes(' ')) s = s.slice(0, s.lastIndexOf(' ')).replace(/ (AND|OF|THE|DO|DE)$/, '');
  s = s.slice(0, MAX_NAME);
  if (/[^ -~]/.test(s)) throw new Error(`Name not in the display font: ${raw}`);
  return s;
}

const points = [], arcStart = [0], refs = [], regions = [];

function simplify(line, tolerance) {  // Douglas-Peucker
  const keep = new Uint8Array(line.length), stack = [[0, line.length - 1]];
  keep[0] = keep[line.length - 1] = 1;
  while (stack.length) {
    const [a, b] = stack.pop(), [ax, ay] = line[a], dx = line[b][0] - ax, dy = line[b][1] - ay, len = dx * dx + dy * dy;
    let worst = tolerance * tolerance, at = 0;
    for (let i = a + 1; i < b; i++) {
      const px = line[i][0] - ax, py = line[i][1] - ay, u = len ? Math.max(0, Math.min(1, (px * dx + py * dy) / len)) : 0;
      const d = (px - u * dx) ** 2 + (py - u * dy) ** 2;
      if (d > worst) { worst = d; at = i; }
    }
    if (at) { keep[at] = 1; stack.push([a, at], [at, b]); }
  }
  return line.filter((_, i) => keep[i]);
}

// Splits rings where borders meet, so that neighbours share one simplified line.
function addLayer(items, tolerance) {
  const key = p => p.join(), next = new Map(), arcs = new Map();
  const rings = items.map(it => {
    const polys = it.geometry.type === 'Polygon' ? [it.geometry.coordinates] : it.geometry.coordinates;
    const size = r => { const x = r.map(p => p[0]), y = r.map(p => p[1]); return Math.max(Math.max(...x) - Math.min(...x), Math.max(...y) - Math.min(...y)); };
    const big = polys.filter(p => size(p[0]) > .25);
    const kept = big.length ? big : [polys.reduce((a, b) => size(a[0]) > size(b[0]) ? a : b)];
    return kept.flatMap(p => p.filter((r, i) => !i || size(r) > .25)).map(r => r.slice(0, -1));
  });
  for (const r of rings.flat()) r.forEach((p, i) => {
    const pair = [key(r[(i + r.length - 1) % r.length]), key(r[(i + 1) % r.length])].sort().join('|');
    if (!next.has(key(p))) next.set(key(p), new Set());
    next.get(key(p)).add(pair);
  });
  const addArc = line => {
    const f = line.map(key), forward = f.join(';'), backward = f.reverse().join(';');
    if (arcs.has(forward)) return arcs.get(forward);
    if (arcs.has(backward)) return -arcs.get(backward);
    let s;
    if (key(line[0]) === key(line.at(-1))) {  // a closed ring needs a second fixed point
      const far = line.reduce((b, p, i) => { const d = (p[0] - line[0][0]) ** 2 + (p[1] - line[0][1]) ** 2; return d > b[0] ? [d, i] : b; }, [0, 1])[1];
      s = [...simplify(line.slice(0, far + 1), tolerance), ...simplify(line.slice(far), tolerance).slice(1)];
    } else s = simplify(line, tolerance);
    for (const [x, y] of s) points.push(Math.round(x * UNIT), Math.round(y * UNIT));
    arcStart.push(points.length / 2);
    const id = arcStart.length - 1;  // starts at 1, so that the sign can carry direction
    arcs.set(forward, id);
    return id;
  };
  items.forEach((it, n) => {
    const start = refs.length;
    let box = [32767, 32767, -32768, -32768];
    for (const r of rings[n]) {
      const cuts = r.flatMap((p, i) => next.get(key(p)).size > 1 ? [i] : []);
      if (!cuts.length) refs.push(addArc([...r, r[0]]));
      cuts.forEach((c, i) => {
        const end = cuts[(i + 1) % cuts.length], line = end > c ? r.slice(c, end + 1) : [...r.slice(c), ...r.slice(0, end + 1)];
        refs.push(addArc(line));
      });
      refs.push(0);
      for (const [x, y] of r) box = [Math.min(box[0], Math.floor(x * UNIT)), Math.min(box[1], Math.floor(y * UNIT)), Math.max(box[2], Math.ceil(x * UNIT)), Math.max(box[3], Math.ceil(y * UNIT))];
    }
    regions.push({ name: label(it.name), kind: it.kind, start, box });
  });
}

const countries = await layer('ne_50m_admin_0_countries_lakes'), states = await layer('ne_50m_admin_1_states_provinces_lakes'), seas = await layer('ne_110m_geography_marine_polys');
addLayer(countries.filter(f => f.properties.ADM0_A3 !== 'ATA').map(f => ({ geometry: f.geometry, name: f.properties.NAME_EN || f.properties.NAME, kind: WITH_STATES.includes(f.properties.ADM0_A3) ? 'CountryWithStates' : 'Country' })), .04);
addLayer(states.filter(f => WITH_STATES.includes(f.properties.adm0_a3)).map(f => ({ geometry: f.geometry, name: f.properties.name_en || f.properties.name, kind: 'State' })), .03);
addLayer(seas.map(f => ({ geometry: f.geometry, name: f.properties.name_en || f.properties.name, kind: 'Water' })), .3);
if (arcStart.length > 32767) throw new Error('Too many arcs');

const csv = (await fetched('airports.csv', 'https://davidmegginson.github.io/ourairports-data/airports.csv')).split('\n').map(l => [...l.matchAll(/("((?:[^"]|"")*)"|[^,]*)(,|$)/g)].map(m => (m[2] ?? m[1]).replaceAll('""', '"')));
const col = Object.fromEntries(csv[0].map((c, i) => [c.trim(), i])), airports = new Map();
for (const r of csv.slice(1)) {
  const code = r[col.iata_code];
  if (/^[A-Z]{3}$/.test(code || '') && r[col.scheduled_service] === 'yes') airports.set(code, { code, lat: +r[col.latitude_deg], lon: +r[col.longitude_deg], city: (r[col.municipality] || r[col.name]).split(/[,(/]/)[0].trim() });
}
const list = [...airports.values()].sort((a, b) => a.code < b.code ? -1 : 1);

// An airport missing from the time zone list takes the zone of its nearest neighbor.
const zoned = Object.values(JSON.parse(await fetched('zones.json', 'https://raw.githubusercontent.com/mwgg/Airports/master/airports.json'))).filter(a => a.tz?.includes('/'));
const byCode = new Map(zoned.filter(a => a.iata).map(a => [a.iata, a])), zones = [];
const apart = (a, b) => Math.hypot(a.lat - b.lat, (((a.lon - b.lon + 540) % 360) - 180) * Math.cos(a.lat * Math.PI / 180));
let guessed = 0;
for (const a of list) {
  let z = byCode.get(a.code);
  if (!z || apart(a, z) > 1) { guessed++; z = zoned.reduce((b, c) => apart(a, c) < apart(a, b) ? c : b); }
  if (!zones.includes(z.tz)) zones.push(z.tz);
  a.zone = zones.indexOf(z.tz);
}

const wrap = (a, per) => { let s = ''; for (let i = 0; i < a.length; i += per) s += a.slice(i, i + per).join(',') + ',\n'; return s; };
writeFileSync(join(root, 'lib/maps/world.gen.cpp'), `// Generated by tools/build_maps.mjs. Do not edit.
// Natural Earth and OurAirports, both public domain. Time zones from
// mwgg/Airports, copyright (c) 2014 mwgg, MIT license.
#include "world.h"

namespace world {
extern const int16_t kPoints[] = {
${wrap(points, 24)}};
extern const uint32_t kArcStart[] = {
${wrap(arcStart, 24)}};
extern const int kArcCount = ${arcStart.length - 1};
extern const int16_t kRefs[] = {
${wrap(refs, 24)}};
extern const Region kRegions[] = {
${regions.map(r => `{"${r.name}",Kind::${r.kind},${r.start},{${r.box}}},\n`).join('')}{"",Kind::Water,${refs.length},{0,0,0,0}},  // marks the end
};
extern const int kRegionCount = ${regions.length};
extern const AirportRow kAirports[] = {
${list.map(a => `{"${a.code}",${Math.round(a.lat * UNIT)},${Math.round(a.lon * UNIT)},${JSON.stringify(a.city)},${a.zone}},\n`).join('')}};
extern const int kAirportCount = ${list.length};
extern const char* const kZones[] = {${zones.map(z => JSON.stringify(z)).join(',')}};
}  // namespace world
`);
console.log(`${regions.length} regions, ${arcStart.length - 1} borders, ${points.length / 2} points, ${list.length} airports, ${zones.length} time zones (${guessed} from a neighbor). About ${Math.round((points.length * 2 + arcStart.length * 4 + refs.length * 2 + regions.length * 28 + list.length * 24 + zones.join().length) / 1024)} KB of flash.`);
