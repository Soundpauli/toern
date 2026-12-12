#!/usr/bin/env node
/** The firmware catalog labels immutable build sources, not the current sketch. */
import {readFileSync,writeFileSync} from 'node:fs';
const data=JSON.parse(readFileSync(new URL('./public/firmware-releases.json',import.meta.url)));
if(data.channels.default.commit!=='782d78106e845061f468d0ef859ed731369d4dae')throw Error('Default firmware must remain pinned to 782d781');
for(const c of ['default','beta'])if(!/^[a-f0-9]{64}$/.test(data.channels[c].source))throw Error('Missing source digest');
writeFileSync(new URL('./public/firmware-version.json',import.meta.url),JSON.stringify({version:data.channels.default.version,beta:data.channels.beta.version},null,2)+'\n');
console.log('Verified pinned Default / Beta firmware sources.');
