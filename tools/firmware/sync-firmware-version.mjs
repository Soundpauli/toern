#!/usr/bin/env node
/**
 * Keep standard firmware labels aligned with #define VERSION in toern.ino.
 * Writes public/firmware-version.json for the loader UI.
 */
import { existsSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));
const sketch = join(here, '..', '..', 'platformio', 'toern.ino');
const out = join(here, 'public', 'firmware-version.json');

const src = readFileSync(sketch, 'utf8');
const match = src.match(/#define\s+VERSION\s+"([^"]+)"/);
if (!match) {
  console.error(`sync-firmware-version: VERSION not found in ${sketch}`);
  process.exit(1);
}

const version = match[1];
const entry = readFileSync(join(here, "main.js"), "utf8");
for (const suffix of ['', '_modulr']) {
  const name = `toern_firmware_${version.replace(/^v/, '')}${suffix}.ino.hex`;
  if (!entry.includes(`./public/${name}`)) {
    throw new Error(`Update the standard preset URL for ${name} before publishing`);
  }
  if (!existsSync(join(here, 'public', name))) {
    throw new Error(`Missing current release HEX: ${name}`);
  }
}
writeFileSync(out, `${JSON.stringify({ version }, null, 2)}\n`);
console.log(`sync-firmware-version: ${version} → ${out}`);
