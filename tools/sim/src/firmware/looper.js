import { COLS, SCHEMES, SOUND_CH, STEPS, ROWS, emptyNote } from "./const.js";
import { glyphWidth } from "./font.js";
import { encodePatternFile, decodePatternFile } from "./patternFile.js";
import { readSettings } from "./deviceSettings.js";

const rgb = n => [n >> 16 & 255, n >> 8 & 255, n & 255];
const permission = {audio:{echoCancellation:false,noiseSuppression:false,autoGainControl:false}};

export function createLooper(s, matrix, engine, controls) {
  let sessionSlot, runtime, opening, processor, mic, micSource, micRequest, generation = 0;
  let error = "", fx = false, inSession = false, savePending = false, saveStatus = 0;
  let progress = null, resultUntil = 0;
  const rings = [0,0,0,0];
  const voices = [1,2,4,6];
  const padMask = () => controls.pads.reduce((mask,held,i) => held && i ? mask | (1 << (i-1)) : mask,0);
  const has = path => runtime.FS.analyzePath(path).exists;

  function disconnectMic() {
    generation++;
    micSource?.disconnect();
    mic?.getTracks().forEach(track => track.stop());
    mic = micSource = null;
  }

  async function enableInput() {
    if (mic || micRequest || !processor) return;
    const token = generation;
    micRequest = navigator.mediaDevices?.getUserMedia(permission);
    try {
      const stream = await micRequest;
      if (!stream) return;
      if (token !== generation) { stream.getTracks().forEach(track => track.stop()); return; }
      mic = stream;
      micSource = engine.ensure().createMediaStreamSource(stream);
      micSource.connect(processor);
    } catch { /* The firmware reports INPUT? when its next input block is absent. */ }
    finally { micRequest = null; }
  }

  function connectAudio() {
    const ctx = engine.ensure();
    processor = ctx.createScriptProcessor(1024, 1, 5);
    const split = ctx.createChannelSplitter(5);
    processor.connect(split);
    for (let i=0;i<4;i++) split.connect(engine.voiceInput(voices[i]), i);
    split.connect(engine.mixInput(), 4);
    processor.onaudioprocess = ({inputBuffer,outputBuffer}) => {
      const input = inputBuffer.getChannelData(0);
      const kitActive = s.loadedPackSlot === sessionSlot;
      for (let offset=0;offset<outputBuffer.length;offset+=128) {
        const inputPtr = runtime._looperInput() / 2;
        if (!inputPtr) return;
        const heap = runtime.HEAP16;
        if (mic) for (let j=0;j<128;j++) heap[inputPtr+j]=Math.max(-32768,Math.min(32767,Math.round(input[offset+j]*32768)));
        const outputPtr = runtime._audioLooper(!!mic) / 2;
        for (let ch=0;ch<5;ch++) {
          const samples=outputBuffer.getChannelData(ch);
          const base=outputPtr+(ch===4?5:ch)*128;
          for(let j=0;j<128;j++) samples[offset+j]=kitActive ? heap[base+j]/32768 : 0;
        }
      }
    };
  }
  function selectSlot(slot) { sessionSlot=slot; s.slot=s.loadedPatternFile=s.packSlot=s.loadedPackSlot=slot; }
  function save(slot,start) {
    if (savePending) return 1;
    if (!start) return saveStatus;
    try {
      if (sessionSlot == null) selectSlot(slot);
      const path=`patterns/${slot}/${slot}.txt`;
      runtime.FS.mkdirTree(`patterns/${slot}`);
      const image=controls.cells();
      runtime.FS.writeFile(path,encodePatternFile(image.cells||image,{...controls.snapshot(),extras:image.extras}));
      saveStatus=1; savePending=true;
      runtime.FS.syncfs(false, err => {
        saveStatus=err?-1:2;
        savePending=false;
        if (err) error="SD ERR";
      });
      return 1;
    } catch { error="SD ERR"; return -1; }
  }
  const host = {
    voiceMuted: ch => !!s.mute[ch],
    voiceVolume: ch => controls.voiceVolume?.(ch) ?? 16,
    setVoiceVolume: (ch, vol) => controls.setVoiceVolume?.(ch, vol),
    installTake(ch, pcm, frames) {
      const buffer = engine.ensure().createBuffer(1, frames, 44100);
      const samples = buffer.getChannelData(0);
      const offset = pcm / 2;
      for (let i=0; i<frames; i++) samples[i] = runtime.HEAP16[offset+i] / 32768;
      engine.stopChannel(ch);
      engine.loadBuffer(ch, buffer);
    },
    width: () => COLS, glyph:c => glyphWidth(String.fromCharCode(c)),
    voiceColor(ch) { const [r,g,b]=SCHEMES[s.scheme].col[ch]; return (r<<16)|(g<<8)|b; },
    bpm:()=>s.bpm, playing:()=>s.playing, inDraw:()=>s.mode==="draw",
    play(on) { if (!!on!==s.playing) controls.play(); },
    clockLost:()=>controls.clockLost(),
    clear() { matrix.clear(); rings.forEach((v,i)=>matrix.setRing(i+1,rgb(v),true)); },
    text:(t,x,y,c)=>matrix.drawText(t,x,y,rgb(c)), pixel:(x,y,c)=>matrix.light(x,y,rgb(c)),
    ring(i,c) { rings[i]=c; matrix.setRing(i+1,rgb(c),true); },
    draw() { disconnectMic(); s.mode="draw"; s.GLOB.singleMode=false; },
    enter:()=>enter(),
    filter(ch) { fx=true; s.GLOB.currentChannel=ch; controls.filter(); },
    grid(bytes,span,assigned,active) {
      for (let x=1;x<=STEPS;x++) for (let y=1;y<=ROWS;y++) {
        const index=(x*17+y)*5, ch=bytes[index];
        Object.assign(s.note[x][y],ch?{channel:ch,velocity:bytes[index+1],probability:bytes[index+2],
          condition:bytes[index+3],midiPitch:bytes[index+4]}:emptyNote());
      }
      for (const ch of SOUND_CH) s.mute[ch]=!active[assigned.indexOf(ch)];
      s.loopLength=Math.ceil(span/COLS); s.GLOB.page=s.GLOB.edit=1;
      controls.changed();
    },
    recall(slot,reload) {
      const path=`patterns/${slot}/${slot}.txt`;
      if ((reload || s.loadedPatternFile!==slot) && has(path)) {
        const {cells,extras,bpm,smpTail}=decodePatternFile(runtime.FS.readFile(path));
        controls.restore({version:4,...readSettings(smpTail),bpm,notes:cells.map(n=>
          n.channel?[n.channel,n.velocity,n.probability,n.condition,n.midiPitch]:0),noteExtras:extras||[]});
      }
      selectSlot(slot);
      return true;
    },
    save,
    progress(percent,saving) { progress={percent,saving:saving??progress?.saving}; },
    transferring:saving=>progress?.saving===saving,
    result(ok) { progress=null; resultUntil=performance.now()+720; if(!ok)error="SD ERR"; },
    resultVisible:()=>performance.now()<resultUntil,
    connect(assigned) { voices.splice(0,4,...assigned); },
  };

  async function open() {
    const {default:build}=await import("./looperNative.js");
    const mod=await build({host});
    mod.FS.mkdir("/card");
    mod.FS.mount(mod.IDBFS, {autoPersist:true}, "/card");
    await new Promise((resolve,reject)=>mod.FS.syncfs(true,e=>e?reject(e):resolve()));
    mod.FS.chdir("/card");
    runtime=mod;
  }
  async function enter() {
    s.mode="looper"; fx=false; error="";
    const ctx=engine.ensure();
    if(ctx.state==="suspended") void ctx.resume().catch(() => {});
    try {
      if (!runtime) await (opening??=open());
      if (s.mode!=="looper") return;
      if (!has("looper.id") && controls.slotOccupied(99)) { error="KIT ERR"; return; }
      inSession=true;
      runtime._enterLooper(performance.now(),padMask());
      if (!processor && runtime._looperInput()) connectAudio();
    } catch (e) { opening=null; error="KIT ERR"; console.error("Looper initialization",e); }
  }
  return {
    enter,
    tick(now) {
      if (inSession) runtime._updateLooper(now,padMask(),s.mode==="looper");
      if (s.mode!=="looper") return false;
      if (error || !runtime) { matrix.clear(); matrix.drawText(error || "LOAD",2,7,error?[120,0,0]:[0,120,0]); }
      matrix.present();
      return true;
    },
    touch(id,down) {
      if (fx && s.mode==="filter" && id===1) { if(down) enter(); return true; }
      if (!inSession || s.mode!=="looper") {
        if (s.mode==="looper" && id===1 && down) { s.mode="apps"; return true; }
        if (s.mode==="draw" && id===2 && inSession) {
          runtime._updateLooper(performance.now(),padMask(),false);
          return s.mode==="looper";
        }
        return false;
      }
      if (id===4 && down && !controls.pads[5]) void enableInput();
      runtime._updateLooper(performance.now(),padMask(),true);
      return true;
    },
    turn:(enc,dir)=>runtime?._turnLooper(enc,dir),
    press:(enc,event)=>runtime?._pressLooper(enc,event),
    step:(step,bpm)=>{ if(inSession && s.loadedPackSlot===sessionSlot)runtime._stepLooper(step,bpm); },
    stop:()=>{ if(inSession)runtime._stopLooper(); },
    hit:ch=>inSession && s.loadedPackSlot===sessionSlot && runtime._hitLooper(ch),
    foot:(cc,value)=>{ if(inSession) { if(cc===80&&value>=64)void enableInput(); runtime._footLooper(cc,value); } },
    leave() { disconnectMic(); fx=false; },
  };
}
