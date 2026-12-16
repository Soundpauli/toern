// Export firmware constants used by both the browser and the Node test harness.
import { readFileSync, writeFileSync } from 'node:fs';

const firmware = new URL('../../../platformio/', import.meta.url);
const source = path => readFileSync(new URL(path, firmware), 'utf8');
const version = source('toern.ino').match(/^#define VERSION "([^"]+)"$/m)[1];
const samples = Number(source('audioinit.h').match(/^#define VOICE_DELAY_SAMPLES (\d+)u/m)[1]);
const divisions = [...source('src/toern_delay_division.h').matchAll(/\{(\d+),(\d+),"([^"]+)"\}/g)]
  .map(([, numerator, denominator, label]) => [Number(numerator), Number(denominator), label]);
if (!divisions.length || divisions[0][2] !== 'OFF') throw new Error('Unrecognized firmware delay divisions');

const menuSource = source('toern_menu.ino');
const menus = {};
for (const [mode, table] of Object.entries({root:'menu',look:'look',recs:'recs',midi:'midi',vol:'vol',mode:'mode',etc:'etc',adv:'advanced'})) {
  const block = menuSource.split('MenuPage ' + table + 'Pages[')[1]?.split('};')[0];
  const labels = [...(block || '').matchAll(/\{"([^"]+)"/g)].map(match => match[1]);
  if (!labels.length) throw new Error('Missing firmware menu ' + table);
  menus[mode] = labels;
}

const out = new URL('../src/firmware/buildData.js', import.meta.url);
const data = `// Generated from platformio by scripts/sync-firmware.mjs.
export const VERSION = ${JSON.stringify(version)};
export const MENU_LABELS = ${JSON.stringify(menus,null,2)};
export const VOICE_DELAY_SAMPLES = ${samples};
export const DELAY_DIVISIONS = [
${divisions.map(row => '  ' + JSON.stringify(row) + ',').join('\n')}
];
`;
if (process.argv.includes('--check')) {
  if (readFileSync(out, 'utf8') !== data) throw new Error('Refresh simulator firmware data with npm run sync-firmware');
} else {
  writeFileSync(out, data);
}
