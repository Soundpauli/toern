import { decodePatternFile } from "./patternFile.js";
import { readSettings } from "./deviceSettings.js";
import listing from "virtual:sd";

function urlFor(rel) {
  return `/sd/${rel.split("/").map(encodeURIComponent).join("/")}`;
}

const files = listing.map((item) => {
  const rel = typeof item === "string" ? item : item.rel;
  return { rel, url: urlFor(rel), name: rel.split("/").pop(), size: item.size || 0 };
});

export function listDir(dir, { parent = true } = {}) {
  const prefix = dir ? `${dir}/` : "";
  const dirs = new Set();
  const found = [];
  for (const file of files) {
    if (prefix && !file.rel.startsWith(prefix)) continue;
    if (!prefix && file.rel.includes("/")) {
      dirs.add(file.rel.split("/")[0]);
      continue;
    }
    const rest = prefix ? file.rel.slice(prefix.length) : file.rel;
    if (!rest) continue;
    if (rest.includes("/")) dirs.add(rest.split("/")[0]);
    else found.push(file);
  }
  const items = [];
  if (dir && parent) items.push({ name: "[../]", type: "up" });
  for (const name of [...dirs].sort((a, b) => a.localeCompare(b))) items.push({ name, type: "dir" });
  found.sort((a, b) => a.name.localeCompare(b.name, undefined, { numeric: true }));
  for (const file of found) items.push({ name: file.name, type: "file", url: file.url, rel: file.rel, size: file.size || 0 });
  return items;
}

export function sampleWavs() {
  return files.filter((file) => file.rel.startsWith("samples/") && /\.wav$/i.test(file.rel));
}

export function patternUrl(slot) {
  const name = slot === 0 ? "patterns/autosaved.txt" : `patterns/${slot}/${slot}.txt`;
  return files.find((file) => file.rel === name)?.url || null;
}

export function kitRevision(slot) {
  if (slot === 14) return "?v=5";
  if (slot === 11) return "?v=3";
  return slot >= 12 && slot <= 15 ? "?v=2" : "";
}

export function packWavs(slot) {
  return Array.from({length:8}, (_,i) => {
    const sample = files.find(file => file.rel === `kits/${slot}/${i+1}.wav`);
    return sample ? sample.url + kitRevision(slot) : null;
  });
}

export async function parsePattern(url) {
  const response = await fetch(url);
  if (!response.ok) throw new Error(`Could not load ${url}`);
  const { cells, extras, bpm, smpTail } = decodePatternFile(new Uint8Array(await response.arrayBuffer()));
  return { version:4, ...readSettings(smpTail), bpm, notes: cells.map(n => n.channel
    ? [n.channel,n.velocity,n.probability,n.condition,n.midiPitch] : 0), noteExtras: extras || [] };
}
