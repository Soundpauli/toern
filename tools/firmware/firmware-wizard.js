import { savedApps, readAppZip } from './custom-apps.js';
const API = '/api/firmware';
const SESSION_KEY = 'toern-firmware-build-v1';
const el = (tag, text, props = {}) => Object.assign(document.createElement(tag), { ...(text === undefined ? {} : {textContent:text}), ...props });
const requiresUsbHost = app => app === 'LAUNCHPAD' || app === 'SMCMIX' || app === 'MIDIMAP';
export const defaultConfig = (channel = 'default', hardware = 'normal') => ({channel, hardware, apps:channel === 'beta' ? ['AGEN','TCHY','LAUNCHPAD','REMOTE','LOOPER'] : [], usbHost:channel === 'beta', mcp:false, reverb:0, audioBlocks:96, sliders:true, sliderLeds:false});
export async function api(route, options) {
  const response = await fetch(API+route, options);
  const body = await response.json();
  if (!response.ok) throw new Error(body.error || `HTTP ${response.status}`);
  return body;
}
export function mountFirmwareWizard(root, {onInvalidate, onReady, onBusy}) {
  const dialog = el('dialog', undefined, {className:'firmware-dialog'});
  const heading = el('h2', 'Customize firmware');
  heading.id = 'firmwareWizardHeading';
  dialog.setAttribute('aria-labelledby',heading.id);
  const stepText = el('p', '', {className:'firmware-step'});
  const content = el('div', undefined, {className:'firmware-fields'});
  const body = el('div', undefined, {className:'firmware-dialog-body'});
  body.append(content);
  const header = el('header', undefined, {className:'firmware-dialog-header'});
  const title = el('div');
  title.append(heading, stepText);
  const close = el('button', '×', {type:'button', className:'firmware-dialog-close', ariaLabel:'Close customization'});
  header.append(title, close);
  const notice = el('p', '', {className:'firmware-notice', role:'status'});
  const footer = el('footer', undefined, {className:'firmware-dialog-footer'});
  const nav = el('div', undefined, {className:'firmware-dialog-nav'});
  const back = el('button', 'Back', {type:'button', className:'teensy-btn secondary'});
  const next = el('button', 'Next', {type:'button', className:'teensy-btn'});
  nav.append(back, next);
  footer.append(notice, nav);
  dialog.append(header, body, footer);
  const summary = el('p','Looking for your update…', {className:'firmware-summary'});
  const choose = el('button','Customize firmware', {type:'button', className:'firmware-customize', disabled:true});
  const progress = el('p','', {role:'status', className:'firmware-notice'});
  const activity = el('progress',undefined,{hidden:true,ariaLabel:'Firmware build in progress',className:'firmware-activity'});
  const download = el('a','Download HEX', {hidden:true, className:'firmware-download'});
  const logToggle = el('button','Build details', {type:'button', className:'firmware-log-toggle', hidden:true});
  const output = el('pre', undefined, {id:'firmwareBuildOutput', hidden:true});
  logToggle.setAttribute('aria-controls', output.id);
  logToggle.setAttribute('aria-expanded', 'false');
  logToggle.addEventListener('click', () => {
    output.hidden = !output.hidden;
    logToggle.setAttribute('aria-expanded', String(!output.hidden));
  });
  function setBuildLog(text) {
    output.textContent = text;
    logToggle.hidden = !text;
    if (!text) {
      output.hidden = true;
      logToggle.setAttribute('aria-expanded', 'false');
    }
  }
  const models = el('div', undefined, {className:'firmware-model', role:'group', ariaLabel:'Instrument model'});
  const channels = document.getElementById('firmwareChannels');
  const modelStep = document.getElementById('modelStep');
  const installStep = document.getElementById('installStep');
  const actions = el('div', undefined, {className:'firmware-actions'});
  const tools = el('div', undefined, {className:'firmware-build-tools'});
  tools.append(download, logToggle);
  actions.append(choose, tools);
  const details = el('div', undefined, {className:'firmware-build', hidden:true});
  details.append(summary,progress,activity,actions,output);
  root.append(models,details,dialog);
  let catalog, selected=defaultConfig(), draft, step=0, generation=0, waiting=false, flashing=false, timer;
  let channelChosen=false, modelChosen=false;
  const channelLabel = channel => channel === 'default' ? 'Stable' : 'Beta';
  function addChoice(group, value, label, action) {
    const control = el('button',label,{type:'button', value});
    control.addEventListener('click',action);
    group.append(control);
  }
  for (const channel of ['default','beta']) {
    addChoice(channels,channel,channelLabel(channel),() => {
      if (channelChosen && selected.channel === channel) return;
      ++generation;
      clearTimeout(timer);
      waiting=false;
      selected=defaultConfig(channel);
      channelChosen=true;
      modelChosen=false;
      try { sessionStorage.removeItem(SESSION_KEY); } catch {}
      onInvalidate();
      setBusy();
    });
  }
  for (const hardware of ['normal','modular']) {
    addChoice(models,hardware,hardware === 'normal' ? 'Normal' : 'Modular',() => {
      draft = modelChosen ? {...selected,hardware} : defaultConfig(selected.channel,hardware);
      if (hardware === 'normal') draft.sliderLeds=false;
      modelChosen=true;
      requestBuild();
    });
  }
  function setBusy() {
    activity.hidden = !waiting;
    modelStep.hidden=!channelChosen;
    installStep.hidden=details.hidden=!modelChosen;
    for (const control of channels.children) {
      control.disabled=!catalog || flashing || dialog.open;
      control.setAttribute('aria-pressed',String(channelChosen && selected.channel === control.value));
    }
    for (const control of models.children) {
      control.disabled=flashing || dialog.open;
      control.setAttribute('aria-pressed',String(modelChosen && selected.hardware === control.value));
    }
    choose.disabled=flashing || waiting;
    onBusy?.(dialog.open || waiting || flashing || !modelChosen);
  }
  setBusy();
  function field(container, label, key, values) {
    const wrap=el('label',label);
    const select=el('select');
    for (const [value,name] of values) select.append(el('option',name,{value:String(value),selected:String(draft[key])===String(value)}));
    select.addEventListener('change',()=>{draft[key]=Number(select.value);});
    wrap.className = 'firmware-select';
    wrap.append(select);container.append(wrap);
  }
  function check(label,key,help) {
    const wrap=el('label',undefined,{className:'firmware-check'});
    const box=el('input',undefined,{type:'checkbox',name:key,checked:draft[key]});
    box.addEventListener('change',()=>{draft[key]=box.checked;if(!draft.usbHost)draft.apps=draft.apps.filter(a=>!requiresUsbHost(a));if(!draft.sliders)draft.sliderLeds=false;render();});
    wrap.append(box,el('span',label+(help?' — '+help:'')));content.append(wrap);
  }
  let availableApps = [];
  function customAppFields() {
    content.append(el('h4','Your apps'));
    for (const project of availableApps) {
      const row = el('label',undefined,{className:'firmware-check'});
      const checkbox = el('input',undefined,{type:'checkbox', checked:draft.customApps?.some(p=>p.slug===project.slug) || false});
      checkbox.addEventListener('change',()=>{
        draft.customApps = (draft.customApps || []).filter(p=>p.slug!==project.slug);
        if (checkbox.checked) draft.customApps.push(project);
      });
      row.append(checkbox,el('span',project.slug));
      content.append(row);
    }
    const label = el('label','Import an app ZIP', {className:'firmware-import'});
    const upload = el('input',undefined,{type:'file',accept:'.zip,application/zip'});
    upload.addEventListener('change',async()=>{
      if (!upload.files.length) return;
      const currentDraft = draft;
      next.disabled = true;
      try {
        const project = await readAppZip(upload.files[0]);
        if (draft !== currentDraft || !dialog.open) return;
        availableApps = [...availableApps.filter(p=>p.slug!==project.slug),project];
        draft.customApps = [...(draft.customApps || []).filter(p=>p.slug!==project.slug),project];
        render();
        notice.textContent = project.slug + ' imported and selected.';
      } catch (error) {
        notice.textContent = error.message;
      } finally {
        next.disabled = false;
      }
    });
    label.append(upload);
    content.append(label);
  }
  function render() {
    const active = document.activeElement;
    const focusedCheckbox = content.contains(active) && active.type === 'checkbox' ? active.name : '';
    content.replaceChildren();notice.textContent='';
    stepText.textContent=step===0 ? '1 / 2 · Apps and features' : '2 / 2 · Review';
    back.hidden=step===0;
    next.textContent=step===0 ? 'Review build' : 'Build this firmware';
    if(step===0) {
      content.append(el('h3',draft.channel==='beta'?'Apps':'Original integrated firmware'));
      if(draft.channel==='beta') {
        const buttons=el('div',undefined,{className:'teensy-buttons firmware-presets'});
        for(const [label,apps]of [['Default apps',catalog.defaultApps],['No apps',[]]]) {
          const b=el('button',label,{type:'button',className:'teensy-btn secondary'});
          b.addEventListener('click',()=>{draft.apps=[...apps];delete draft.customApps;if(apps.some(requiresUsbHost))draft.usbHost=true;render();});buttons.append(b);
        }
        content.append(buttons);
        const apps = el('div', undefined, {className:'firmware-app-grid'});
        for(const app of catalog.apps) {
          const label=el('label',undefined,{className:'firmware-check firmware-app'});
          const box=el('input',undefined,{type:'checkbox',name:app.id,checked:draft.apps.includes(app.id)});
          box.addEventListener('change',()=>{draft.apps=draft.apps.filter(a=>a!==app.id);if(box.checked)draft.apps.push(app.id);if(box.checked&&requiresUsbHost(app.id))draft.usbHost=true;render();});
          const description = el('span');
          description.append(el('strong', app.name), el('small', app.description));
          label.append(box, description);
          apps.append(label);
        }
        content.append(apps, el('p','REMOTE with USB-HOST off can act as CONTROLLER only.', {className:'firmware-hint'}));
        customAppFields();
      } else content.append(el('p','This release keeps the original built-in functions. Individual app selection is available in beta.'));
      content.append(el('h3','Features'));
      check('USB-HOST','usbHost','Required by USB-host mixer apps. REMOTE uses it on MAIN.');
      check('Computer / MCP remote','mcp','serial control; uses additional RAM1');
      const selects = el('div', undefined, {className:'firmware-select-grid'});
      field(selects,'Reverb quality','reverb',[[0,'Light (recommended)'],[1,'Balanced'],[2,'Full (high RAM1 use)']]);
      field(selects,'Audio memory blocks','audioBlocks',[[64,'64'],[96,'96 (default)'],[128,'128']]);
      content.append(selects);
      if(draft.hardware==='modular') {
        check('NeoSliders','sliders');
        if(draft.sliders)check('NeoSlider LEDs','sliderLeds');
      }
    } else {
      const release=catalog.channels[draft.channel];
      content.append(el('h3',`${channelLabel(draft.channel)} ${release.version} · ${draft.hardware==='normal'?'Normal':'Modular'}`));
      const names=catalog.apps.filter(a=>draft.apps.includes(a.id)).map(a=>a.name);
      names.push(...(draft.customApps || []).map(p=>p.slug));
      content.append(el('p',draft.channel==='beta'?`Apps: ${names.join(', ')||'none — basic framework'}`:'Original integrated firmware from 782d781.'));
      content.append(el('p',`USB-HOST ${draft.usbHost?'on':'off'} · MCP ${draft.mcp?'on':'off'} · Reverb ${['light','balanced','full'][draft.reverb]} · ${draft.audioBlocks} audio blocks`));
      content.append(el('p','A cached matching HEX is used immediately. New combinations compile on the server and can take several minutes. Only a successful build can be downloaded or flashed.'));
      const details=el('details');details.append(el('summary','Source & compiler flags'));
      const flags={TOERN_EXT_TOUCH:Number(draft.hardware==='modular'),TOERN_LAUNCHPAD_HOST:Number(draft.usbHost&&(draft.channel==='default'||draft.apps.includes('LAUNCHPAD'))),TOERN_REMOTE_CONTROL:Number(draft.mcp),TOERN_TREEVERB_QUALITY:draft.reverb,TOERN_AUDIO_MEMORY_BLOCKS:draft.audioBlocks,TOERN_NEOSLIDERS:Number(draft.sliders),TOERN_NEOSLIDER_LEDS:Number(draft.sliderLeds)};
      if(draft.channel==='beta'){flags.TOERN_USB_HOST=Number(draft.usbHost);for(const app of catalog.apps)flags[app.flag]=Number(draft.apps.includes(app.id));}
      for (const app of draft.customApps || []) flags['TOERN_APP_' + app.slug.toUpperCase()] = 1;
      details.append(el('pre',`816 MHz · USB MIDI / Audio / Serial · smallest-code optimization\nSource: ${release.branch}\nCommit: ${release.commit}\nSnapshot: ${release.source}\n\n`+Object.entries(flags).map(([k,v])=>`${k}=${v}`).join('\n')));content.append(details);
    }
    if (focusedCheckbox) {
      content.querySelector(`input[name="${CSS.escape(focusedCheckbox)}"]`)?.focus({preventScroll:true});
    }
  }
  function show() {if(!catalog||flashing)return;draft=structuredClone(selected);
    const projects = new Map((draft.customApps || []).map(p=>[p.slug,p]));
    for (const saved of savedApps()) projects.set(saved.slug,saved);
    availableApps = [...projects.values()];
    if (draft.customApps) draft.customApps = draft.customApps.map(p=>projects.get(p.slug));
    step=0;render();dialog.showModal();body.scrollTop=0;setBusy();}
  async function track(job, token) {
    if(token!==generation)return;
    const base=`${channelLabel(selected.channel)} ${catalog.channels[selected.channel].version} · ${selected.hardware==='normal'?'Normal':'Modular'}`;
    const appNames=catalog.apps.filter(a=>selected.apps.includes(a.id)).map(a=>a.name);
    appNames.push(...(selected.customApps || []).map(p=>p.slug));
    summary.textContent=base+' · '+(selected.channel==='beta'?(appNames.join(', ')||'basic framework'):'built-in features');
    if(job.status==='ready') {
      waiting=true;setBusy();progress.textContent='Build ready. Checking firmware…';
      setBuildLog(job.log || '');
      try {
        await onReady(job,`${API}/jobs/${job.id}/firmware.hex`);
        if(token!==generation)return;

        progress.textContent='Ready to update.';
        setBuildLog(['Build '+job.id,job.memory,job.log].filter(Boolean).join('\n'));
        download.href=`${API}/jobs/${job.id}/firmware.hex`;download.download=`toern-${selected.channel}-${selected.hardware}-${job.id.slice(0,12)}.hex`;download.hidden=false;
      } catch(error) {if(token===generation)progress.textContent='Could not load firmware: '+error.message;}
      finally {if(token===generation){waiting=false;setBusy();}}
    } else if(job.status==='failed') {
      waiting=false;setBusy();progress.textContent=job.error;setBuildLog(job.log || '');
    } else {
      waiting=true;setBusy();progress.textContent=job.status==='queued'?`Queued${job.position?' · position '+job.position:''}. Your update is being prepared.`:'Compiling your selected firmware on the server…';
      timer=setTimeout(async()=>{try{await track(await api('/jobs/'+job.id),token);}catch(e){if(token===generation){waiting=false;setBusy();progress.textContent='Build status unavailable. Choose your model again to retry: '+e.message;}}},2000);
    }
  }
  async function requestBuild() {
    if ((draft.customApps?.length || 0) > 8 || new Blob([JSON.stringify(draft)]).size > 524288) {
      notice.textContent = 'Select up to eight custom apps with a combined build request under 512 KB.';
      return;
    }
    selected=structuredClone(draft);const token=++generation;clearTimeout(timer);download.hidden=true;setBuildLog('');
    onInvalidate();summary.textContent='Preparing the update for your model…';progress.textContent='Requesting build…';if(dialog.open)dialog.close();waiting=true;setBusy();
    try {const job=await api('/jobs',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(selected)});if(token!==generation)return;try{sessionStorage.setItem(SESSION_KEY,JSON.stringify({id:job.id,config:selected,source:job.release.source}));}catch{}await track(job,token);}
    catch(e){if(token===generation){waiting=false;setBusy();progress.textContent=e.message;}}
  }
  choose.addEventListener('click',show);
  back.addEventListener('click',()=>{step--;render();body.scrollTop=0;next.focus();});
  next.addEventListener('click',()=>{if(step===0){step++;render();body.scrollTop=0;}else requestBuild();});
  close.addEventListener('click',()=>dialog.close());dialog.addEventListener('close',setBusy);
  const retry = el('button','Retry loading versions',{type:'button',className:'teensy-btn',hidden:true});
  channels.after(retry);
  retry.addEventListener('click',init);
  async function init() {
    retry.hidden=true;
    try {
      catalog=await api('/catalog');
      for (const control of channels.children) {
        control.textContent=channelLabel(control.value)+' · '+catalog.channels[control.value].version;
      }
      let saved;
      try { saved=JSON.parse(sessionStorage.getItem(SESSION_KEY)); } catch {}
      if (saved && catalog.channels[saved.config?.channel]?.source===saved.source &&
          ['normal','modular'].includes(saved.config?.hardware)) {
        selected=saved.config;
        channelChosen=modelChosen=true;
        const token=++generation;
        setBusy();
        const job = await api('/jobs/'+saved.id);
        if (selected.customApps?.some(app=>job.flags?.['TOERN_APP_'+app.slug.toUpperCase()] !== 1)) {
          onInvalidate();
          summary.textContent = 'Your custom app selection is saved.';
          progress.textContent = 'Choose Customize firmware and build again to include your apps in the updated launcher.';
        } else await track(job,token);
      }
    } catch (error) {
      if (modelChosen) progress.textContent='Couldn’t load your build. Choose your model again to retry.';
      else retry.hidden=false;
    }
    setBusy();
  }
  init();
  return {get busy(){return dialog.open||waiting;},setFlashing(value){flashing=value;choose.disabled=value;setBusy();}};
}
