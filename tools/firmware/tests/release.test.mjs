import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { FirmwareFile } from '../Teensy-Loader.js';
const read = path => readFileSync(new URL(path, import.meta.url));

test('current standard 3.05 is default; both panel variants are non-beta', () => {
  const html = read('../index.html').toString();
  const main = read('../main.js').toString();
  assert.match(html, /value="stable" id="firmwareStable" checked/);
  assert.match(html, /value="stable-modulr"/);
  assert.equal((html.match(/name="firmware"/g) || []).length, 2);
  assert.doesNotMatch(html, /beta|v3\.0(?!5)/i);
  assert.doesNotMatch(main, /firmwareBeta|betaWarning|Beta|toern_firmware_3\.0\.ino/);
  assert.match(main, /toern_firmware_3\.05\.ino\.hex/);
  assert.match(main, /toern_firmware_3\.05_modulr\.ino\.hex/);
  assert.deepEqual(JSON.parse(read('../public/firmware-version.json')), {version:'v3.05'});
});

test('both standard HEX files are current 3.05 builds and load in the real flasher', async () => {
  for (const [file,env] of [['toern_firmware_3.05.ino.hex','teensy41-no-usbhost'],['toern_firmware_3.05_modulr.ino.hex','teensy41-modulr-no-usbhost']]) {
    const data = read('../public/'+file);
    // Validate Intel HEX checksums and the embedded release tag independently.
    const payload=[];
    for (const line of data.toString().trim().split(/\r?\n/)) {
      assert.equal(line[0], ':');
      const record=Buffer.from(line.slice(1),'hex');
      assert.equal([...record].reduce((a,b)=>a+b,0)&255,0);
      if(record[3]===0) payload.push(record.subarray(4,4+record[0]));
    }
    assert.ok(Buffer.concat(payload).includes(Buffer.from('v3.05\0')));
    const blocks=await new FirmwareFile(data,file,0x0478).buildBlocks();
    assert.ok(blocks.mainBlocks.length>0,env);
    assert.equal(blocks.loaderBlocks.length,0);
  }
});
