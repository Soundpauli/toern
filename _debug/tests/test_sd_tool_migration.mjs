import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
const html=readFileSync(new URL('../../tools/sdtool/index.html',import.meta.url),'utf8');
const block=html.slice(html.indexOf('// --- Legacy card migration'),html.indexOf('// --- End legacy card migration'));
const parentDir=p=>p.slice(0,p.lastIndexOf('/'))||'/';
const joinPath=(p,n)=>(p==='/'?'':p)+'/'+n;
const {migrationDestination,planCardMigration,executeCardMigration}=new Function('parentDir','joinPath',block+';return {migrationDestination,planCardMigration,executeCardMigration};')(parentDir,joinPath);
function card(files){
 const nodes=new Map([['/',{type:'dir'}]]),operations=[];
 for(const [path,size]of Object.entries(files)){
  let parent=parentDir(path);while(!nodes.has(parent)){nodes.set(parent,{type:'dir'});parent=parentDir(parent);}
  nodes.set(path,{type:'file',size});
 }
 return {nodes,operations,async listDir(path){
  if(nodes.get(path)?.type!=='dir')throw Error('Missing directory '+path);
  return [...nodes].filter(([p])=>p!=='/'&&parentDir(p)===path).map(([p,e])=>({name:p.split('/').pop(),...e}));
 },async mkdir(path){assert(!nodes.has(path));nodes.set(path,{type:'dir'});operations.push(['mkdir',path]);},async rename(from,to){
  assert(nodes.has(from));assert(!nodes.has(to),'never overwrite');nodes.set(to,nodes.get(from));nodes.delete(from);operations.push(['rename',from,to]);
 }};
}
assert.equal(migrationDestination('/42-H.TXT.bak'),'/patterns/42/42-H.txt.bak');
assert.equal(migrationDestination('/patterns/7.txt'),'/patterns/7/7.txt');
assert.equal(migrationDestination('/0/8.WAV'),'/kits/0/8.wav');
for(const path of ['/01.txt','/0.txt','/1000.txt','/1-A.txt','/1-I.txt','/samples/1.wav','/12/other.wav','/settings.txt','/pattern.tmp','/presets/11/001.pset'])assert.equal(migrationDestination(path),null,path);
const c=card({'/1.txt':11,'/1-B.txt':12,'/patterns/2-H.txt':13,'/autosaved.txt':14,'/autosaved.txt.bak':15,'/0/1.wav':16,'/23/8.wav':17,'/23/readme.txt':18,'/samples/Kick.wav':19,'/settings.txt':20});
const plan=await planCardMigration(c);
assert.equal(plan.moves.length,7);assert.equal(c.operations.length,0,'scan is read only');
await executeCardMigration(c,plan);
assert(c.nodes.has('/patterns/1/1-B.txt'));assert(c.nodes.has('/patterns/2/2-H.txt'));assert(c.nodes.has('/kits/0/1.wav'));assert(c.nodes.has('/kits/23/8.wav'));assert(c.nodes.has('/23/readme.txt'));assert(c.nodes.has('/23'));assert(c.nodes.has('/settings.txt'));
assert.equal((await planCardMigration(c)).moves.length,0,'rerun is idempotent');
// Existing canonical data and multiple legacy sources are all left untouched.
const conflicts=card({'/1.txt':1,'/patterns/1/1.txt':2,'/2.txt':3,'/patterns/2.txt':4,'/3/1.wav':5,'/kits/3/1.wav':6,'/4.txt':7,'/patterns/4':8});
const conflictPlan=await planCardMigration(conflicts);
assert.equal(conflictPlan.moves.length,0);assert.equal(conflictPlan.skipped.length,5);
assert.equal(conflicts.operations.length,0);
// Revalidate after review; a new destination or changed source blocks the move.
for(const kind of ['destination','source']){
 const race=card({'/5.txt':11}),p=await planCardMigration(race);
 if(kind==='destination'){race.nodes.set('/patterns',{type:'dir'});race.nodes.set('/patterns/5',{type:'dir'});race.nodes.set('/patterns/5/5.txt',{type:'file',size:22});}
 else race.nodes.set('/5.txt',{type:'file',size:12});
 await assert.rejects(executeCardMigration(race,p));assert(race.nodes.has('/5.txt'));assert(!race.operations.some(o=>o[0]==='rename'));
}
// Stop on first I/O failure and report exactly what completed; a new scan resumes.
const partial=card({'/6.txt':1,'/7.txt':2}),p=await planCardMigration(partial),rename=partial.rename;
partial.rename=async(from,to)=>{if(from==='/7.txt')throw Error('USB lost');return rename.call(partial,from,to);};
await assert.rejects(executeCardMigration(partial,p),err=>err.completedMoves.length===1&&err.message==='USB lost');
assert.equal((await planCardMigration(partial)).moves.length,1);
const failure=card({'/8.txt':1});failure.listDir=async()=>{throw Error('read failed');};await assert.rejects(planCardMigration(failure),/read failed/);
console.log('PASS: migration planning, A–H/recovery/kit paths, unrelated files, collisions, blocked folders, review-time races, idempotency, interruption/resume and scan failure.');
