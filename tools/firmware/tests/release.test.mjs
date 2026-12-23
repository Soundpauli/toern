import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { defaultConfig } from '../firmware-wizard.js';
import { FirmwareFile } from '../Teensy-Loader.js';
const read = path => readFileSync(new URL(path, import.meta.url));

test('default is pinned to 782d781; beta uses a separate apps snapshot', () => {
  const releases = JSON.parse(read('../public/firmware-releases.json'));
  assert.equal(releases.channels.default.commit, '782d78106e845061f468d0ef859ed731369d4dae');
  assert.equal(releases.channels.default.version, 'v3.05');
  assert.equal(releases.channels.beta.version, 'v3.11c');
  assert.equal(releases.channels.beta.commit, 'ca6d2fe6b2a51fb7159bee3389624e8685ec65d5');
  assert.notEqual(releases.channels.default.source,releases.channels.beta.source);
  assert.deepEqual(releases.defaultApps,['AGEN','TCHY','LAUNCHPAD','REMOTE','LOOPER','SCRIBE']);
  for (const hardware of ['normal','modular']) {
    assert.deepEqual(defaultConfig('beta',hardware).apps,releases.defaultApps);
    assert.deepEqual(defaultConfig('default',hardware).apps,[]);
  }
  for (const id of releases.defaultApps) {
    assert.ok(releases.apps.some(app => app.flag === 'TOERN_APP_' + id));
  }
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
