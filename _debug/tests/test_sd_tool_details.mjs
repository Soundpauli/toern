import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
const html=readFileSync(new URL('../../tools/sdtool/index.html',import.meta.url),'utf8');
const code=html.slice(html.indexOf('// --- Selected item details ---'),html.indexOf('function ensureSelectedVisible()'))+
 html.slice(html.indexOf('function activateSelected()'),html.indexOf('async function refresh()'));
class Element{children=[];textContent='';appendChild(e){this.children.push(e);}append(...nodes){this.children.push(...nodes);}replaceChildren(){this.children=[];}}
const panel=new Element(),state={connected:true,busy:false,selected:0},calls=[];
const files=[{type:'file',name:'pattern.txt',size:10},{type:'file',name:'<kick>.wav',size:100,duration_ms:2500},{type:'dir',name:'samples'}];
let nameButtons=[];
let countCalls=0;
const client={async listDir(path,hide){assert.equal(hide,false);countCalls++;return [{name:'kick.wav',type:'file'},{name:'.hidden',type:'file'},{name:'nested',type:'dir'},{name:'..',type:'up'}];}};
const listEl={set innerHTML(html){this.html=html;nameButtons=files.map((_,i)=>({dataset:{idx:String(i)}}));},querySelectorAll:selector=>selector==='.name'?nameButtons:[]};
const functions=new Function('env',`
 const {state,sortedEntries,entryFullPath,listEl,$,document,isWav,fmtSize,playPath,download,navigate,maybeAutoplaySelected,updateClipboardBar,requireSd,showBanner,parentDir}=env;
 ${code}
 return {renderList,activateSelected,folderContents};
` )({state,sortedEntries:()=>files,entryFullPath:e=>'/'+e.name,listEl,$:()=>panel,document:{createElement:()=>new Element()},isWav:n=>n.endsWith('.wav'),fmtSize:n=>n+' B',playPath:(...a)=>calls.push(['play',...a]),download:(...a)=>calls.push(['download',...a]),navigate:p=>calls.push(['navigate',p]),maybeAutoplaySelected(){},updateClipboardBar(){},requireSd:()=>client,parentDir:p=>p.slice(0,p.lastIndexOf('/'))||'/',showBanner:(...a)=>calls.push(['error',...a])});
functions.renderList();nameButtons[0].onclick();assert.deepEqual(calls,[],'click must not fetch or download');
assert(panel.children.some(e=>e.textContent==='Download'));
functions.activateSelected();assert.deepEqual(calls,[],'Enter on non-audio shows details');
nameButtons[1].onclick();assert.equal(state.selected,1);assert.deepEqual(calls,[]);
const details=panel.children.find(e=>e.children.some(x=>x.textContent==='Path'));
assert(details.children.some(e=>e.textContent==='<kick>.wav'),'names are DOM text');
assert(details.children.some(e=>e.textContent==='2.50 s'));
panel.children.find(e=>e.textContent==='Download').onclick();assert.equal(calls.at(-1)[0],'download');
nameButtons[2].onclick();
assert.notEqual(calls.at(-1)[0],'navigate','folder click inspects before opening');
await new Promise(setImmediate);
const folderDetails=panel.children.find(e=>e.children.some(x=>x.textContent==='Path'));
const value=label=>folderDetails.children[folderDetails.children.findIndex(x=>x.textContent===label)+1].textContent;
assert.equal(value('Files'),'2');assert.equal(value('Folders'),'1');assert.equal(value('Total items'),'3');assert.equal(value('Name'),'samples');
functions.renderList();await new Promise(setImmediate);assert.equal(countCalls,1,'rerender reuses count request');
panel.children.find(e=>e.textContent==='Open folder').onclick();assert.deepEqual(calls.at(-1),['navigate','/samples']);
nameButtons[2].ondblclick();assert.deepEqual(calls.at(-1),['navigate','/samples']);
console.log('PASS: actual filename click selects and shows safe metadata without downloading; explicit download, WAV duration folder counts, hidden files, cached reads and explicit/double-click folder opening work.');

const emptyClient={listDir:async()=>[]};
assert.deepEqual(await functions.folderContents(emptyClient,'/empty'),{files:0,folders:0});
let retries=0;
const failingClient={listDir:async()=>{retries++;throw Error('USB lost');}};
await assert.rejects(functions.folderContents(failingClient,'/bad'),/USB lost/);
await assert.rejects(functions.folderContents(failingClient,'/bad'),/USB lost/);
assert.equal(retries,2,'failed counts can retry');
let finish;
files[2].name='later';client.listDir=()=>new Promise(resolve=>{finish=resolve;});
nameButtons[2].onclick();nameButtons[0].onclick();
finish([{name:'old.wav',type:'file'}]);await new Promise(setImmediate);
assert(panel.children.some(e=>e.textContent==='Download'),'stale folder counts cannot replace new file details');
console.log('PASS: empty folders, retry after failed reads, and stale asynchronous selection protection.');

const listedEmpty={listDir:async path=>{if(path==='/')return [{name:'empty',type:'dir'}];throw Error('ERR NOT_FOUND');}};
assert.deepEqual(await functions.folderContents(listedEmpty,'/empty'),{files:0,folders:0},'listed empty-folder compatibility does not report an error');
const deleted={listDir:async path=>{if(path==='/')return [];throw Error('ERR NOT_FOUND');}};
await assert.rejects(functions.folderContents(deleted,'/gone'),/ERR NOT_FOUND/,'missing directories are not reported as empty');
const notDirectory={listDir:async path=>{if(path==='/')return [{name:'file',type:'file'}];throw Error('ERR NOT_FOUND');}};
await assert.rejects(functions.folderContents(notDirectory,'/file'),/ERR NOT_FOUND/);
console.log('PASS: listed empty-folder NOT_FOUND compatibility, deleted-folder and non-directory distinctions.');
