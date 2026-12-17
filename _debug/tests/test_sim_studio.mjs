import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import { createHash } from "node:crypto";
import { studioPack } from "../../tools/sim/src/studioPack.js";
import { STUDIO, studioCells, studioFilters } from "../../tools/sim/src/firmware/studio.js";
import { decodePatternFile } from "../../tools/sim/src/firmware/patternFile.js";
import { readSettings } from "../../tools/sim/src/firmware/deviceSettings.js";
import { createRequire } from "node:module";

const root = new URL("../../tools/sim/", import.meta.url);
const JSZip = createRequire(new URL("package.json",root))("jszip");
const bytes = process.argv[2] ? await readFile(process.argv[2]) :
  await studioPack(path => readFile(new URL("SD-CARD-CONTENT/"+path,root)));
const zip = await JSZip.loadAsync(bytes, {checkCRC32:true});
const hashes = new Set();
assert.equal(STUDIO.length,5);
for (const demo of STUDIO) {
  const {slot,bpm} = demo;
  const pattern = decodePatternFile(await zip.file(`patterns/${slot}/${slot}.txt`).async("uint8array"));
  assert.equal(pattern.bpm,bpm);
  assert.equal(pattern.bank,0);
  const settings = readSettings(pattern.smpTail);
  assert.equal(settings.packSlot,slot);
  assert.equal(settings.patternFile,slot);
  const cells = studioCells(demo);
  assert.deepEqual(pattern.cells.map(n=>n.channel?n:null),cells);
  for (let bar=0; bar<16; bar++)
    assert.equal(cells.slice(bar*256,(bar+1)*256).some(Boolean),bar<8);
  for (let ch=1; ch<=8; ch++) {
    assert(cells.some(n=>n?.channel===ch));
    for (const key of ["trig","rel","r","dlay"])
      assert.equal(settings.filt[ch][key],studioFilters(demo)[ch][key]);
    const path = `kits/${slot}/${ch}.wav`;
    const wav = await zip.file(path).async("nodebuffer");
    assert.deepEqual(wav,await readFile(new URL("SD-CARD-CONTENT/"+path,root)));
    assert.equal(wav.toString("ascii",0,4),"RIFF");
    assert.equal(wav.readUInt16LE(20),1);
    assert.equal(wav.readUInt16LE(22),1);
    assert.equal(wav.readUInt32LE(24),44100);
    assert.equal(wav.readUInt16LE(34),16);
    assert.equal(wav.readUInt32LE(40),wav.length-44);
    assert.equal(wav.readInt16LE(44),0);
    assert.equal(wav.readInt16LE(wav.length-2),0);
    let peak = 0;
    for (let i=44;i<wav.length;i+=2) peak=Math.max(peak,Math.abs(wav.readInt16LE(i)));
    assert(peak>8000 && peak<30000);
    hashes.add(createHash("sha256").update(wav).digest("hex"));
  }
}
assert.equal(hashes.size,40);
console.log("Studio pack verified. Five patterns, 40 distinct mono WAVs.");
