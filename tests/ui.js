'use strict';
const $ = id => document.getElementById(id);
const names = {master:'MIDI-Master',slave:'MIDI-Slave',ppqn:'PPQN-Slave'};
const ports = {serial:'TŒRN · Fernsteuerung',input:'TŒRN · USB-Stereo-Eingang',output:'Mac · Kopfhörerausgang',midi_in:'Mac · MIDI-Eingang für externe Clock-Messung',midi_out:'Mac · MIDI-Ausgang'};
function element(tag, text) {
  const item = document.createElement(tag);
  if (text !== undefined) item.textContent = text;
  return item;
}
async function request(path, data) {
  const options = data === undefined ? {} : {method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(data)};
  const response = await fetch(path, options);
  const payload = await response.json();
  if (!response.ok) throw Error(payload.error || response.statusText);
  return payload;
}
function guard(fn) {
  return async () => { try { $('message').textContent=''; await fn(); } catch(e) { $('message').textContent=e.message; } };
}
function showPorts() {
  const has = mode => document.querySelector('input[value="'+mode+'"]').checked;
  const external = $('external');
  external.parentElement.hidden = !has('master') || !$('midi_in') || $('midi_in').options.length < 2;
  for (const [key,visible] of Object.entries({
    output:has('ppqn'), midi_out:has('slave'), midi_in:!external.parentElement.hidden && external.checked
  })) {
    if ($(key)) $(key).parentElement.hidden = !visible;
  }
}
document.querySelectorAll('input[name=mode],#external').forEach(input=>input.addEventListener('change',showPorts));
async function refresh() {
  const devices = await request('/api/devices');
  for (const [key,label] of Object.entries(ports)) {
    let select = $(key);
    if (!select) {
      const field=element('label',label); select=element('select');select.id=key;
      field.append(select);$('ports').append(field);
    }
    const before=select.value;
    select.replaceChildren(new Option('Anschluss wählen',''));
    for (const item of devices[key]) select.add(new Option(item.name ?? item,item.id ?? item));
    if (before && [...select.options].some(o=>o.value===before)) select.value=before;
    else {
      const match=[...select.options].filter(o=>(key==='input' ? /teensy|tœrn|toern/i : key==='output' ? /headphone|kopfhörer|external headphones/i : /^$/).test(o.text));
      if(match.length===1) select.value=match[0].value;
      else if(key==='serial' && devices.serial.length===1) select.selectedIndex=1;
    }
  }
  showPorts();
}
function link(text, path) { const a=element('a',text);a.href=path;a.target='_blank';return a; }
function badge(value) {const item=element('span',value);item.className='status '+value;return item;}
let latestView='';
async function poll() {
  const {rows,busy}=await request('/api/runs');
  $('start').disabled=busy;$('cancel').disabled=!busy;
  const history=$('history'), selected=history.value;
  history.replaceChildren(...rows.map(r=>new Option(r.id+' · '+r.status,r.id)));
  if(rows.some(r=>r.id===selected))history.value=selected;
  if(!history.value){$('summary').textContent='Noch keine Läufe.';return;}
  const id=history.value, base='/results/'+id+'/';
  const report=await request(base+'report.json');
  if(history.value!==id)return;
  $('restore').hidden=busy || !rows.find(r=>r.id===id)?.pending;
  $('manualSetup').hidden = !report.waiting_setup || !busy;
  const version=JSON.stringify(report);
  if(version===latestView)return;
  latestView=version;
  $('summary').replaceChildren(element('p',report.phase+' · '+(report.selection.seconds===30?'30-s-Probelauf':'90-Minuten-Test')),badge(report.status));
  for (const issue of [report.error, report.restore_error]) if(issue)$('summary').append(element('p',issue==='DISABLED'?'Dieser frühere Lauf endete vor der Messung: MCP war in der Firmware deaktiviert. Ein neuer Lauf unterstützt die manuelle Einrichtung.':issue));
  $('summary').append(' ',link('Gesamtbericht (JSON)',base+'report.json'));
  // Keep clip players alive during polling, so listening doesn't restart.
  const result=$('results');
  if(result.dataset.id!==id){result.replaceChildren();result.dataset.id=id;}
  for(const p of report.profiles){
    let article=document.getElementById('profile-'+p.mode);
    if(!article){article=element('article');article.id='profile-'+p.mode;article.append(element('h3',names[p.mode]),element('div'),element('progress'),element('div'));result.append(article);}
    const [,stats,progress,events]=article.children;
    progress.max=report.selection.seconds;progress.value=p.seconds;
    stats.replaceChildren(badge(p.status),' · '+Math.floor(p.seconds)+' / '+progress.max+' s');
    if(p.metrics)stats.append(' · '+(p.metrics.ticks==null?'USB-Audiotakt · MIDI OUT ungemessen':p.metrics.ticks+' Pulse')+(p.metrics.cpu_percent==null?' · CPU ungemessen':' · Audio-CPU '+p.metrics.cpu_percent+' %')+' · USB '+p.metrics.peak_dbfs+' dBFS');
    if(p.page_changes) stats.append(' · '+p.page_changes+' Seitenwechsel');
    if(p.pilot)stats.append(' · Vorabcheck '+p.pilot.median_ms+' ms/Viertel');
    if(!article.querySelector('footer') && p.started){const f=element('footer');f.append(link('Messwerte (JSONL)',base+p.mode+'/last/metrics.jsonl'));article.append(f);}
    for(const ev of p.events.slice(events.childElementCount)){
      const item=element('div');item.append(element('p',ev.level+' · '+(ev.stage || '')+' '+ev.seconds+' s · '+ev.reason+(ev.value!=null?' · '+JSON.stringify(ev.value):'')));
      events.append(item);
    }
    p.events.forEach((ev,i)=>{
      const item=events.children[i];
      if(ev.ready && !item.querySelector('audio')){
        const player=element('audio');player.controls=true;player.preload='none';player.src=base+p.mode+'/'+ev.clip;item.append(player);
      }
    });
  }
}
$('refresh').onclick=guard(refresh);
$('start').onclick=guard(async()=>{
  const data={auto_kit:$('auto_kit').checked,seconds:Number($('duration').value),modes:[...document.querySelectorAll('input[name=mode]:checked')].map(i=>i.value)};
  for(const key of Object.keys(ports)){const val=$(key).value;data[key]=['input','output'].includes(key)&&val!==''?Number(val):val;}
  if ($('midi_in').parentElement.hidden) data.midi_in='';
  else if (!data.midi_in) throw Error('Für die externe Clock-Messung einen MIDI-Eingang wählen.');
  $('start').disabled=true;
  const run=await request('/api/start',data);await poll();$('history').value=run.id;await poll();
});
$('ready').onclick=guard(async()=>{await request('/api/ready',{id:$('history').value});await poll();});
$('cancel').onclick=guard(async()=>{await request('/api/cancel',{});await poll();});
$('restore').onclick=guard(async()=>{await request('/api/restore',{id:$('history').value});await poll();});
$('history').onchange=guard(poll);
(async()=>{await guard(refresh)();for(;;){try{await poll();}catch(e){$('message').textContent=e.message;}await new Promise(r=>setTimeout(r,1500));}})();
