// AGEN: RAM-only alternating performance pages. The original bank stays intact.
#include "toern_autogen_roles.h"
static toern_autogen_roles::Assignments autogenAssignments;
unsigned autogenRoleChannel(unsigned channel);
#include "src/toern_note_scope.h"
#include "toern_autogen.h"
#include "toern_autogen_music.h"
#include "toern_autogen_register.h"
#include <new>
struct AutogenWorkspace {
  Note notes[(APP_PATTERN_COLUMNS-1)+1][APP_PATTERN_ROWS+1];
  Note performance[3*32+1][APP_PATTERN_ROWS+1];
  NoteGridView original;
  unsigned savedEdit=1,savedPage=1,savedX=1;
  bool mutes[16]={},userMuted[16]={},building=false,chordPair=false,ch11Bass=false;
  unsigned voice=0,seed=0,source=1,target=2,anchor=1;
  uint16_t channels=0;
  CompanionContext context,foundation;
  int registers[16]={},registerShift[16]={};
  unsigned foundationVoice=0,ch11MaxPolyphony=1;
  uint32_t motifFingerprint[16]={};
  uint16_t removedVoices=0;
  unsigned motifRevision=0,pageRevision[2]={};
  uint16_t removedByPage[16]={};
  bool motifEdited=false,performanceView=true,motifSourceChanged=false;
  uint8_t savedVolume[16]={},savedLastVolume[16]={},savedMute[16]={},volumeBase[16]={},volumeNow[16]={};
  bool savedReader[9]={};
  uint32_t manualUntil[16]={},motionAt=0;
  unsigned motionGeneration=~0u,motionRepeats=1;
  toern_autogen_music::Section section=toern_autogen_music::Section::Groove;
  // Section each performance buffer was built for; the playing one drives volume.
  toern_autogen_music::Section pageSection[2]={toern_autogen_music::Section::Groove,toern_autogen_music::Section::Groove};
  // Motif facts for the page being built: voices the user drew, voices drawn at
  // one velocity, scheduled passes, and the drawn CH11 chord degree per step
  // (-1 unless the motif itself moves through a progression).
  uint16_t drawnVoices=0,flatVoices=0;
  unsigned passes=1;
  int8_t stepDegree[32]={};
  CompanionHarmony harmony;
  CompanionGroove groove;
};
static_assert(sizeof(AutogenWorkspace)<=32*1024,"AGEN workspace must stay bounded and allocated only on entry");
static ToernAutogen agen;
static AutogenWorkspace *agenWork=nullptr;
bool autogenAssignmentContext(){return agenWork!=nullptr;}
static bool agenRestoreUI=false;
static const uint8_t agenOrder[] PROGMEM={1,2,4,3,5,6,11,13,14,7,8};

