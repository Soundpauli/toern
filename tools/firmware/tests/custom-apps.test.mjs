import test from 'node:test';
import assert from 'node:assert/strict';
import { zipSync, strToU8 } from 'fflate';
import { readAppZip } from '../custom-apps.js';

const root = 'platformio/apps/rings/';
const contents = {'app.cpp':'#include "toern_app_rings.ino"', 'toern_app_rings.ino':'// Edited source', 'README.md':'Grüße'};
function archive(entries) {
  return new Blob([zipSync(Object.fromEntries(entries.map(([name,text])=>[name,strToU8(text)])))]);
}
const files = Object.entries(contents).map(([name,text])=>[root+name,text]);

test('downloads import with exact edited file contents', async () => {
  const app = await readAppZip(archive(files));
  assert.equal(app.slug,'rings');
  assert.deepEqual(Object.fromEntries(app.files.map(f=>[f.name,f.content])),contents);
});

test('rejects mixed folders, extra paths and oversized expanded content', async () => {
  for (const extra of [['platformio/apps/other/app.cpp','x'],[root+'../escape.h','x'],[root+'large.h','a'.repeat(400000)]]) {
    await assert.rejects(readAppZip(archive([...files,extra])));
  }
});
