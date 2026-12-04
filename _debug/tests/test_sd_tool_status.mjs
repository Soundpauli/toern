import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
const html=readFileSync(new URL('../../tools/sdtool/index.html',import.meta.url),'utf8');
const block=html.slice(html.indexOf('let bannerHideTimer'),html.indexOf('function fmtXferBytes'));
class Element {
 children=[];style={setProperty:(name,value)=>insets.set(name,value)};attributes={};offsetHeight=52;name='';
 set className(value){this.name=value;} get className(){return this.name;}
 classList={contains:name=>this.name.split(' ').includes(name),remove:name=>{this.name=this.name.split(' ').filter(x=>x!==name).join(' ');}};
 replaceChildren(){this.children=[];}append(...elements){this.children.push(...elements);}setAttribute(k,v){this.attributes[k]=v;}
}
const timers=new Map(),insets=new Map(),banner=new Element(),progress=new Element();let id=0;
const show=new Function('bannerEl','$','document','setTimeout','clearTimeout',block+';return showBanner;')(banner,()=>progress,{createElement:()=>new Element(),documentElement:new Element()},cb=>{timers.set(++id,cb);return id;},id=>timers.delete(id));
show('Saved',true);assert.equal(timers.size,1);assert.equal(banner.attributes.role,'status');
show('<read failed>',false);assert.equal(timers.size,0,'older success timer cannot hide new error');assert.equal(banner.attributes.role,'alert');assert.equal(banner.children[0].textContent,'Error: <read failed>');assert.equal(insets.get('--status-height'),'52px');
progress.className='xfer show';show('Retry failed',false);assert.equal(insets.get('--status-height'),'104px');
banner.children[1].onclick();assert(!banner.classList.contains('show'));assert.equal(insets.get('--notice-height'),'0px');assert.equal(insets.get('--status-height'),'52px');
console.log('PASS: highlighted status/error semantics, safe message text, dismiss, stale-timer cancellation and stacked progress/notice spacing.');
