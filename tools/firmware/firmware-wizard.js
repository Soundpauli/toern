const API = '/api/firmware';
const SESSION_KEY = 'toern-firmware-build-v1';
const el = (tag, text, props = {}) => Object.assign(document.createElement(tag), { ...(text === undefined ? {} : {textContent:text}), ...props });
export const defaultConfig = (channel = 'default', hardware = 'normal') => ({channel, hardware, apps:channel === 'beta' ? ['AGEN','TCHY','LAUNCHPAD','REMOTE'] : [], usbHost:channel === 'beta', mcp:false, reverb:0, audioBlocks:96, sliders:true, sliderLeds:false});
export async function api(route, options) {
  const response = await fetch(API+route, options);
  const body = await response.json();
  if (!response.ok) throw new Error(body.error || `HTTP ${response.status}`);
  return body;
}
export function mountFirmwareWizard(root, {onInvalidate, onReady, onBusy}) {
  const dialog = el('dialog', undefined, {className:'firmware-dialog', ariaLabel:'Choose your firmware'});
  const heading = el('h2', 'Choose your firmware');
  heading.id = 'firmwareWizardHeading';
  dialog.setAttribute('aria-labelledby',heading.id);
  const stepText = el('p', '', {className:'firmware-step'});
  const content = el('div', undefined, {className:'firmware-fields'});
  const notice = el('p', '', {className:'firmware-notice', role:'status'});
  const nav = el('div', undefined, {className:'teensy-buttons'});
  const back = el('button', 'Back', {type:'button', className:'teensy-btn secondary'});
  const next = el('button', 'Next', {type:'button', className:'teensy-btn'});
  const close = el('button', 'Close', {type:'button', className:'teensy-btn secondary'});
  nav.append(back, next, close);
  dialog.append(heading, stepText, content, notice, nav);
  const summary = el('p','Loading firmware catalogue…', {className:'firmware-summary'});
  const choose = el('button','Choose firmware', {type:'button', className:'teensy-btn', disabled:true});
  const progress = el('p','', {role:'status', className:'firmware-notice'});
  const download = el('a','Download HEX', {hidden:true, className:'firmware-download'});
  const log = el('details');
  const logHeading = el('summary','Compiler output');
  const output = el('pre');
  log.hidden = true;
  log.append(logHeading,output);
  root.append(summary,choose,progress,download,log,dialog);
  let catalog, selected=defaultConfig(), draft, step=0, generation=0, waiting=false, flashing=false, timer;
  const setBusy = () => onBusy?.(dialog.open || waiting);
  function button(label, active, handler, description) {
    const b=el('button',undefined,{type:'button',className:'firmware-choice'+(active?' selected':'')});
    b.setAttribute('aria-pressed',String(active));
    b.append(el('strong',label),el('span',description));
    b.addEventListener('click',handler);content.append(b);
  }
  function field(label, key, values) {
    const wrap=el('label',label);
    const select=el('select');
    for (const [value,name] of values) select.append(el('option',name,{value:String(value),selected:String(draft[key])===String(value)}));
    select.addEventListener('change',()=>{draft[key]=Number(select.value);});
    wrap.append(select);content.append(wrap);
  }
  function check(label,key,help) {
    const wrap=el('label',undefined,{className:'firmware-check'});
    const box=el('input',undefined,{type:'checkbox',checked:draft[key]});
    box.addEventListener('change',()=>{draft[key]=box.checked;if(!draft.usbHost)draft.apps=draft.apps.filter(a=>a!=='LAUNCHPAD');if(!draft.sliders)draft.sliderLeds=false;render();});
    wrap.append(box,el('span',label+(help?' — '+help:'')));content.append(wrap);
  }
  function render() {
    content.replaceChildren();notice.textContent='';
    stepText.textContent=`${step+1} / 4 · ${['Version','Hardware','Apps & features','Review'][step]}`;
    back.disabled=step===0;next.textContent=step===3?'Build this firmware':'Next';
    if(step===0) {
      for(const channel of ['default','beta']) {
        const release=catalog.channels[channel];
        button(`${release.label} · ${release.version}`,draft.channel===channel,()=>{draft=defaultConfig(channel,draft.hardware);render();},channel==='default'?'Original firmware from 782d781. Integrated functions. Recommended for regular use.':'Current apps branch. Choose your own apps and features. Experimental combinations may exceed memory.');
      }
    } else if(step===1) {
      button('Normal',draft.hardware==='normal',()=>{draft.hardware='normal';draft.sliderLeds=false;render();},'Built-in capacitive touch pads.');
      button('Modular / MODULR',draft.hardware==='modular',()=>{draft.hardware='modular';render();},'External grounded touch buttons and optional NeoSliders.');
    } else if(step===2) {
      content.append(el('h3',draft.channel==='beta'?'Apps':'Original integrated firmware'));
      if(draft.channel==='beta') {
        const buttons=el('div',undefined,{className:'teensy-buttons'});
        for(const [label,apps]of [['Default apps',catalog.defaultApps],['No apps',[]]]) {
          const b=el('button',label,{type:'button',className:'teensy-btn secondary'});
          b.addEventListener('click',()=>{draft.apps=[...apps];if(apps.includes('LAUNCHPAD'))draft.usbHost=true;render();});buttons.append(b);
        }
        content.append(buttons);
        for(const app of catalog.apps) {
          const label=el('label',undefined,{className:'firmware-check'});
          const box=el('input',undefined,{type:'checkbox',checked:draft.apps.includes(app.id)});
          box.addEventListener('change',()=>{draft.apps=draft.apps.filter(a=>a!==app.id);if(box.checked)draft.apps.push(app.id);if(box.checked&&app.id==='LAUNCHPAD')draft.usbHost=true;render();});
          label.append(box,el('span',`${app.name} — ${app.description}`));content.append(label);
        }
        content.append(el('p','FIRE is archived and unavailable. REMOTE with USB-HOST off can act as CONTROLLER only.'));
      } else content.append(el('p','This release keeps the original built-in functions. Individual app selection is available in beta.'));
      content.append(el('h3','Features'));
      check('USB-HOST','usbHost','NOVATION requires this; REMOTE uses it on MAIN');
      check('Computer / MCP remote','mcp','serial control; uses additional RAM1');
      field('Reverb quality','reverb',[[0,'Light (recommended)'],[1,'Balanced'],[2,'Full (high RAM1 use)']]);
      field('Audio memory blocks','audioBlocks',[[64,'64'],[96,'96 (default)'],[128,'128']]);
      if(draft.hardware==='modular') {
        check('NeoSliders','sliders');
        if(draft.sliders)check('NeoSlider LEDs','sliderLeds');
      }
    } else {
      const release=catalog.channels[draft.channel];
      content.append(el('h3',`${release.label} ${release.version} · ${draft.hardware==='normal'?'Normal':'Modular'}`));
      const names=catalog.apps.filter(a=>draft.apps.includes(a.id)).map(a=>a.name);
      content.append(el('p',draft.channel==='beta'?`Apps: ${names.join(', ')||'none — basic framework'}`:'Original integrated firmware from 782d781.'));
      content.append(el('p',`USB-HOST ${draft.usbHost?'on':'off'} · MCP ${draft.mcp?'on':'off'} · Reverb ${['light','balanced','full'][draft.reverb]} · ${draft.audioBlocks} audio blocks`));
      content.append(el('p','A cached matching HEX is used immediately. New combinations compile on the server and can take several minutes. Only a successful build can be downloaded or flashed.'));
      const details=el('details');details.append(el('summary','Source & compiler flags'));
      const flags={TOERN_EXT_TOUCH:Number(draft.hardware==='modular'),TOERN_LAUNCHPAD_HOST:Number(draft.usbHost&&(draft.channel==='default'||draft.apps.includes('LAUNCHPAD'))),TOERN_REMOTE_CONTROL:Number(draft.mcp),TOERN_TREEVERB_QUALITY:draft.reverb,TOERN_AUDIO_MEMORY_BLOCKS:draft.audioBlocks,TOERN_NEOSLIDERS:Number(draft.sliders),TOERN_NEOSLIDER_LEDS:Number(draft.sliderLeds)};
      if(draft.channel==='beta'){flags.TOERN_USB_HOST=Number(draft.usbHost);for(const app of catalog.apps)flags[app.flag]=Number(draft.apps.includes(app.id));flags.TOERN_APP_FIRE=0;}
      details.append(el('pre',`816 MHz · USB MIDI / Audio / Serial · smallest-code optimization\nSource: ${release.branch}\nCommit: ${release.commit}\nSnapshot: ${release.source}\n\n`+Object.entries(flags).map(([k,v])=>`${k}=${v}`).join('\n')));content.append(details);
    }
  }
  function show() {if(!catalog||flashing)return;draft=structuredClone(selected);step=0;render();dialog.showModal();setBusy();}
  async function track(job, token) {
    if(token!==generation)return;
    const base=`${catalog.channels[selected.channel].label} ${catalog.channels[selected.channel].version} · ${selected.hardware==='normal'?'Normal':'Modular'}`;
    const appNames=catalog.apps.filter(a=>selected.apps.includes(a.id)).map(a=>a.name);
    summary.textContent=base+' · '+(selected.channel==='beta'?(appNames.join(', ')||'basic framework'):'original integrated functions');
    if(job.status==='ready') {
      waiting=false;setBusy();progress.textContent='Build ready. Checking firmware…';
      output.textContent=job.log||'';log.hidden=!output.textContent;
      try {
        await onReady(job,`${API}/jobs/${job.id}/firmware.hex`);
        if(token!==generation)return;
        const free=job.memory?.match(/RAM1:.*free for local variables:\s*(\d+)/);
        progress.textContent='Ready to download or upload to your Teensy.'+(free?`\nRAM1 headroom: ${(Number(free[1])/1024).toFixed(1)} KB free.`:'');
        download.href=`${API}/jobs/${job.id}/firmware.hex`;download.download=`toern-${selected.channel}-${selected.hardware}-${job.id.slice(0,12)}.hex`;download.hidden=false;
      } catch(error) {if(token===generation)progress.textContent='Could not load firmware: '+error.message;}
    } else if(job.status==='failed') {
      waiting=false;setBusy();progress.textContent=job.error;output.textContent=job.log||'';log.hidden=!output.textContent;
    } else {
      waiting=true;setBusy();progress.textContent=job.status==='queued'?`Queued${job.position?' · position '+job.position:''}. You can leave this dialog closed while the server builds.`:'Compiling your selected firmware on the server…';
      timer=setTimeout(async()=>{try{await track(await api('/jobs/'+job.id),token);}catch(e){if(token===generation){waiting=false;setBusy();progress.textContent='Build status unavailable. Reopen Choose firmware to resume: '+e.message;}}},2000);
    }
  }
  async function requestBuild() {
    selected=structuredClone(draft);const token=++generation;clearTimeout(timer);download.hidden=true;log.hidden=true;
    onInvalidate();progress.textContent='Requesting build…';dialog.close();waiting=true;setBusy();
    try {const job=await api('/jobs',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(selected)});try{sessionStorage.setItem(SESSION_KEY,JSON.stringify({id:job.id,config:job.config,source:job.release.source}));}catch{}await track(job,token);}
    catch(e){if(token===generation){waiting=false;setBusy();progress.textContent=e.message;}}
  }
  choose.addEventListener('click',show);
  back.addEventListener('click',()=>{step--;render();});
  next.addEventListener('click',()=>{if(step<3){step++;render();}else requestBuild();});
  close.addEventListener('click',()=>dialog.close());dialog.addEventListener('close',setBusy);
  async function init() {
    try {
      catalog=await api('/catalog');choose.disabled=false;
      summary.textContent=`Default ${catalog.channels.default.version} · Normal`;
      // Loading a page never starts a new compile. These four builds are warmed on deployment.
      let cached=catalog.defaults?.default?.normal;
      try{const saved=JSON.parse(sessionStorage.getItem(SESSION_KEY));if(saved&&catalog.channels[saved.config.channel]?.source===saved.source){cached=saved.id;selected=saved.config;}}catch{}
      if(cached) await track(await api('/jobs/'+cached),++generation);
      else progress.textContent='Choose your firmware to build or load a matching HEX.';
    } catch(e){summary.textContent='Firmware catalogue unavailable: '+e.message;choose.textContent='Retry catalogue';choose.disabled=false;choose.onclick=()=>{choose.onclick=null;choose.textContent='Choose firmware';init();};}
  }
  init();
  return {get busy(){return dialog.open||waiting;},setFlashing(value){flashing=value;choose.disabled=value;}};
}