bool autogenActive(){return agen.active;}
bool autogenViewingPerformance(){return agen.active&&agenWork->performanceView;}
void autogenToggleView(){
  if(!agen.active)return;
  agenWork->performanceView=!agenWork->performanceView;
  appClearPaint();
  appRequestRedraw();appNoteActivity();
}
Note (*autogenPlaybackGrid())[APP_PATTERN_ROWS+1]{return agenWork->performance;}
Note (*autogenEditableGrid())[APP_PATTERN_ROWS+1]{return agenWork->notes;}
unsigned autogenPage(){return agen.source();}
unsigned autogenMotifPage(){return agen.active?agenWork->anchor:appPattern().edit;}
unsigned autogenRecordStep(unsigned step){return agen.active&&step?(agenWork->anchor-1)*appPatternWidth()+(step-1)%appPatternWidth()+1:step;}
unsigned autogenMotifSlot(){const unsigned page=autogenMotifPage();return page<=8?page:9;}
void autogenFocusMotif(){
  // Navigation belongs to the editor; playback owns only playback page/beat.
  if(!agen.active||autogenViewingPerformance())return;
  const unsigned page=constrain((int)appPattern().edit,1,companionEffectivePages());
  if(page==agenWork->anchor)return;
  agenWork->removedByPage[agenWork->anchor-1]=agenWork->removedVoices;
  agenWork->anchor=page;
  agenWork->removedVoices=agenWork->removedByPage[page-1];
  agenWork->motifSourceChanged=true;
}
FLASHMEM static void invalidateAutogenPage(){
  if(!agen.active)return;
  {toern_audio::StateGuard guard;agen.ready=false;agen.needsBuild=true;}
  agenWork->building=false;++agenWork->motifRevision;
}
void autogenClearMotif(unsigned channel){
  if(!agen.active)return;
  if(channel>0&&channel<15)agenWork->removedVoices|=1u<<channel;
  else {agenWork->motifEdited=true;agenWork->removedVoices=0x7ffeu;}
  invalidateAutogenPage();
}
unsigned autogenOtherPage(){return agen.target();}
bool autogenNextReady(){return agen.ready;}
unsigned autogenRepeatsLeft(){return max(1u,(unsigned)agen.repeatsLeft);}
static bool autogenLongForm();
static bool autogenDeep();
void autogenUiSnapshot(unsigned &playing,unsigned &other,bool &ready,unsigned &progress){
  toern_audio::StateGuard guard;
  playing=10+agen.playing;other=10+(agen.playing^1u);ready=agen.ready;progress=agen.statusProgress(appPattern().step,appPatternWidth()>=32?9:5);
}
// Eight steps on the top row: red toward the next break, orange once the fill is closer.
void autogenFormCue(unsigned &pixels,bool &towardFill){
  toern_audio::StateGuard guard;
  const unsigned width=agen.width?agen.width:16u;
  const unsigned total=agen.passesTotal?agen.passesTotal:1u;
  const unsigned left=agen.repeatsLeft>total?total:(unsigned)agen.repeatsLeft;
  const unsigned length=total*width;
  const unsigned step=(total-left)*width+(appPattern().step>0?(appPattern().step-1)%width:0);
  const auto cue=toern_autogen_music::formCue(agen.generation,step,length,width,(unsigned)appBpm(),autogenLongForm()||autogenDeep());
  pixels=cue.pixels;towardFill=cue.fill;
}
#if TOERN_REMOTE_CONTROL
FLASHMEM static int autogenReferenceMidi(const Note &cell,unsigned ch,unsigned row);
// Read-only diagnostics for validating real section boundaries over MCP.
FLASHMEM void remotePrintAutogenState(){
  if(!agen.active||!agenWork){Serial.print("{\"active\":false}");return;}
  const auto form=agenWork->pageSection[agen.playing];
  const char *name=form==toern_autogen_music::Section::Groove?"Groove":form==toern_autogen_music::Section::Variation?"Variation":form==toern_autogen_music::Section::Break?"Break":form==toern_autogen_music::Section::Build?"Build":form==toern_autogen_music::Section::Fill?"Fill":form==toern_autogen_music::Section::Solo?"Solo":"Drop";
  Serial.printf("{\"active\":true,\"generation\":%u,\"section\":\"%s\",\"foundation_voice\":%u,\"remaining\":%u,\"register_shifts\":[%d,%d,%d],\"ch11_pitches\":[",
      (unsigned)agen.generation,name,agenWork->foundationVoice,(unsigned)agen.repeatsLeft,agenWork->registerShift[11],agenWork->registerShift[13],agenWork->registerShift[14]);
  ToernNoteScope<NoteGridView> performanceScope(appPattern().grid,agenWork->performance);
  bool comma=false;const unsigned start=agen.firstStep();
  for(unsigned row=1;row<=APP_PATTERN_ROWS;++row)if(appPattern().grid[start][row].channel==11&&appPattern().grid[start][row].midiPitch<=127){
    Serial.printf("%s%d",comma?",":"",(int)appPattern().grid[start][row].midiPitch+appSynthTranspose(11));comma=true;
  }
  uint32_t hash=2166136261u,ch2Steps=0;unsigned count=0;
  for(unsigned col=0;col<appPatternWidth();++col)for(unsigned row=1;row<=APP_PATTERN_ROWS;++row){
    const Note cell=appPattern().grid[start+col][row];if(!cell.channel)continue;++count;
    if(cell.channel==2)ch2Steps|=1u<<col;
    for(unsigned value:{col,row,(unsigned)cell.channel,(unsigned)cell.velocity,(unsigned)cell.probability,(unsigned)cell.condition,(unsigned)cell.midiPitch})hash=(hash^value)*16777619u;
  }
  Serial.print("],\"pitch_ranges\":[");
  bool rangeComma=false;
  for(unsigned ch:{6u,11u,13u,14u}){
    int srcMin=128,srcMax=-1,outMin=128,outMax=-1;
    const unsigned src=(agenWork->anchor-1)*appPatternWidth()+1;
    for(unsigned col=0;col<appPatternWidth();++col)for(unsigned row=1;row<=APP_PATTERN_ROWS;++row){
      const Note &source=agenWork->notes[src+col][row]; const Note output=appPattern().grid[start+col][row];
      if(source.channel==ch){int p=autogenReferenceMidi(source,ch,row);srcMin=min(srcMin,p);srcMax=max(srcMax,p);}
      if(output.channel==ch){int p=autogenReferenceMidi(output,ch,row);outMin=min(outMin,p);outMax=max(outMax,p);}
    }
    Serial.printf("%s[%u,%d,%d,%d,%d]",rangeComma?",":"",ch,srcMax<0?-1:srcMin,srcMax,outMax<0?-1:outMin,outMax);rangeComma=true;
  }
  Serial.printf("],\"playing_hash\":%lu,\"playing_notes\":%u,\"ch2_steps\":%lu,\"performance_view\":%s,\"motif_page\":%u,\"motif_slot\":%u,\"playing_slot\":%u,\"motif_revision\":%u,\"playing_revision\":%u,\"ready_revision\":%u}",
      (unsigned long)hash,count,(unsigned long)ch2Steps,agenWork->performanceView?"true":"false",agenWork->anchor,autogenMotifSlot(),10+(unsigned)agen.playing,agenWork->motifRevision,
      agenWork->pageRevision[agen.playing],agenWork->pageRevision[agen.playing^1u]);
}
#endif
template<class Grid>
FLASHMEM static void applyAutogenProbabilities(Grid grid,unsigned page,unsigned channel,uint32_t seed){
  const unsigned start=(page-1)*appPatternWidth()+1;
  for(unsigned col=0;col<appPatternWidth();++col)for(unsigned row=1;row<=APP_PATTERN_ROWS;++row){
    Note cell=grid[start+col][row];
    if(cell.channel==channel){cell.probability=min(cell.probability,ToernAutogen::noteChance(autogenRoleChannel(channel),col,seed));grid[start+col][row]=cell;}
  }
}
// Thin a voice, but never break a sustain or pull single tones out of a chord:
// G/L cells, the heads they hang on and stacked CH11 tones keep their own chance.
template<class Grid>
FLASHMEM static void thinAutogenVoice(Grid grid,unsigned page,unsigned channel,uint32_t seed){
  if(autogenRoleChannel(channel)==8)return; // a vocal sounds as drawn or not at all
  if(channel<=8&&autogenRoleChannel(channel)!=11&&autogenRoleChannel(channel)!=13&&autogenRoleChannel(channel)!=14){applyAutogenProbabilities(grid,page,channel,seed);return;}
  const unsigned start=(page-1)*appPatternWidth()+1;
  uint8_t drawn[32][APP_PATTERN_ROWS+1];
  for(unsigned col=0;col<appPatternWidth();++col)for(unsigned row=1;row<=APP_PATTERN_ROWS;++row)drawn[col][row]=grid[start+col][row].probability;
  applyAutogenProbabilities(grid,page,channel,seed);
  for(unsigned col=0;col<appPatternWidth();++col){
    unsigned stack=0;bool sustained=false;
    for(unsigned row=1;row<=APP_PATTERN_ROWS;++row){
      if(grid[start+col][row].channel!=channel)continue;
      ++stack;sustained|=grid[start+col][row].condition==NOTE_CONDITION_GLIDE;
      if(col+1<appPatternWidth())for(unsigned next=1;next<=APP_PATTERN_ROWS;++next)
        sustained|=grid[start+col+1][next].channel==channel&&grid[start+col+1][next].condition==NOTE_CONDITION_GLIDE;
    }
    if(!sustained&&stack<2)continue;
    for(unsigned row=1;row<=APP_PATTERN_ROWS;++row)if(grid[start+col][row].channel==channel){Note cell=grid[start+col][row];cell.probability=drawn[col][row];grid[start+col][row]=cell;}
  }
}
static uint8_t autogenMotionLevel=toern_autogen_music::MotionSoft;
static uint8_t autogenScaleLevel=0;   // 0 AUTO, 1..6 explicit Scale+1
static uint8_t autogenDensityLevel=1; // 0 LOW .. 3 MAX
bool autogenAssignmentView=false;
unsigned autogenAssignmentIndex=1;
bool autogenAssignmentAutomatic(unsigned ch){return autogenAssignments.automatic(ch);}
unsigned autogenRoleChannel(unsigned ch){return autogenAssignments.role(ch);}
unsigned autogenAssignmentKind(unsigned ch){
  unsigned role=autogenRoleChannel(ch);
  if(autogenAssignments.automatic(ch)){
    if(ch==5&&autogenDeep())role=13;
    if(ch==11&&agenWork&&agenWork->ch11Bass)role=6;
  }
  return autogenAssignments.kind(ch,role);
}
const char *autogenAssignmentLabel(unsigned ch){
  if(ch)return toern_autogen_roles::names[autogenAssignmentKind(ch)];
  const unsigned first=autogenAssignmentKind(1);
  for(unsigned i=2;i<toern_autogen_roles::channelCount;++i)
    if(autogenAssignmentKind(toern_autogen_roles::channels[i])!=first)return "MIX";
  return toern_autogen_roles::names[first];
}
void setAutogenAssignment(unsigned ch,unsigned kind){
  autogenAssignments.set(ch,kind);
  if(agen.active)invalidateAutogenPage();
}
int autogenMenuFocus=2; // which AGEN encoder last moved (0 scale, 1 density, 2 motion)
uint8_t autogenMotion(){return autogenMotionLevel;}
uint8_t autogenScaleChoice(){return autogenScaleLevel;}
uint8_t autogenDensity(){return autogenDensityLevel;}
static bool autogenLongForm(){return autogenMotionLevel==toern_autogen_music::MotionLong;}
static bool autogenDeep(){return autogenMotionLevel==toern_autogen_music::MotionDeep;}
static bool autogenSettled(){return autogenLongForm()||autogenDeep();}
static bool autogenSevenths(){return autogenDensityLevel>=2;}
static toern_autogen_music::Scale autogenResolvedScale(){
  using namespace toern_autogen_music;
  if(autogenScaleLevel)return (Scale)min((unsigned)(autogenScaleLevel-1),(unsigned)ScaleBlues);
  return agenWork?defaultScale(agenWork->harmony.isMinor):ScaleMinor;
}
void setAutogenMotion(uint8_t level){
  level=min(level,(uint8_t)toern_autogen_music::MotionDeep);
  if(level==autogenMotionLevel)return;
  autogenMotionLevel=level;
  if(agen.active)invalidateAutogenPage();
}
void setAutogenScaleChoice(uint8_t level){
  level=min(level,(uint8_t)6);
  if(level==autogenScaleLevel)return;
  autogenScaleLevel=level;
  if(agen.active)invalidateAutogenPage();
}
void setAutogenDensity(uint8_t level){
  level=min(level,(uint8_t)3);
  if(level==autogenDensityLevel)return;
  autogenDensityLevel=level;
  if(agen.active)invalidateAutogenPage();
}
bool autogenMuted(int channel){return channel>=0&&channel<16?agenWork->mutes[channel]:false;}
void autogenSetMute(int channel,bool muted){
  if(!agen.active||channel<1||channel>=15)return;
  const bool changed=agenWork->mutes[channel]!=muted||agenWork->userMuted[channel]!=muted;
  agenWork->mutes[channel]=muted;agenWork->userMuted[channel]=muted;
  if(!muted){
    unsigned level=agenWork->volumeBase[channel];
    if(!level)level=agenWork->savedVolume[channel]?agenWork->savedVolume[channel]:agenWork->savedLastVolume[channel];
    level=min(16u,level?level:12u);
    const unsigned previous=agenWork->volumeNow[channel];
    agenWork->volumeBase[channel]=agenWork->volumeNow[channel]=level;
    agenWork->manualUntil[channel]=millis()+2000u;
    appSetControlVolume(channel,level,previous);
  }
  if(changed)invalidateAutogenPage();
}
void autogenPrepareStep(){
  const unsigned start=agen.firstStep();
  if(appPattern().step<start||appPattern().step>=start+agen.width)appPattern().step=start;
  appPattern().page=agen.source();
}
void autogenAdvanceStep(){
  const unsigned before=agen.source();appPattern().step=agen.advance(appPattern().step);appPattern().page=agen.source();
  if(before!=agen.source())appPattern().loop=1;
  else if(appPattern().step==agen.firstStep()){if(++appPattern().loop>256)appPattern().loop=1;}
}
unsigned autogenControlVolume(int ch){return ch>=0&&ch<16?agenWork->volumeNow[ch]:0;}
void autogenManualVolume(int ch,unsigned volume){
  if(!agen.active||ch<1||ch>=15)return;
  volume=min(volume,16u);agenWork->volumeBase[ch]=agenWork->volumeNow[ch]=volume;
  agenWork->manualUntil[ch]=millis()+2000u;
  const bool muted=volume==0,changed=agenWork->userMuted[ch]!=muted;
  agenWork->userMuted[ch]=agenWork->mutes[ch]=muted;
  if(changed)invalidateAutogenPage();
}
FLASHMEM static void serviceAutogenPerformance(){
  using namespace toern_autogen_music;
  const unsigned generation=agen.generation;
  const Section form=agenWork->pageSection[agen.playing];
  const bool changed=agenWork->motionGeneration!=generation;
  if(changed){agenWork->motionGeneration=generation;agenWork->motionRepeats=max(1u,(unsigned)agen.repeatsLeft);}
  // The generated Fill page already contains the transition. Do not stack the
  // live fill engine over it or replace its final breath before the drop.
  const uint32_t now=millis();
  if(!changed&&uint32_t(now-agenWork->motionAt)<30)return;
  agenWork->motionAt=now;
  const unsigned total=agenWork->motionRepeats;
  const unsigned left=min(total,(unsigned)agen.repeatsLeft);
  const unsigned position=(total-left)*appPatternWidth()+(appPattern().step>0?(appPattern().step-1)%appPatternWidth():0);
  const unsigned progress=min(255u,((generation%2)*total*appPatternWidth()+position)*255/max(1u,2*total*appPatternWidth()-1));
  for(uint8_t ch:agenOrder){
    const unsigned role=autogenRoleChannel(ch);
    const bool bass=role==6||(role==14&&!agenWork->chordPair)||(role==11&&autogenAssignments.automatic(ch)&&agenWork->ch11Bass);
    // NEXT mute is a trigger gate: keep the sounding voice's gain untouched.
    if(appMuteNext()&&agenWork->userMuted[ch])continue;
    if(agenWork->manualUntil[ch]&&int32_t(now-agenWork->manualUntil[ch])<0)continue;
    unsigned scale=!role?0:agenWork->performanceView?volumeScale(form,role,bass,progress,role==5&&autogenAssignments.automatic(ch)&&autogenDeep()):16;
    if(role&&ch==agenWork->foundationVoice&&(form==Section::Build||form==Section::Break||form==Section::Fill))scale=max(12u,scale);
    if(agenWork->userMuted[ch])scale=0;
    const unsigned target=agenWork->volumeBase[ch]*scale/16;
    const unsigned previous=agenWork->volumeNow[ch];
    unsigned next=previous;
    // Voices fade out, but a voice coming back at a page boundary hits at full level.
    if(!agenWork->performanceView||(changed&&(form==Section::Drop||target>previous)))next=target;
    else if(target>previous)++next;else if(target<previous)--next;
    if(next==previous)continue;
    appSetControlVolume(ch,next,previous);agenWork->volumeNow[ch]=next;
    const bool muted=next==0||appVoiceFaderMuted(ch);
    if(agenWork->mutes[ch]!=muted){agenWork->mutes[ch]=muted;if(muted)appStopVoiceAudio(ch);}
  }
}
FLASHMEM static int autogenReferenceMidi(const Note &cell,unsigned ch,unsigned row){
  if(cell.midiPitch<=127)return cell.midiPitch;
  int reference=ch==11?60+(int)row-12:
      ch==13||ch==14?constrain(48+(int)row-(int)ch-1,36,62)+12:
      toern_autogen_register::sampleMidi(ch,row);
  return constrain(reference,24,108);
}
FLASHMEM static void autogenMotifFingerprint(uint32_t out[16]){
  for(unsigned ch=0;ch<16;++ch)out[ch]=2166136261u;
  const unsigned start=(agenWork->anchor-1)*appPatternWidth()+1;
  for(unsigned col=0;col<appPatternWidth();++col)for(unsigned row=1;row<=APP_PATTERN_ROWS;++row){
    const Note cell=appPattern().grid[start+col][row];const unsigned ch=cell.channel;
    if(!ch||ch>=16)continue;
    uint32_t h=out[ch];
    for(unsigned value:{col,row,(unsigned)cell.velocity,(unsigned)cell.probability,(unsigned)cell.condition,(unsigned)cell.midiPitch})h=(h^value)*16777619u;
    out[ch]=h;
  }
}
FLASHMEM static void refreshAutogenMotif(unsigned changed,bool adopting){
  const unsigned start=(agenWork->anchor-1)*appPatternWidth()+1;
  agenWork->foundation=analyzeCompanionContext(agenWork->anchor,agenWork->anchor,agenWork->anchor,0);
  for(unsigned ch=1;ch<15;++ch)if(changed&(1u<<ch)){
    unsigned sum=0,count=0,maxPoly=0;
    for(unsigned col=0;col<appPatternWidth();++col){unsigned poly=0;
      for(unsigned row=1;row<=APP_PATTERN_ROWS;++row)if(appPattern().grid[start+col][row].channel==ch){sum+=autogenReferenceMidi(appPattern().grid[start+col][row],ch,row);++count;++poly;}
      maxPoly=max(maxPoly,poly);
    }
    if(count)agenWork->removedVoices&=~(1u<<ch);else if(!adopting)agenWork->removedVoices|=1u<<ch;
    const int reference=count?sum/count:ch==6||ch==14?36:60;
    // CH11 has three voices; a seventh replaces the fifth instead of adding a fourth note grid.
    if(ch==11){agenWork->ch11Bass=count&&reference<48&&maxPoly<=1;agenWork->ch11MaxPolyphony=max(1u,min(maxPoly,3u));}
    agenWork->registers[ch]=reference;
  }
}
FLASHMEM static void serviceAutogenMotif(){
  uint32_t fingerprint[16];autogenMotifFingerprint(fingerprint);unsigned changed=0;
  if(agenWork->motifSourceChanged){
    agenWork->motifSourceChanged=false;
    invalidateAutogenPage();agenWork->motifEdited=true;
    memcpy(agenWork->motifFingerprint,fingerprint,sizeof(fingerprint));
    refreshAutogenMotif(0x7ffeu,true);return;
  }
  for(unsigned ch=1;ch<15;++ch)if(fingerprint[ch]!=agenWork->motifFingerprint[ch])changed|=1u<<ch;
  if(!changed)return;
  // Withdraw any stale ready page before doing analysis with interrupts enabled.
  invalidateAutogenPage();agenWork->motifEdited=true;
  memcpy(agenWork->motifFingerprint,fingerprint,sizeof(fingerprint));
  refreshAutogenMotif(changed,false);
  agenWork->removedByPage[agenWork->anchor-1]=agenWork->removedVoices;
}
FLASHMEM static bool autogenVoicePresent(unsigned page,unsigned ch){
  const unsigned start=(page-1)*appPatternWidth()+1;
  for(unsigned col=0;col<appPatternWidth();++col)for(unsigned row=1;row<=APP_PATTERN_ROWS;++row)if(appPattern().grid[start+col][row].channel==ch)return true;
  return false;
}
FLASHMEM static void copyAutogenVoice(unsigned source,unsigned target,unsigned ch){
  const unsigned src=(source-1)*appPatternWidth()+1,dst=(target-1)*appPatternWidth()+1;
  for(unsigned col=0;col<appPatternWidth();++col)for(unsigned row=1;row<=APP_PATTERN_ROWS;++row){
    const Note cell=appPattern().grid[src+col][row];if(cell.channel!=ch)continue;
    companionPlaceCellLimited(dst+col,row,ch,cell.velocity,cell.probability,cell.condition,
        cell.midiPitch<=127?cell.midiPitch:autogenReferenceMidi(cell,ch,row));
  }
}
// Vocals on voice 8 are never refitted or thinned: drawn hits keep their pitch,
// level and condition. Without drawn hits one unpitched hit opens the page on
// its first pass only (condition 16/1), so a long phrase is not chopped up.
FLASHMEM static void placeAutogenVocal(unsigned source,unsigned target,bool drawn,unsigned ch=8){
  const unsigned src=(source-1)*appPatternWidth()+1,dst=(target-1)*appPatternWidth()+1;
  if(!drawn){companionPlaceCellLimited(dst,ch+1,ch,100,100,20,NOTE_MIDI_PITCH_NONE);return;}
  for(unsigned col=0;col<appPatternWidth();++col)for(unsigned row=1;row<=APP_PATTERN_ROWS;++row){
    const Note cell=appPattern().grid[src+col][row];if(cell.channel!=ch)continue;
    // Sample pitch follows the row: if the row is taken, pin the pitch before moving.
    const bool taken=appPattern().grid[dst+col][row].channel!=0;
    companionPlaceCellLimited(dst+col,row,ch,cell.velocity,cell.probability,cell.condition,
        taken&&cell.midiPitch>127?autogenReferenceMidi(cell,ch,row):cell.midiPitch);
  }
}
// Voice 6 is the sample bass: roots on C2, with some lifts to C3. Drawn bass is
// fitted instead; this line is only for an empty voice.
FLASHMEM static void placeAutogenSampleBass(unsigned page,unsigned phrase,unsigned ch=6){
  using namespace toern_autogen_music;
  const unsigned start=(page-1)*appPatternWidth()+1;
  const Scale sc=autogenResolvedScale();
  const int root=agenWork->harmony.rootPc;
  const bool finale=phrase%2==1;
  for(unsigned col=0;col<appPatternWidth();++col){
    if(!bassAllowed(agenWork->section,col,appPatternWidth(),finale)||!bassHit(col,autogenDensityLevel,agenWork->seed+6,autogenDeep()))continue;
    const int lock=col<32?agenWork->stepDegree[col]:-1;
    int pitch=bassPitch(60,root,sc,phrase,col,agenWork->seed,lock,autogenDeep());
    pitch=bassSamplePitch(pitch,!autogenDeep()&&pitch>=66);
    companionPlaceCellLimited(start+col,4,ch,100,100,1,(uint8_t)pitch);
  }
}
// Minimal deep house: one minor-seven stab on beat 2 of each bar, held a step
// so it blooms, then silence. The fifth stays out; the seventh is the colour.
FLASHMEM static void placeAutogenDeepChords(unsigned page,unsigned phrase){
  using namespace toern_autogen_music;
  const unsigned start=(page-1)*appPatternWidth()+1;
  const Scale sc=autogenResolvedScale();
  const int root=agenWork->harmony.rootPc;
  for(unsigned col=0;col<appPatternWidth();++col){
    if(col%8!=4&&col%8!=5)continue;
    const unsigned head=col%8==5?col-1:col;
    const int lock=head<32?agenWork->stepDegree[head]:-1;
    const bool held=col%8==5;
    const unsigned lanes[3]={0u,1u,3u};
    for(unsigned tone=0;tone<3;++tone){
      const int pitch=voicingPitch(52,root,sc,phrase,lanes[tone],agenWork->seed,true,4,lock);
      companionPlaceCellLimited(start+col,11+(int)tone,11,72,100,held?NOTE_CONDITION_GLIDE:1,encodePitch(pitch,agenWork->registerShift[11]));
    }
  }
}
// DEEP voice 5, after pattern 52: the root an octave under the sample on each bar
// head and, every second bar, a fifth or seventh answering on beat 3. The break
// answers every bar. Sample midiPitch 60 is the sample's own pitch.
FLASHMEM static void placeAutogenDeepMelody(unsigned page,unsigned phrase,unsigned ch=5){
  using namespace toern_autogen_music;
  const unsigned start=(page-1)*appPatternWidth()+1;
  const Scale sc=autogenResolvedScale();
  const int root=agenWork->harmony.rootPc;
  const bool brk=agenWork->section==Section::Break;
  for(unsigned col=0;col<appPatternWidth();++col){
    const unsigned bar=((page-1)*appPatternWidth()+col)/16;
    const bool head=col%16==0,answer=col%16==8&&(brk||bar%2==1);
    if(!head&&!answer)continue;
    const int lock=col<32?agenWork->stepDegree[col]:-1;
    const unsigned lane=head?0:(phrase/2)%2?3:2;
    const int pitch=nearestPc(48,chordPc(root,sc,phrase,lane,lock));
    companionPlaceCellLimited(start+col,9,ch,head?75:89,100,1,(uint8_t)pitch);
  }
}
// Voice 7 doubles the kick already arranged on this page, at the sample's own pitch.
FLASHMEM static void mirrorAutogenKick(unsigned page){
  const unsigned start=(page-1)*appPatternWidth()+1;
  for(unsigned col=0;col<appPatternWidth();++col){
    Note kick{};
    bool haveKick=false;
    for(unsigned row=1;row<=APP_PATTERN_ROWS;++row)if(appPattern().grid[start+col][row].channel==1){kick=appPattern().grid[start+col][row];haveKick=true;break;}
    if(!haveKick)continue;
    companionPlaceCellLimited(start+col,1,7,kick.velocity,kick.probability,kick.condition,60);
  }
}
// The second kick ducks the rest of the beat on the steps it plays: bass and
// chords give way, the kit only leans aside.
FLASHMEM static void duckAutogenBeat(unsigned page){
  const unsigned start=(page-1)*appPatternWidth()+1;
  for(unsigned col=0;col<appPatternWidth();++col){
    bool side=false,kick=false;
    for(unsigned row=1;row<=APP_PATTERN_ROWS;++row){
      if(autogenRoleChannel(appPattern().grid[start+col][row].channel)==7)side=true;
      if(autogenRoleChannel(appPattern().grid[start+col][row].channel)==1)kick=true;
    }
    // Deep house has one kick: it eases the bass and the chord, and leaves the hat.
    if(!side&&!(autogenDeep()&&kick))continue;
    for(unsigned row=1;row<=APP_PATTERN_ROWS;++row){
      Note cell=appPattern().grid[start+col][row];
      const unsigned role=autogenRoleChannel(cell.channel);
      if(!role||role==1||role==7)continue;
      const bool low=role==6||role>=11;
      const unsigned factor=!side? (low?72u:92u) : (low?58u:78u);
      unsigned level=cell.velocity*factor/100u;
      cell.velocity=level<1?1:level>127?127:level;
      appPattern().grid[start+col][row]=cell;
    }
  }
}
FLASHMEM static int autogenSourceRegister(unsigned ch,unsigned col,int fallback){
  const unsigned step=(agenWork->source-1)*appPatternWidth()+1+col;
  unsigned sum=0,count=0;
  for(unsigned row=1;row<=APP_PATTERN_ROWS;++row)if(appPattern().grid[step][row].channel==ch){sum+=autogenReferenceMidi(appPattern().grid[step][row],ch,row);++count;}
  return count?(int)(sum/count):fallback;
}
// Read the progression the user drew on CH11. Each chord holds until the next
// one and the page loops, so steps before the first chord belong to the last.
// One chord (or the same chord revoiced) is not a progression: the phrase
// harmony moves it instead and every step stays unlocked.
FLASHMEM static void readAutogenProgression(){
  using namespace toern_autogen_music;
  const Scale sc=autogenResolvedScale();
  const unsigned start=(agenWork->source-1)*appPatternWidth()+1;
  int first=-1,current=-1;bool moves=false;
  for(unsigned col=0;col<appPatternWidth()&&col<32;++col){
    unsigned pcs=0,voices=0;int lowest=128;
    for(unsigned row=1;row<=APP_PATTERN_ROWS;++row)if(appPattern().grid[start+col][row].channel==11){
      const int pitch=autogenReferenceMidi(appPattern().grid[start+col][row],11,row);
      pcs|=1u<<(pitch%12);lowest=min(lowest,pitch);++voices;
    }
    if(voices>=2){
      current=drawnDegree(agenWork->harmony.rootPc,sc,pcs,lowest%12);
      if(first<0)first=current;else if(current!=first)moves=true;
    }
    agenWork->stepDegree[col]=(int8_t)current;
  }
  for(unsigned col=0;col<32;++col)
    if(!moves||col>=appPatternWidth())agenWork->stepDegree[col]=-1;
    else if(agenWork->stepDegree[col]<0)agenWork->stepDegree[col]=(int8_t)current;
}
FLASHMEM static void arrangeAutogenChannel(unsigned page,unsigned ch,unsigned phrase){
  using namespace toern_autogen_music;
  const unsigned start=(page-1)*appPatternWidth()+1;
  const unsigned role=autogenRoleChannel(ch);
  // Voice 7 is a second kick. In DEEP, voice 5 carries the sample melody, not a tom.
  const bool tonal=role==6||role==8||role==11||role==13||role==14||(role==5&&autogenAssignments.automatic(ch)&&autogenDeep());
  const bool flat=agenWork->flatVoices&(1u<<ch),drawn=agenWork->drawnVoices&(1u<<ch);
  const Section section=agenWork->section;
  // A held note grid is a head plus G/L cells. They share the head's pitch and fate.
  int heldSource=-1,heldPitch=-1;
  for(unsigned col=0;col<appPatternWidth();++col){
    Note events[16];unsigned rows[16],count=0;
    for(unsigned row=1;row<=APP_PATTERN_ROWS;++row)if(appPattern().grid[start+col][row].channel==ch){
      events[count]=appPattern().grid[start+col][row];rows[count++]=row;appPattern().grid[start+col][row].channel=0;
    }
    if(ch==11)count=min(count,agenWork->ch11MaxPolyphony);
    if(!tonal){
      const bool support=ch==agenWork->foundationVoice&&(section==Section::Build||section==Section::Break||section==Section::Fill);
      // A deep guest kit is not the generated pattern: hats sit on the offbeat
      // and the backbeat waits for the drop. Drawn drums keep their grid.
      const bool keep=count>0&&(!autogenDeep()||drawn||(role!=2&&role!=3&&role!=4&&role!=5));
      const int action=support?-1:drum(section,role,col,appPatternWidth(),agenWork->seed,phrase%2==1,keep,autogenDeep());
      if(action==0)continue;
      if(action>0){
        const int row=count?rows[0]:agenWork->foundation.channelHomeRow[ch];
        const uint8_t probability=count?events[0].probability:100;
        // An added turnaround closes the phrase: it sounds on the last pass only.
        const bool turnaround=!count&&col>=appPatternWidth()*3/4&&(section==Section::Variation||section==Section::Solo);
        companionPlaceCellLimited(start+col,row,ch,action,probability,turnaround?lastPassCondition(agenWork->passes):1,NOTE_MIDI_PITCH_NONE);
      }else for(unsigned i=0;i<count;++i)companionPlaceCellLimited(start+col,rows[i],ch,accent(section,role,col,events[i].velocity,flat),
          events[i].probability,events[i].condition,events[i].midiPitch);
      continue;
    }
    if(section==Section::Solo)continue; // drum solo: every tonal voice rests
    if(!count)heldSource=-1;
    const Scale sc=autogenResolvedScale();
    const unsigned density=autogenDensityLevel;
    const int lock=col<32?agenWork->stepDegree[col]:-1;
    if(agenWork->chordPair&&autogenAssignments.automatic(ch)&&(ch==13||ch==14)){
      const bool passing=density>=2&&!autogenSettled()&&(agenWork->section==Section::Variation||agenWork->section==Section::Build||agenWork->section==Section::Fill)&&col%8==6;
      if(col%8==0||passing){
        const int pairReference=min(60,agenWork->registers[11]+12);
        int pitch=passing?toern_autogen_register::monoPitch(pairReference,agenWork->harmony.rootPc,sc,phrase,13,col,agenWork->seed+ch*17,autogenMotionLevel,density):
            nearestPc(pairReference,chordPc(agenWork->harmony.rootPc,sc,phrase,ch==13?1:2));
        companionPlaceCellLimited(start+col,ch,ch,86,100,1,encodePitch(pitch,agenWork->registerShift[ch]));
      }
      continue;
    }
    const bool bass=role==6||role==14||(role==11&&autogenAssignments.automatic(ch)&&agenWork->ch11Bass);
    const int root=agenWork->harmony.rootPc;
    // Chord stack stays a voicing, not a melody contour. A held chord keeps its
    // G/L cells: it sustains instead of re-attacking on every step.
    if(role==11&&ch==11&&!bass&&count>1){
      bool held=true;
      for(unsigned i=0;i<count;++i)held&=events[i].condition==NOTE_CONDITION_GLIDE;
      const unsigned voices=min(count,3u);
      // HIGH/MAX density colours variations and the drop: the seventh replaces the fifth.
      const bool colour=(autogenDeep()||autogenSevenths())&&voices==3&&(autogenDeep()||section==Section::Variation||section==Section::Drop)
          &&chordPc(root,sc,phrase,3,lock)!=chordPc(root,sc,phrase,0,lock);
      // A drawn progression keeps its own close voicing while the groove settles.
      const bool stable=autogenSettled()||colour||(lock>=0&&(section==Section::Groove||section==Section::Break));
      const int reference=autogenSourceRegister(ch,col,agenWork->registers[ch]);
      const unsigned velocity=held?events[0].velocity:accent(section,role,col,events[0].velocity,flat);
      for(unsigned tone=0;tone<voices;++tone){
        const int pitch=voicingPitch(reference,root,sc,phrase,colour&&tone==2?3:tone,agenWork->seed,stable,colour?4:3,lock);
        // The rows the chord was copied to were just vacated, so no tone can be crowded out.
        companionPlaceCellLimited(start+col,rows[tone],ch,
            velocity,held?100:events[0].probability,held?NOTE_CONDITION_GLIDE:1,encodePitch(pitch,agenWork->registerShift[ch]));
      }
      heldSource=-1;continue;
    }
    for(unsigned i=0;i<count;++i){
      const int source=autogenReferenceMidi(events[i],ch,rows[i]);
      // A guest bass has no drawn register: it sits in the bass octave, not on its grid row.
      // Voice 6 has no drawn register: the sample is tuned at C2, with lifts to C3.
      const int reference=bass&&!drawn?(ch==6?60:agenWork->registers[ch]):source;
      const bool tied=count==1&&events[i].condition==NOTE_CONDITION_GLIDE&&source==heldSource;
      if(bass&&ch!=agenWork->foundationVoice&&!bassAllowed(section,col,appPatternWidth(),phrase%2==1)){heldPitch=-1;continue;}
      int pitch;
      if(tied){
        if(heldPitch<0)continue; // its head was thinned out; the tail goes with it
        pitch=heldPitch;
      }else{
        heldSource=count==1?source:-1;heldPitch=-1;
        // A drawn DEEP bass keeps its own pump; the quarter-note grid line is for guests.
        if(bass&&!(drawn&&autogenDeep())&&!bassHit(col,density,agenWork->seed+ch,autogenDeep()))continue;
        if(bass){
          pitch=bassPitch(reference,root,sc,phrase,col,agenWork->seed,lock,autogenDeep());
          if(ch<=8&&!drawn)pitch=bassSamplePitch(pitch,!autogenDeep()&&pitch>=reference+6);
        }
        else if(role==13||role==14)pitch=toern_autogen_register::monoPitch(reference,root,sc,phrase,ch,col,agenWork->seed,autogenMotionLevel,density,lock);
        else pitch=toern_autogen_register::nearSource(melodyPitch(reference,root,sc,phrase,ch,col,agenWork->seed,autogenMotionLevel,density,lock),autogenSourceRegister(ch,col,agenWork->registers[ch]));
        heldPitch=pitch;
      }
      const unsigned velocity=tied?events[i].velocity:accent(section,role,col,events[i].velocity,flat);
      if(ch>=11)companionPlaceCellLimited(start+col,rows[i],ch,velocity,
          tied?100:events[i].probability,events[i].condition,encodePitch(pitch,agenWork->registerShift[ch]));
      else {
        // Sample playback follows rows: find a free, correctly tuned row, never shift a collision off key.
        int best=0,distance=999;
        for(int row=1;row<=16;++row)if(appPattern().grid[start+col][row].channel==0&&companionPitchClassForRow(ch,row)==pitch%12){
          int d=abs(row-(int)rows[i]);if(d<distance){best=row;distance=d;}
        }
        if(best){appPattern().grid[start+col][best]=events[i];appPattern().grid[start+col][best].velocity=velocity;appPattern().grid[start+col][best].midiPitch=pitch;}
        else companionPlaceCellLimited(start+col,rows[i],ch,velocity,tied?100:events[i].probability,events[i].condition,(uint8_t)pitch);
      }
    }
  }
}
FLASHMEM void stopAutogen(){
  if(!agen.active)return;
  {
    toern_audio::StateGuard guard;
    agen.stop();appPattern().grid=agenWork->original;agenWork->original=NoteGridView{};agenWork->building=false;
    const unsigned phase=appPattern().step>0?(appPattern().step-1)%agen.width:0;
    appPattern().edit=constrain((int)agenWork->savedEdit,1,companionEffectivePages());appPattern().editorPage=appPattern().edit;
    appPattern().page=constrain((int)agenWork->savedPage,1,companionEffectivePages());appPattern().cursor=agenWork->savedX;
    appPattern().step=(appPattern().page-1)*appPatternWidth()+(phase%appPatternWidth())+1;appPattern().stepForUI=appPattern().step;
    appInvalidateGenerationUndo();agenRestoreUI=true;
  }
  appCancelFills();
  for(uint8_t ch:agenOrder){
    appRestoreVoiceLevel(ch,{agenWork->savedVolume[ch],agenWork->savedMute[ch],
      agenWork->savedLastVolume[ch],ch<=8?agenWork->savedReader[ch]:false});
  }
  agenWork->~AutogenWorkspace();extmem_free(agenWork);agenWork=nullptr;
  appUpdatePatternLength();appRequestRedraw();
}
FLASHMEM bool toggleAutogen(){
  if(agen.active){stopAutogen();return false;}
  if(!appCanPerform()||!appPatternStorageReady()){
    appShowFailure();return false;
  }
  void *memory=extmem_malloc(sizeof(AutogenWorkspace));
  if(!memory){appShowFailure();return false;}
  agenWork=new(memory) AutogenWorkspace{};
  const unsigned base=constrain((int)appPattern().edit,1,companionEffectivePages());
  agenWork->savedEdit=appPattern().edit;agenWork->savedPage=appPattern().page;agenWork->savedX=appPattern().cursor;
  for(int ch=0;ch<16;++ch){
    agenWork->mutes[ch]=agenWork->userMuted[ch]=appVoiceMuted(ch,true);
    const auto level=appGetVoiceLevel(ch);
    agenWork->savedVolume[ch]=min(16u,level.volume);
    agenWork->savedMute[ch]=level.mute;agenWork->savedLastVolume[ch]=level.lastVolume;
    agenWork->volumeBase[ch]=agenWork->volumeNow[ch]=agenWork->mutes[ch]?0:agenWork->savedVolume[ch];
    if(ch<=8)agenWork->savedReader[ch]=level.volumeOnReader;
  }
  // Motif occupancy: if any voice has notes, mute the empty ones so AGEN does not
  // treat them as live / invite them as guests. Fully empty motifs keep the starter path.
  {
    bool occupied[16] = {};
    unsigned occupiedCount = 0;
    for (unsigned col = (base - 1) * appPatternWidth() + 1; col <= base * appPatternWidth(); ++col) {
      for (unsigned row = 1; row <= APP_PATTERN_ROWS; ++row) {
        const uint8_t ch = appPattern().grid[col][row].channel;
        if (ch < 1 || ch >= 16 || occupied[ch]) continue;
        occupied[ch] = true;
        ++occupiedCount;
      }
    }
    if (occupiedCount) {
      for (int ch = 1; ch < 15; ++ch) {
        if (occupied[ch]) continue;
        agenWork->mutes[ch] = true;
        agenWork->userMuted[ch] = true;
        agenWork->volumeBase[ch] = agenWork->volumeNow[ch] = 0;
        appStopVoiceAudio(ch);
      }
    }
  }
  agenWork->original=appPattern().grid;
  for(unsigned x=0;x<=APP_PATTERN_STEPS;++x)for(unsigned y=0;y<=APP_PATTERN_ROWS;++y)agenWork->notes[x][y]=appPattern().grid[x][y]; // interrupts stay enabled
  agenWork->foundation=analyzeCompanionContext(base,base,base,0);
  agenWork->harmony=companionMakeHarmony(agenWork->foundation,0); // one key for the entire performance
  uint32_t tonalWeight=0;for(unsigned pc=0;pc<12;++pc)tonalWeight+=agenWork->foundation.pitchClassWeight[pc];
  if(!tonalWeight){agenWork->harmony.rootPc=0;agenWork->harmony.isMinor=true;}
  agenWork->anchor=base;
  const unsigned working[2]={1,2};
  memcpy(agenWork->performance+1,agenWork->notes+(base-1)*appPatternWidth()+1,appPatternWidth()*sizeof(agenWork->notes[0]));
  for(unsigned ch=1;ch<15;++ch){
    unsigned sum=0,count=0,maxPoly=0;
    for(unsigned col=(base-1)*appPatternWidth()+1;col<=base*appPatternWidth();++col)for(unsigned row=1;row<=APP_PATTERN_ROWS;++row)
      if(appPattern().grid[col][row].channel==ch){sum+=autogenReferenceMidi(appPattern().grid[col][row],ch,row);++count;}
    for(unsigned col=(base-1)*appPatternWidth()+1;col<=base*appPatternWidth();++col){unsigned n=0;for(unsigned row=1;row<=APP_PATTERN_ROWS;++row)n+=appPattern().grid[col][row].channel==ch;maxPoly=max(maxPoly,n);}
    const int reference=count?sum/count:ch==6||ch==14?36:60;
    if(ch==11){agenWork->ch11Bass=reference<48&&maxPoly<=1;agenWork->ch11MaxPolyphony=max(1u,min(maxPoly,3u));}
    agenWork->registers[ch]=reference;
  }
  const unsigned phase=appIsPlaying()&&appPattern().step>0?(appPattern().step-1)%appPatternWidth():0;
  const uint32_t probabilitySeed=random(1,256);agenWork->seed=probabilitySeed;
  const unsigned repeats=toern_autogen_music::repeats(toern_autogen_music::Section::Groove,0,appPatternWidth(),(unsigned)appBpm(),autogenSettled());
  for(uint8_t ch:agenOrder)thinAutogenVoice(agenWork->performance,working[0],ch,probabilitySeed);
  if(!appIsPlaying())appPlay(true);
  {
    toern_audio::StateGuard guard;
    appPattern().grid=agenWork->notes;agen.start(working[0],appPatternWidth(),APP_PATTERN_STEPS,repeats);agen.pages[0]=working[0];agen.pages[1]=working[1];
    agenWork->building=false;agenRestoreUI=false;
    appInvalidateGenerationUndo();appPattern().step=(working[0]-1)*appPatternWidth()+phase+1;appPattern().stepForUI=appPattern().step;appPattern().page=working[0];appPattern().loop=1;
  }
  autogenMotifFingerprint(agenWork->motifFingerprint);
  autogenFocusMotif();appNoteActivity();appRequestRedraw();return true;
}
FLASHMEM void serviceAutogen(){
  if(!agen.active){
    if(agenRestoreUI){
      agenRestoreUI=false;
      appSyncEditorCursor();
    }
    return;
  }
  if(!appIsPlaying()||appPatternWidth()!=agen.width||!appCanPerform()){stopAutogen();return;}
  autogenFocusMotif();
  serviceAutogenMotif();
  serviceAutogenPerformance();
  if(!agen.needsBuild)return;
  ToernNoteScope<NoteGridView> performanceScope(appPattern().grid,agenWork->performance);
  if(!agenWork->building){
    memcpy(agenWork->performance+2*appPatternWidth()+1,agenWork->notes+(agenWork->anchor-1)*appPatternWidth()+1,appPatternWidth()*sizeof(agenWork->notes[0]));
    agenWork->source=3;agenWork->target=agen.target();agenWork->voice=0;
    if((agen.generation+1)%2==0)agenWork->seed=random(1,256)+(agen.generation+1)/2*37;
    agenWork->section=toern_autogen_music::section(agen.generation+1);
    if(autogenDeep()&&agenWork->section==toern_autogen_music::Section::Solo)agenWork->section=toern_autogen_music::Section::Groove;
    agenWork->channels=0;agenWork->flatVoices=0;
    const unsigned start=(agenWork->source-1)*appPatternWidth()+1;
    uint8_t softest[16],loudest[16]={},hits[16]={};
    memset(softest,255,sizeof(softest));
    for(unsigned x=start;x<start+appPatternWidth();++x)for(unsigned y=1;y<=APP_PATTERN_ROWS;++y){
      const unsigned ch=appPattern().grid[x][y].channel;
      if(!ch||ch>=16||!autogenRoleChannel(ch)||!companionChannelSupported(ch))continue;
      agenWork->channels|=1u<<ch;
      const uint8_t velocity=appPattern().grid[x][y].velocity;
      softest[ch]=min(softest[ch],velocity);loudest[ch]=max(loudest[ch],velocity);
      if(hits[ch]<255)++hits[ch];
    }
    // Three or more hits at one level were not shaped by hand: they may get a groove.
    for(unsigned ch=1;ch<16;++ch)if(hits[ch]>=3&&softest[ch]==loudest[ch])agenWork->flatVoices|=1u<<ch;
    agenWork->drawnVoices=agenWork->channels;
    agenWork->foundationVoice=0;
    // The vocals rest most of the time, so they cannot carry a build or a solo.
    for(unsigned candidate:{6u,14u,11u,13u,1u,2u,3u,4u,5u,7u,8u})if((autogenRoleChannel(candidate)==1||autogenRoleChannel(candidate)==6||autogenRoleChannel(candidate)>=11)&&(agenWork->channels&(1u<<candidate))&&!agenWork->userMuted[candidate]&&agenWork->volumeBase[candidate]>0){agenWork->foundationVoice=candidate;break;}
    agenWork->section=toern_autogen_music::supportedSection(agenWork->section,autogenRoleChannel(agenWork->foundationVoice));
    // Empty pages get a restrained starter using the existing companion engine.
    if(!agenWork->channels&&!agenWork->motifEdited)agenWork->channels=(1u<<1)|(1u<<2)|(1u<<3)|(1u<<11)|(1u<<13);
    agenWork->channels&=~agenWork->removedVoices;
    const unsigned next=agen.generation+1;
    // Vocals on voice 8 sing at the climaxes only, drawn or not. Muting the voice
    // or deleting its notes keeps it out, like any other guest.
    // A motif of vocals alone keeps playing them: there is nothing else to hear.
    for(unsigned ch:agenOrder)if(autogenRoleChannel(ch)==8){
      if(!toern_autogen_music::vocalWanted(next,agenWork->section,autogenDeep())){
        if(agenWork->channels&~(1u<<ch))agenWork->channels&=~(1u<<ch);
      }else if(agenWork->channels&&!(agenWork->removedVoices&(1u<<ch))&&!agenWork->userMuted[ch]&&agenWork->volumeBase[ch]>0&&!appVoiceDisabled(ch))agenWork->channels|=1u<<ch;
    }
    // Introduce at most one companion during development; keep the voice count bounded.
    unsigned count=0;for(unsigned ch=1;ch<15;++ch)if(agenWork->channels&(1u<<ch))++count;
    agenWork->chordPair=autogenAssignments.automatic(11)&&autogenAssignments.automatic(13)&&autogenAssignments.automatic(14)&&agenWork->ch11Bass&&(agenWork->channels&(1u<<11))
        &&!(agenWork->channels&((1u<<13)|(1u<<14)))&&!(agenWork->removedVoices&((1u<<13)|(1u<<14)))&&count<=5&&!agenWork->userMuted[13]&&!agenWork->userMuted[14]&&agenWork->volumeBase[13]>0&&agenWork->volumeBase[14]>0;
    if(agenWork->chordPair){agenWork->channels|=(1u<<13)|(1u<<14);count+=2;}
    // Guest voices fill what the motif leaves empty, entering in stages. A muted,
    // silenced or deleted voice is never a guest: muting it is the veto. Voice 6
    // is the sample bass (C2, lifts to C3) and voice 7 a second kick. The synth
    // bass on CH14 joins only when voice 6 is not already the bass.
    const unsigned limit=next<24&&(next/2)%12<3?7u:9u;
    bool hasBass=false;
    for(unsigned ch:agenOrder)if(agenWork->channels&(1u<<ch)){
      const unsigned role=autogenRoleChannel(ch);
      hasBass|=role==6||role==14||(ch==11&&autogenAssignments.automatic(ch)&&agenWork->ch11Bass);
    }
    for(unsigned candidate:{3u,11u,1u,7u,2u,6u,14u,4u,13u,5u}){
      if(!agenWork->channels||count>=limit)break;
      if(!autogenRoleChannel(candidate)||!toern_autogen_music::guestWanted(autogenRoleChannel(candidate),next,agenWork->section,autogenDeep()))continue;
      if((autogenRoleChannel(candidate)==6||autogenRoleChannel(candidate)==14)&&hasBass)continue;
      if(candidate==14&&(hasBass||(agenWork->channels&(1u<<6))))continue;
      if(!(agenWork->removedVoices&(1u<<candidate))&&!(agenWork->channels&(1u<<candidate))&&!agenWork->userMuted[candidate]&&agenWork->volumeBase[candidate]>0&&!appVoiceDisabled(candidate)){agenWork->channels|=1u<<candidate;++count;}
    }
    if(agenWork->section==toern_autogen_music::Section::Solo){
      bool drums=false;
      for(unsigned ch:agenOrder){
        const unsigned role=autogenRoleChannel(ch);
        if((role>=1&&role<=(autogenDeep()?4u:5u))||role==7)drums|=(agenWork->channels&(1u<<ch))&&!agenWork->userMuted[ch]&&agenWork->volumeBase[ch]>0;
      }
      agenWork->section=toern_autogen_music::supportedSection(agenWork->section,autogenRoleChannel(agenWork->foundationVoice),drums);
    }
    agenWork->passes=toern_autogen_music::repeats(agenWork->section,next,appPatternWidth(),(unsigned)appBpm(),autogenSettled());
    readAutogenProgression();
    agenWork->context=analyzeCompanionContext(agenWork->source,agenWork->source,agenWork->source,0);
    agenWork->groove=companionMakeGroove(agenWork->context,agenWork->target,agenWork->seed);
    clearCompanionPage(agenWork->target);agenWork->building=true;return;
  }
  // At most one voice per main-loop pass; no generator or I/O runs in the ISR.
  if(agenWork->voice<sizeof(agenOrder)){
    const uint8_t ch=agenOrder[agenWork->voice++];
    if(!(agenWork->channels&(1u<<ch))||agenWork->userMuted[ch]||appVoiceDisabled(ch))return;
    const unsigned role=autogenRoleChannel(ch);
    if(!role)return;
    if(role==8){placeAutogenVocal(agenWork->source,agenWork->target,agenWork->drawnVoices&(1u<<ch),ch);return;}
    if(ch==11&&role==11&&autogenDeep()&&!(agenWork->drawnVoices&(1u<<11))){placeAutogenDeepChords(agenWork->target,agen.generation+1);return;}
    if(((role==5&&autogenAssignments.automatic(ch)&&autogenDeep())||role==13)&&ch<=8&&!(agenWork->drawnVoices&(1u<<ch))){placeAutogenDeepMelody(agenWork->target,agen.generation+1,ch);return;}
    if(role==6&&ch<=8&&!(agenWork->drawnVoices&(1u<<ch))){placeAutogenSampleBass(agenWork->target,agen.generation+1,ch);thinAutogenVoice(appPattern().grid,agenWork->target,ch,agenWork->seed);return;}
    if(role==7&&!(agenWork->drawnVoices&(1u<<7))){mirrorAutogenKick(agenWork->target);thinAutogenVoice(appPattern().grid,agenWork->target,ch,agenWork->seed);return;}
    const bool mono=ch>=11&&(role==13||role==14||role==6);
    const unsigned next=agen.generation+1;
    if(mono&&autogenVoicePresent(agen.source(),ch)&&next%toern_autogen_register::phrasePages(appPatternWidth())!=0&&
        agenWork->pageRevision[agen.playing]==agenWork->motifRevision&&
        agenWork->pageSection[agen.playing]==agenWork->section){
      copyAutogenVoice(agen.source(),agenWork->target,ch);return;
    }
    CompanionContext ctx=analyzeCompanionContext(agenWork->source,agenWork->source,agenWork->source,ch);
    const unsigned arc=agenWork->section==toern_autogen_music::Section::Fill?3:agenWork->section==toern_autogen_music::Section::Build?2:
        agenWork->section==toern_autogen_music::Section::Variation||agenWork->section==toern_autogen_music::Section::Solo?1:0;
    // The synths are copied whole. Evolution reads at most 48 notes and shifts
    // each one on its own, which cut held chords off after the first half of a
    // page and bent held notes; the arranger voices and fits them instead.
    if((mono||ch==11)&&ctx.channelHitCount[ch])copyAutogenVoice(agenWork->source,agenWork->target,ch);
    else if(ctx.channelHitCount[ch])evolveCompanionChannelFromBase(agenWork->source,agenWork->target,ch,arc,
        agenWork->section==toern_autogen_music::Section::Fill,ctx,agenWork->harmony,agenWork->seed);
    else generateCompanionChannelPage(agenWork->target,ch,ctx,agenWork->harmony,agenWork->groove,agenWork->seed);
    arrangeAutogenChannel(agenWork->target,ch,agen.generation+1);
    thinAutogenVoice(appPattern().grid,agenWork->target,ch,agenWork->seed);
    return;
  }
  // Publish only after every cell is complete; timer commits on a page boundary.
  duckAutogenBeat(agenWork->target);
  {toern_audio::StateGuard guard;agenWork->pageRevision[agen.playing^1u]=agenWork->motifRevision;agenWork->pageSection[agen.playing^1u]=agenWork->section;agen.publish(agenWork->passes);agenWork->building=false;}
}
