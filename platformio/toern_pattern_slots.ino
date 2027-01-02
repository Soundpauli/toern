#include "src/toern_pattern_io.h"
using SubpatternReader = toern_pattern_io::Reader<File,Note,Device,MAX_STEPS,maxY>;
using SubpatternWriter = toern_pattern_io::Writer<File,Note,Device,MAX_STEPS,maxY>;
using SubpatternIoResult = toern_pattern_io::Result;
struct SubpatternMetadata {
  uint8_t length[16]{},longest=1;
  uint16_t pages[16]{},rows[16]{},mask=0;
  bool has[maxPages+1]{},mutes[maxPages][maxY]{};
  unsigned last=1;
};
static SubpatternMetadata subpatternMetadata[toern_pattern_slots::count],subpatternBuilding;
static NoteBank *subpatternCache[toern_pattern_slots::count] = {};
static uint8_t subpatternResidentMask=0;
static uint8_t subpatternHelperLetters=0,subpatternSavedLetters=0;
static uint8_t subpatternHelperWidth=0,subpatternSavedWidth=0;
static uint16_t subpatternHelperPages[toern_pattern_slots::count]={};
static uint16_t subpatternSavedPages[toern_pattern_slots::count]={};
static bool subpatternHelperReady=false;
static uint8_t subpatternHelperFillSlot=255,subpatternHelperFillCandidate=0;
static SubpatternReader subpatternHelperFillReader;
static bool subpatternHelperFilling=false;
static uint16_t patternFamilyPageMask[toern_pattern_slots::count]={};
static uint8_t subpatternDirtyMask=0,subpatternEmptyMask=0;
static unsigned long subpatternErrorUntil=0,subpatternRetryAt=0,subpatternSuccessUntil=0;
static bool subpatternSwitchArmed=false;
static bool subpatternGridReady=false,subpatternViewOn=false,subpatternViewDirty=false;
static uint8_t subpatternGridSlot=255,subpatternViewSlot=0;
static unsigned subpatternViewPage=1,subpatternSelectedPage=0;
static unsigned subpatternPendingPage=0,subpatternAppliedPage=1,subpatternAppliedX=1;
static unsigned subpatternFlowHoldPage=0;
static bool subpatternPageCopyBusy=false;
static uint8_t subpatternPageCopySlot=0,subpatternPageCopySourceSlot=0;
static unsigned subpatternPageCopySourcePage=1;
static unsigned subpatternPageCopyPage=1,subpatternPageCopyWidth=0,subpatternPageCopyFile=0;
DMAMEM static NoteBank subpatternPageCopyNotes;
static bool subpatternPageCopyMutes[maxY];
static void serviceSubpatternPageCopy();
static void applyCommittedSubpatternUi();
static SubpatternReader subpatternReadJob;
alignas(SubpatternWriter) static DMAMEM uint8_t subpatternWriteJobStorage[sizeof(SubpatternWriter)];
static SubpatternWriter &subpatternWriteJob = *new (subpatternWriteJobStorage) SubpatternWriter();
static uint8_t subpatternWritingSlot=255,subpatternLoadingSlot=255,subpatternCandidate=0;
static bool subpatternSawInvalid=false,subpatternRecovered=false;
static unsigned subpatternClearCell=0,subpatternMetaCell=0,subpatternLoadWidth=16;
enum SubpatternLoadPhase { SubLoadIdle,SubLoadClear,SubLoadRead,SubLoadMeta };
static SubpatternLoadPhase subpatternLoadPhase=SubLoadIdle;
// One main-loop slice. Clear, metadata and occupancy scans stay off the audio/UI path.
static constexpr unsigned subpatternWorkBudget=256;
static NoteBank *patternFamilyBlank=nullptr;
static uint16_t residentPageMasks[toern_pattern_slots::count]={};
static uint8_t residentPageMaskKnown=0;
static unsigned residentPageMaskWidth=0;
static uint8_t residentScanSlot=255;
static unsigned residentScanCell=0;
static uint16_t residentScanMask=0;
static void resetResidentPageMasks();
static bool serviceResidentPageMasks();
static uint16_t subpatternOverviewMask(uint8_t slot);
static bool subpatternReadHelperFile(unsigned file,uint8_t &width,uint8_t &letters,uint16_t *pages);
static void subpatternInstallLivePages(const uint16_t *pages);

// Root index is cooperative too. The renderer reads the current cache only.
static DMAMEM uint8_t subpatternFileMasks[1000];
static File subpatternIndexRoot;
static uint32_t subpatternIndexBrowser=~0u,subpatternIndexStorage=~0u;

static bool subpatternIndexBusy=false,subpatternIndexValid=false;

FLASHMEM static unsigned loadedPatternFile() {
  return subpatternFile>=1&&subpatternFile<=999?subpatternFile:SMP.file;
}
FLASHMEM static void subpatternFailure(){subpatternSuccessUntil=0;subpatternErrorUntil=millis()+1200;}
FLASHMEM static void subpatternCancelPreview() {
  subpatternReadJob.cancel();subpatternLoadPhase=SubLoadIdle;subpatternLoadingSlot=255;
  subpatternViewOn=false;subpatternViewDirty=false;subpatternSwitchArmed=false;
  subpatternGridReady=false;subpatternGridSlot=255;subpatternSelectedPage=0;subpatternPendingPage=0;
}
static void cancelLaunchpadSlotMasks();
static bool serviceLaunchpadSlotMasks();

FLASHMEM static void resetFileSubpattern() {
  subpatternPageCopyBusy=false;
  appStopPerformance();
  cancelLaunchpadSlotMasks();resetResidentPageMasks();
  subpatternWriteJob.abandon(SD);subpatternWritingSlot=255;
  subpatternReady=false;subpatternApplied=false;subpatternSelector=false;subpatternFlowHoldPage=0;
  subpatternFile=0;pendingNewPatternFile=0;deletedSubpatternSlots=0;subpatternSlot=0;
  subpatternSaveNew=false;subpatternOldSavePending=false;
  subpatternDirtyMask=0;subpatternEmptyMask=0;subpatternAvailable=0;
  memset(subpatternCache,0,sizeof(subpatternCache));subpatternResidentMask=0;
  subpatternHelperReady=false;subpatternHelperLetters=subpatternSavedLetters=0;
  subpatternHelperWidth=subpatternSavedWidth=0;
  memset(subpatternHelperPages,0,sizeof(subpatternHelperPages));
  memset(subpatternSavedPages,0,sizeof(subpatternSavedPages));
  subpatternHelperFillReader.cancel();subpatternHelperFilling=false;subpatternHelperFillSlot=255;
  subpatternCancelPreview();
}
FLASHMEM static void beginNewPattern() {
  const unsigned target=pendingNewPatternFile?pendingNewPatternFile:loadedPatternFile();
  resetFileSubpattern();SMP.file=target;subpatternFile=target;
}
FLASHMEM static uint8_t savedSubpatternMask(unsigned file) {
  return file>=1&&file<=999?subpatternFileMasks[file]:0;
}
FLASHMEM static void serviceSubpatternIndex() {
  if(currentMode!=&loadSaveTrack){if(subpatternIndexRoot)subpatternIndexRoot.close();subpatternIndexBusy=false;return;}
  if(subpatternIndexBrowser!=patternBrowserRevision||subpatternIndexStorage!=patternStorageRevision) {
    if(subpatternIndexRoot)subpatternIndexRoot.close();
    memset(subpatternFileMasks,0,sizeof(subpatternFileMasks));
    subpatternIndexBrowser=patternBrowserRevision;subpatternIndexStorage=patternStorageRevision;
    subpatternIndexBusy=true;subpatternIndexValid=false;++subpatternIndexPaintRevision;
    if(!SD.exists("patterns"))SD.mkdir("patterns");
    subpatternIndexRoot=SD.open("patterns");
    if(!subpatternIndexRoot){subpatternIndexBusy=false;subpatternFailure();}
    return;
  }
  if(!subpatternIndexBusy)return;
  File entry=subpatternIndexRoot.openNextFile();
  if(!entry){subpatternIndexRoot.close();subpatternIndexBusy=false;subpatternIndexValid=true;++subpatternIndexPaintRevision;return;}
  unsigned number;uint8_t slot;char canonical[40];
  snprintf(canonical,sizeof(canonical),"%s",entry.name());
  if(canonical[0]=='/')memmove(canonical,canonical+1,strlen(canonical));
  const bool isDir=entry.isDirectory();
  entry.close();
  if(isDir) {
    // patterns/<n>/ — probe nested slot files in one bounded pass.
    number=0;const char *p=canonical;
    if(*p<'1'||*p>'9')return;
    while(*p>='0'&&*p<='9'){number=number*10u+(*p++-'0');if(number>999)return;}
    if(*p||number<1||number>999)return;
    const uint8_t before=subpatternFileMasks[number];
    for(slot=0;slot<toern_pattern_slots::count;++slot) {
      char path[36],sidecar[40];
      if(!toern_pattern_slots::path(path,sizeof(path),number,slot))continue;
      if(SD.exists(path)){subpatternFileMasks[number]|=1u<<slot;continue;}
      // Recovery generations still occupy the slot for overwrite/browser dots.
      snprintf(sidecar,sizeof(sidecar),"%s.bak",path);
      if(SD.exists(sidecar)){subpatternFileMasks[number]|=1u<<slot;continue;}
      snprintf(sidecar,sizeof(sidecar),"%s.tmp",path);
      if(SD.exists(sidecar))subpatternFileMasks[number]|=1u<<slot;
    }
    const unsigned selected=currentMode->pos[3]>1?currentMode->pos[3]-1:0;
    if(before!=subpatternFileMasks[number]&&(number==selected||number==loadedPatternFile()))++subpatternIndexPaintRevision;
    return;
  }
  // Flat leftover patterns/<n>.txt during migration.
  const size_t len=strlen(canonical);
  if(len>4&&(!strcmp(canonical+len-4,".tmp")||!strcmp(canonical+len-4,".bak")
             ||!strcmp(canonical+len-4,".TMP")||!strcmp(canonical+len-4,".BAK")))canonical[len-4]=0;
  if(toern_pattern_slots::parse(canonical,number,slot)) {
    const uint8_t before=subpatternFileMasks[number];subpatternFileMasks[number]|=1u<<slot;
    const unsigned selected=currentMode->pos[3]>1?currentMode->pos[3]-1:0;
    if(before!=subpatternFileMasks[number]&&(number==selected||number==loadedPatternFile()))++subpatternIndexPaintRevision;
  }
}
// Occupancy and file presence are separate: empty trailing files still exist
// for loading/overwrite/deletion, but do not extend the displayed letter count.
static DMAMEM uint8_t subpatternContentMasks[1000],subpatternContentKnown[1000];
static uint32_t subpatternContentRevision=~0u;
static SubpatternReader subpatternContentReader;
static unsigned subpatternContentFile=0;
static uint8_t subpatternContentSlot=0,subpatternContentCandidate=0;
static bool subpatternContentReading=false;
FLASHMEM static bool subpatternRamHasNotes(const NoteBank *grid) {
  if(!grid)return false;
  for(uint16_t i=0;i<grid->count;++i)
    if(grid->notes[i].channel>=1&&grid->notes[i].channel<=16)return true;
  return false;
}
FLASHMEM static uint16_t subpatternHasNotesMask() {
  uint16_t mask=0;
  const unsigned pages=std::min((unsigned)std::max(effectivePageCount(),1),(unsigned)maxPages);
  for(unsigned page=1;page<=pages&&page<=16;++page)if(hasNotes[page])mask|=(uint16_t)(1u<<(page-1));
  return mask;
}
FLASHMEM static void resetResidentPageMasks() {
  residentPageMaskKnown=0;residentPageMaskWidth=maxX;residentScanSlot=255;residentScanCell=0;residentScanMask=0;
  memset(residentPageMasks,0,sizeof(residentPageMasks));
}
FLASHMEM static NoteBank *subpatternSlotBank(uint8_t slot) {
  return &noteBanks[slot<toern_pattern_slots::count?slot:0];
}
// Keep each letter in its own bank. A pointer that already names another
// letter must be rebound, never copied over the current letter.
FLASHMEM static void subpatternAdoptSlotBank() {
  if(subpatternSlot>=toern_pattern_slots::count)subpatternSlot=0;
  auto bank=subpatternSlotBank(subpatternSlot);
  if(note==bank)return;
  for(uint8_t slot=0;slot<toern_pattern_slots::count;++slot)if(note==subpatternSlotBank(slot)){note=bank;return;}
  if(note.bank)noteBankCopy(*bank,*note.bank);
  note=bank;
}
FLASHMEM static void subpatternBindSlot(uint8_t slot) {
  if(slot>=toern_pattern_slots::count)return;
  subpatternCache[slot]=subpatternSlotBank(slot);
  subpatternResidentMask|=(uint8_t)(1u<<slot);
}
FLASHMEM static const NoteBank *subpatternResidentGrid(uint8_t slot) {
  if(slot>=toern_pattern_slots::count)return nullptr;
  if(slot==subpatternSlot)return note.bank;
  if(subpatternResidentMask&(1u<<slot))return subpatternSlotBank(slot);
  return nullptr;
}
FLASHMEM static void subpatternRememberPages(uint8_t slot,uint16_t mask) {
  if(slot>=toern_pattern_slots::count)return;
  // A width change invalidates the saved page bits. Keep the old helper width
  // so overview reads fall back until the family is loaded again.
  if(subpatternHelperReady&&subpatternHelperWidth&&subpatternHelperWidth!=maxX)return;
  subpatternHelperPages[slot]=mask;
  if(mask)subpatternHelperLetters|=(uint8_t)(1u<<slot);
  else subpatternHelperLetters&=(uint8_t)~(1u<<slot);
  subpatternHelperWidth=(uint8_t)maxX;subpatternHelperReady=true;
}
FLASHMEM static uint16_t subpatternUnsavedMask(uint8_t slot) {
  if(slot>=toern_pattern_slots::count||!subpatternHelperReady)return 0;
  return (uint16_t)(subpatternHelperPages[slot]&~subpatternSavedPages[slot]);
}
FLASHMEM static void publishResidentPageMask(uint8_t slot,uint16_t mask) {
  if(slot>=toern_pattern_slots::count)return;
  if(residentPageMaskWidth!=maxX)resetResidentPageMasks();
  const bool changed=!(residentPageMaskKnown&(1u<<slot))||residentPageMasks[slot]!=mask;
  residentPageMasks[slot]=mask;residentPageMaskKnown|=(uint8_t)(1u<<slot);
  subpatternRememberPages(slot,mask);
  if(changed)appControllerStateChanged();
}
// Budgeted RAM scan. The selector overlay reads the published mask and does not
// walk every resident bank on each frame.
static bool serviceResidentPageMasks() {
  if(!subpatternsEnabled||maxX<1)return false;
  if(residentPageMaskWidth!=maxX)resetResidentPageMasks();
  if(residentScanSlot>=toern_pattern_slots::count) {
    uint8_t slot=255;
    const uint8_t prefer=subpatternSelector||subpatternSwitchArmed||subpatternReady?subpatternSelected:subpatternSlot;
    if(prefer<toern_pattern_slots::count&&subpatternResidentGrid(prefer)&&!(residentPageMaskKnown&(1u<<prefer)))slot=prefer;
    for(uint8_t i=0;i<toern_pattern_slots::count&&slot>=toern_pattern_slots::count;++i)
      if(subpatternResidentGrid(i)&&!(residentPageMaskKnown&(1u<<i)))slot=i;
    // Keep refreshing resident masks in the background so edits and width changes
    // reach the overview without a renderer scan.
    static uint8_t residentScanCursor=0;
    for(uint8_t n=0;n<toern_pattern_slots::count&&slot>=toern_pattern_slots::count;++n) {
      const uint8_t i=(uint8_t)((residentScanCursor+n)%toern_pattern_slots::count);
      if(subpatternResidentGrid(i)){slot=i;residentScanCursor=(uint8_t)((i+1)%toern_pattern_slots::count);}
    }
    if(slot>=toern_pattern_slots::count)return false;
    residentScanSlot=slot;residentScanCell=0;residentScanMask=0;
  }
  const NoteBank *grid=subpatternResidentGrid(residentScanSlot);
  if(!grid){residentScanSlot=255;return true;}
  const unsigned end=grid->count;
  for(unsigned n=0;n<subpatternWorkBudget&&residentScanCell<end;++n,++residentScanCell) {
    const uint8_t channel=grid->notes[residentScanCell].channel;
    if(channel<1||channel>16||grid->notes[residentScanCell].step<1)continue;
    const unsigned page=(grid->notes[residentScanCell].step-1)/maxX;
    if(page<16)residentScanMask|=(uint16_t)(1u<<page);
  }
  if(residentScanCell<end)return true;
  publishResidentPageMask(residentScanSlot,residentScanMask);
  residentScanSlot=255;residentScanCell=0;residentScanMask=0;
  return true;
}
static unsigned lpMaskFile = 0, lpMaskWidth = 0;
static uint32_t lpMaskRev = ~0u;
static uint8_t lpMaskKnown = 0, lpMaskScanSlot = 0, lpMaskCandidate = 0;
static uint16_t lpMaskPages[toern_pattern_slots::count] = {};
FLASHMEM static uint16_t subpatternOverviewMask(uint8_t slot) {
  if(slot>=toern_pattern_slots::count)return 0;
  // The loaded family reads the RAM helper. Sibling pattern files are not opened
  // just to paint the overview.
  if(subpatternHelperReady&&subpatternHelperWidth==maxX)return subpatternHelperPages[slot];
  if(residentPageMaskWidth==maxX&&(residentPageMaskKnown&(1u<<slot)))return residentPageMasks[slot];
  if(slot==subpatternSlot)return subpatternHasNotesMask();
  if(loadedPatternFile()==lpMaskFile&&lpMaskRev==patternStorageRevision&&lpMaskWidth==maxX&&(lpMaskKnown&(1u<<slot)))
    return lpMaskPages[slot];
  return 0;
}
FLASHMEM static uint8_t subpatternContentMask(unsigned file) {
  if(file<1||file>999)return 0;
  uint8_t mask=subpatternContentRevision==patternStorageRevision?subpatternContentMasks[file]:0;
  if(file==loadedPatternFile()&&subpatternHelperReady&&subpatternHelperWidth==maxX) {
    for(uint8_t slot=0;slot<toern_pattern_slots::count;++slot) {
      if(subpatternHelperPages[slot])mask|=1u<<slot;
      else mask&=~(1u<<slot);
    }
  }
  return mask;
}
FLASHMEM static void cancelSubpatternContentRead() {
  subpatternContentReader.cancel();subpatternContentReading=false;
}
FLASHMEM static bool serviceSubpatternContentCounts() {
  if(currentMode!=&loadSaveTrack){cancelSubpatternContentRead();return false;}
  if(subpatternContentRevision!=patternStorageRevision) {
    cancelSubpatternContentRead();memset(subpatternContentMasks,0,sizeof(subpatternContentMasks));
    memset(subpatternContentKnown,0,sizeof(subpatternContentKnown));subpatternContentRevision=patternStorageRevision;
    ++subpatternIndexPaintRevision;return true;
  }
  const unsigned selected=currentMode->pos[3]>1?currentMode->pos[3]-1:0;
  const unsigned wanted=selected&&savedSubpatternMask(selected)?selected:loadedPatternFile();
  if(wanted<1||wanted>999){cancelSubpatternContentRead();return false;}
  if(subpatternContentKnown[wanted]!=255) {
    uint8_t width=0,letters=0;uint16_t pages[toern_pattern_slots::count]={};
    if(wanted==loadedPatternFile()&&subpatternHelperReady&&subpatternHelperWidth==maxX) {
      uint8_t mask=0;for(uint8_t slot=0;slot<toern_pattern_slots::count;++slot)if(subpatternHelperPages[slot])mask|=1u<<slot;
      subpatternContentMasks[wanted]=mask;subpatternContentKnown[wanted]=255;++subpatternIndexPaintRevision;return true;
    }
    if(subpatternReadHelperFile(wanted,width,letters,pages)) {
      uint8_t mask=0;for(uint8_t slot=0;slot<toern_pattern_slots::count;++slot)if(pages[slot])mask|=1u<<slot;
      subpatternContentMasks[wanted]=mask;subpatternContentKnown[wanted]=255;++subpatternIndexPaintRevision;return true;
    }
  }
  if(subpatternContentReading&&subpatternContentFile!=wanted){cancelSubpatternContentRead();return true;}
  if(subpatternContentReading) {
    const auto result=subpatternContentReader.tick(SD);if(result==SubpatternIoResult::Running)return true;
    if(result!=SubpatternIoResult::Valid&&++subpatternContentCandidate<3) {
      char base[36],path[44];toern_pattern_slots::path(base,sizeof(base),wanted,subpatternContentSlot);
      snprintf(path,sizeof(path),"%s.%s",base,subpatternContentCandidate==1?"tmp":"bak");
      subpatternContentReader.begin(path,subpatternContentCandidate==1);return true;
    }
    const uint8_t bit=1u<<subpatternContentSlot;
    if(result==SubpatternIoResult::Valid&&subpatternContentReader.hasNotes())subpatternContentMasks[wanted]|=bit;
    else subpatternContentMasks[wanted]&=~bit;
    subpatternContentKnown[wanted]|=bit;subpatternContentReading=false;++subpatternIndexPaintRevision;return true;
  }
  for(uint8_t slot=0;slot<toern_pattern_slots::count;++slot) {
    const uint8_t bit=1u<<slot;if(subpatternContentKnown[wanted]&bit)continue;
    if(wanted==loadedPatternFile()&&subpatternHelperReady&&subpatternHelperWidth==maxX) {
      if(subpatternHelperPages[slot])subpatternContentMasks[wanted]|=bit;
      else subpatternContentMasks[wanted]&=~bit;
      subpatternContentKnown[wanted]|=bit;++subpatternIndexPaintRevision;return true;
    }
    if(!(savedSubpatternMask(wanted)&bit)){subpatternContentKnown[wanted]|=bit;continue;}
    char path[36];
    auto exists=[](const char *p){return SD.exists(p);};
    if(!toern_pattern_slots::resolve(path,sizeof(path),wanted,slot,exists))
      toern_pattern_slots::path(path,sizeof(path),wanted,slot);
    subpatternContentFile=wanted;subpatternContentSlot=slot;subpatternContentCandidate=0;
    subpatternContentReader.begin(path,false);subpatternContentReading=true;return true;
  }
  return false;
}

FLASHMEM static void drawPatternSlotDots(uint8_t mask,CRGB color) {
  const unsigned count=toern_pattern_slots::displayCount(mask);
  const int start=maxX>=32?10:5;
  for(unsigned i=0;i<count;++i)light(start+2*i,7,color);
}
FLASHMEM static void patternDestination(char *out,size_t size,unsigned file) {
  const uint8_t slot=subpatternFile==file?(subpatternSavingPrevious?subpatternPreviousSlot:subpatternSlot):0;
  if(!toern_pattern_slots::path(out,size,file,slot))out[0]=0;
}
FLASHMEM static void subpatternAddMetadata(SubpatternMetadata &meta,unsigned cell,const Note &value) {
  if(value.channel<1||value.channel>16||maxX==0)return;
  const unsigned x=cell/maxY+1,y=cell%maxY+1,page=(x-1)/maxX+1;
  if(page>maxPages||page>(unsigned)effectivePageCount())return;
  meta.has[page]=true;meta.mask|=1u<<(page-1);meta.last=std::max(meta.last,page);
  if(value.channel<16){const unsigned ch=value.channel;meta.length[ch]=page;
    meta.pages[ch]|=1u<<(page-1);meta.rows[ch]|=1u<<(y-1);meta.longest=std::max(meta.longest,(uint8_t)page);}
}
FLASHMEM static void subpatternStartLoad(uint8_t slot) {
  subpatternReadJob.cancel();subpatternLoadingSlot=slot;subpatternGridReady=false;subpatternGridSlot=255;
  subpatternLoadWidth=maxX;subpatternCandidate=0;subpatternSawInvalid=false;subpatternRecovered=false;
  subpatternBuilding=SubpatternMetadata{};subpatternMetaCell=0;
  // Each letter owns noteBanks[slot]. Never clear or borrow the playing bank.
  subpatternGrid=subpatternSlotBank(slot);
  if(slot==subpatternSlot) {
    if(note.bank!=subpatternGrid){subpatternLoadPhase=SubLoadIdle;subpatternFailure();return;}
    subpatternBindSlot(slot);
    memcpy(subpatternBuilding.mutes,subpatternMetadata[slot].mutes,sizeof(pageMutes));
    subpatternLoadPhase=SubLoadMeta;return;
  }
  if(subpatternResidentMask&(1u<<slot)) {
    subpatternBindSlot(slot);
    memcpy(subpatternBuilding.mutes,subpatternMetadata[slot].mutes,sizeof(pageMutes));
    subpatternLoadPhase=SubLoadMeta;return;
  }
  subpatternClearCell=0;subpatternLoadPhase=SubLoadClear;
}
FLASHMEM static void serviceSubpatternLoad() {
  if(subpatternLoadPhase==SubLoadIdle)return;
  if(subpatternLoadWidth!=maxX){const uint8_t slot=subpatternLoadingSlot;subpatternStartLoad(slot);return;}
  if(subpatternLoadPhase==SubLoadClear) {
    // Fixed-size RAM2 initialization, sliced so the loop can service input and audio.
    if(subpatternGrid)noteBankClear(*subpatternGrid);
    subpatternClearCell=1;
    if(subpatternClearCell) {
      char path[36];
      auto exists=[](const char *p){return SD.exists(p);};
      if(!toern_pattern_slots::resolve(path,sizeof(path),subpatternFile,subpatternLoadingSlot,exists))
        toern_pattern_slots::path(path,sizeof(path),subpatternFile,subpatternLoadingSlot);
      subpatternReadJob.begin(path,false,subpatternGrid,maxX,&subpatternBuilding.mutes[0][0],offsetof(Device,pageMutes),sizeof(pageMutes));subpatternLoadPhase=SubLoadRead;
    }
    return;
  }
  if(subpatternLoadPhase==SubLoadRead) {
    const auto result=subpatternReadJob.tick(SD);if(result==SubpatternIoResult::Running)return;
    if(result==SubpatternIoResult::Valid) {
      subpatternRecovered=subpatternCandidate>0;subpatternEmptyMask&=~(1u<<subpatternLoadingSlot);
      publishResidentPageMask(subpatternLoadingSlot,subpatternReadJob.pageMask());
      subpatternLoadPhase=SubLoadMeta;return;
    }
    subpatternSawInvalid|=result!=SubpatternIoResult::Missing;
    if(++subpatternCandidate<3) {
      char base[36],path[44];toern_pattern_slots::path(base,sizeof(base),subpatternFile,subpatternLoadingSlot);
      snprintf(path,sizeof(path),"%s.%s",base,subpatternCandidate==1?"tmp":"bak");
      subpatternReadJob.begin(path,subpatternCandidate==1,subpatternGrid,maxX,&subpatternBuilding.mutes[0][0],offsetof(Device,pageMutes),sizeof(pageMutes));return;
    }
    if(subpatternSawInvalid){subpatternCancelPreview();subpatternSelector=false;subpatternFailure();return;}
    subpatternEmptyMask|=1u<<subpatternLoadingSlot;publishResidentPageMask(subpatternLoadingSlot,0);subpatternLoadPhase=SubLoadMeta;return;
  }
  // Metadata is computed in the main loop over fixed-size RAM2, never in PIT.
  const unsigned end=subpatternGrid?subpatternGrid->count:0;
  for(unsigned n=0;n<subpatternWorkBudget&&subpatternMetaCell<end;++n,++subpatternMetaCell)
    {
      const StoredNote &item=subpatternGrid->notes[subpatternMetaCell];
      const unsigned cell=(item.step-1)*maxY+(item.row-1);
      subpatternAddMetadata(subpatternBuilding,cell,noteFromStored(item));
    }
  if(subpatternMetaCell==end) {
    if(!voiceMode&&loopLength>0)subpatternBuilding.last=std::min(loopLength,effectivePageCount());
    const uint8_t slot=subpatternLoadingSlot;
    if(subpatternGrid!=subpatternSlotBank(slot)||(subpatternGrid==note.bank&&slot!=subpatternSlot)){
      subpatternCancelPreview();subpatternSelector=false;subpatternFailure();return;
    }
    subpatternMetadata[slot]=subpatternBuilding;subpatternBindSlot(slot);
    publishResidentPageMask(slot,subpatternBuilding.mask);
    if(!(subpatternEmptyMask&(1u<<slot)))subpatternAvailable|=1u<<slot;
    if(subpatternRecovered)subpatternDirtyMask|=1u<<slot;
    subpatternGridSlot=slot;subpatternGridReady=true;subpatternLoadPhase=SubLoadIdle;
    subpatternViewDirty=true;
  }
}
FLASHMEM static void subpatternCaptureSettings(Device &settings,unsigned file) {
  memcpy(&settings,&SMP,sizeof(settings));settings.file=file;
  for(unsigned ch=0;ch<maxY;++ch){settings.globalMutes[ch]=globalMutes[ch];
    for(unsigned page=0;page<maxPages;++page)settings.pageMutes[page][ch]=pageMutes[page][ch];}
}
FLASHMEM static bool subpatternCellHasNotes(uint8_t slot, unsigned page);

FLASHMEM static void subpatternShowVisible(uint8_t slot) {
  if(slot>=toern_pattern_slots::count||!subpatternCache[slot])return;
  const unsigned maxPg=std::min((unsigned)std::max(effectivePageCount(),1),(unsigned)maxPages);
  unsigned page=subpatternSelectedPage?subpatternSelectedPage:std::max(GLOB.edit,1u);
  if(page<1)page=1;
  if(page>maxPg)page=maxPg;
  subpatternSelectedPage=page;subpatternViewPage=page;subpatternViewSlot=slot;subpatternViewOn=true;subpatternViewDirty=false;
}
FLASHMEM static bool subpatternTurn(int delta) {
  appStopPerformance();
  if(!subpatternsEnabled||subpatternPageCopyBusy||fastRecordActive||isRecording||childLockEnabled||imageMode
      ||patternFamilyBusy()||subpatternFile>999||loadedPatternFile()<1)return true;
  // A pending or just-committed switch must not swallow the next FN+encoder 2 turn.
  if(subpatternApplied)applyCommittedSubpatternUi();
  if(subpatternReady||subpatternSwitchArmed){
    {
      toern_audio::StateGuard guard;
      if(!subpatternApplied){subpatternReady=false;subpatternSwitchArmed=false;}
    }
    applyCommittedSubpatternUi();
    subpatternCancelPreview();
  }
  if(!subpatternSelector){
    subpatternErrorUntil=0;subpatternSuccessUntil=0;
    if(!subpatternFile){subpatternFile=loadedPatternFile();subpatternSlot=0;subpatternNotePagesLoaded();}
    subpatternSelected=subpatternSlot;subpatternSelectedPage=std::max(GLOB.edit,1u);subpatternSelector=true;
  }
  const uint8_t target=toern_pattern_slots::select(subpatternSelected,delta<0?-1:delta>0?1:0);
  if(target!=subpatternSelected||!subpatternGridReady){subpatternSelected=target;
    subpatternViewOn=false;subpatternStartLoad(target);}
  return true;
}
FLASHMEM static bool subpatternPageTurn(int delta) {
  if(!subpatternSelector||delta==0)return true;
  const unsigned maxPg=std::min((unsigned)std::max(effectivePageCount(),1),(unsigned)maxPages);
  int current=subpatternSelectedPage?(int)subpatternSelectedPage:(int)std::max(GLOB.edit,1u);
  int next=current+(delta<0?-1:1);
  if(next<1)next=1;
  if(next>(int)maxPg)next=(int)maxPg;
  if((unsigned)next!=subpatternSelectedPage){
    subpatternSelectedPage=(unsigned)next;
    if(subpatternGridReady)subpatternShowVisible(subpatternSelected);
    else subpatternViewDirty=true;
  }
  return true;
}
FLASHMEM static bool subpatternOverlayVisible() {
  // While playing, the pending letter/page is already confirmed in the top-right
  // after the switch. Keep the centered label only for stopped switches and FN selection.
  const bool pendingLabel=currentMode==&draw&&((fnHeld&&subpatternSelector)||(!isNowPlaying&&(subpatternSwitchArmed||subpatternReady)));
  if (currentMode==&singleMode) return (int32_t)(subpatternErrorUntil-millis())>0;
  return (currentMode==&draw||currentMode==&loadSaveTrack) &&
    (pendingLabel||patternFamilyBusy()||subpatternPageCopyBusy
      ||(int32_t)(subpatternErrorUntil-millis())>0||(int32_t)(subpatternSuccessUntil-millis())>0);
}
FLASHMEM static void lightSubpatternOverviewRect(int x0,int y0,int x1,int y1,CRGB color) {
  for(int x=x0;x<=x1;++x){
    if(x>=1&&x<=(int)maxX){
      if(y0>=1&&y0<=(int)maxY)light(x,y0,color);
      if(y1!=y0&&y1>=1&&y1<=(int)maxY)light(x,y1,color);
    }
  }
  for(int y=y0+1;y<y1;++y){
    if(y<1||y>(int)maxY)continue;
    if(x0>=1&&x0<=(int)maxX)light(x0,y,color);
    if(x1!=x0&&x1>=1&&x1<=(int)maxX)light(x1,y,color);
  }
}
FLASHMEM static void drawSubpatternOverlay() {
  if(subpatternPageCopyBusy){drawCenteredOverlayLabel("COPY",UI_BLUE);return;}
  if(patternFamilyBusy()){drawCenteredOverlayLabel("WAIT",UI_BLUE);return;}
  if((int32_t)(subpatternSuccessUntil-millis())>0){drawStorageResultFrame(true,false,700u-(subpatternSuccessUntil-millis()));return;}
  if((int32_t)(subpatternErrorUntil-millis())>0){drawStorageResultFrame(false,false,std::min(600u,1200u-(unsigned)(subpatternErrorUntil-millis())));return;}
  if(isNowPlaying&&!subpatternSelector)return;
  char text[6];
  const unsigned maxPg=std::min((unsigned)std::max(effectivePageCount(),1),(unsigned)maxPages);
  const unsigned requestedPage=subpatternReady?subpatternPendingPage:subpatternSelectedPage;
  const unsigned page=std::min(std::max(requestedPage?requestedPage:std::max(GLOB.edit,1u),1u),maxPg);
  snprintf(text,sizeof(text),"%c%u",'A'+subpatternSelected,page);
  const CRGB labelColor=subpatternCellHasNotes(subpatternSelected,page)?UI_GREEN:UI_BLUE;
  if(maxX<32||!subpatternSelector){drawCenteredOverlayLabel(text,labelColor);return;}
  // The overlay is transient: FastLEDshow restores the underlying note matrix.
  for(unsigned x=1;x<=maxX;++x)for(unsigned y=1;y<=maxY;++y)light(x,y,CRGB(0,0,0));
  drawText(text,2,7,labelColor);
  const unsigned pageBase=((page-1)/8)*8+1;
  const unsigned currentPage=isNowPlaying?appControllerPlayheadPage():std::max(GLOB.edit,1u);
  const uint32_t now=millis();
  for(uint8_t slot=0;slot<toern_pattern_slots::count;++slot) {
    const uint16_t mask=subpatternOverviewMask(slot);
    for(unsigned col=0;col<8;++col) {
      const unsigned p=pageBase+col;
      if(p>maxPg)continue;
      const bool notes=(mask&(1u<<(p-1)))!=0;
      const bool current=slot==subpatternSlot&&p==currentPage;
      const bool selected=slot==subpatternSelected&&p==page;
      const bool unsaved=notes&&(subpatternUnsavedMask(slot)&(1u<<(p-1)));
      const uint32_t rgb=toern_subpattern_visual::cellRgb(slot,notes,current,selected,now,unsaved);
      light((int)maxX-15+2*col,15-2*slot,CRGB((rgb>>16)&255,(rgb>>8)&255,rgb&255));
    }
  }
  // Inset by one pixel so the row frame and cursor square can close on the right.
  // Row H sits on y=1, so its lower edge stays on the panel boundary.
  const int rowY=15-2*(int)subpatternSelected;
  const int left=(int)maxX-16;
  lightSubpatternOverviewRect(left,rowY-1,(int)maxX,rowY+1,CRGB(120,120,120));
  const int cursorX=left+1+2*(int)((page-1)%8);
  lightSubpatternOverviewRect(cursorX-1,rowY-1,cursorX+1,rowY+1,CRGB(255,0,0));
}
FLASHMEM static bool subpatternFnRelease() {
  if(!subpatternSelector)return false;
  subpatternSelector=false;
  if(currentMode!=&draw){subpatternCancelPreview();return false;}
  if(subpatternSelected==subpatternSlot){
    const unsigned maxPg=std::min((unsigned)std::max(effectivePageCount(),1),(unsigned)maxPages);
    const unsigned page=subpatternSelectedPage;
    if(page>=1&&page<=maxPg&&page!=GLOB.edit){
      extern void appControllerSetEditPage(unsigned page);
      appControllerSetEditPage(page);
      subpatternCancelPreview();return true;
    }
    subpatternCancelPreview();return false;
  }
  subpatternPendingSlot=subpatternSelected;subpatternSwitchArmed=true;return false;
}

// Constant-size publication only: no SD, full-grid copy, scan, or encoder I/O.
static bool subpatternCommitAtStepStart() {
  if(!subpatternReady||fastRecordActive||isRecording||(isNowPlaying&&!subpatternBoundary))return false;
  subpatternPreviousSlot=subpatternSlot;subpatternOutgoingGrid=note.bank;
  subpatternDirtyMask|=1u<<subpatternPreviousSlot;
  subpatternBindSlot(subpatternPendingSlot);
  note=subpatternSlotBank(subpatternPendingSlot);subpatternSlot=subpatternPendingSlot;
  const auto &meta=subpatternMetadata[subpatternSlot];
  memcpy(voicePageLen,meta.length,sizeof(voicePageLen));memcpy(voicePageMask,meta.pages,sizeof(voicePageMask));
  memcpy(voiceRowMask,meta.rows,sizeof(voiceRowMask));memcpy(hasNotes,meta.has,sizeof(hasNotes));
  memcpy(pageMutes,meta.mutes,sizeof(pageMutes));memcpy(SMP.pageMutes,meta.mutes,sizeof(pageMutes));
  voiceModePages=meta.longest;
  for(int ch=0;ch<16;++ch)voiceLoopCount[ch]=1;
  const unsigned maxPg=std::min((unsigned)std::max(effectivePageCount(),1),(unsigned)maxPages);
  unsigned page=subpatternPendingPage;
  if(page<1||page>maxPg){
    page=std::max(GLOB.edit,1u);
    if(page>maxPg||!hasNotes[page]){page=1;for(unsigned p=1;p<=maxPg;++p)if(hasNotes[p]){page=p;break;}}
  }
  unsigned last=1;
  for(unsigned p=1;p<=maxPg;++p)if(meta.has[p]||hasNotes[p])last=p;
  // Keep the selected page inside the playback window so a short lastPage cannot wrap F3 onto F1.
  if(page>last)last=page;
  lastPage=last;
  const unsigned col=maxX&&GLOB.x?((GLOB.x-1)%maxX+1):1;
  GLOB.page=GLOB.edit=page;editpage=page;GLOB.x=(page-1)*maxX+col;beat=beatForUI=(page-1)*maxX+1;
  subpatternFlowHoldPage=page;
  loopCount=1;pendingPage=0;SMP.file=subpatternFile;
  for(unsigned ch=0;ch<maxY;++ch)SMP.mute[ch]=pageMixActive()?pageMutes[page-1][ch]:globalMutes[ch];
  if(subpatternEmptyMask&(1u<<subpatternSlot))subpatternDirtyMask|=1u<<subpatternSlot;
  subpatternReady=false;subpatternBoundary=false;subpatternSwitchArmed=false;subpatternViewOn=false;
  subpatternAppliedPage=page;subpatternAppliedX=GLOB.x;
  subpatternGridReady=false;subpatternSelectedPage=0;subpatternPendingPage=0;__DMB();subpatternApplied=true;return true;
}
// A stale encoder read after an ISR commit must not become the new edit page.
// Acknowledge the frozen committed coordinates before handling newer input.
FLASHMEM static void applyCommittedSubpatternUi() {
  if(!subpatternApplied)return;
  {
    toern_audio::StateGuard guard;
    if(!subpatternApplied)return;
    GLOB.edit=subpatternAppliedPage;editpage=subpatternAppliedPage;GLOB.x=subpatternAppliedX;
    subpatternApplied=false;
  }
  showPageSelectionOverlay();
  if(currentMode==&draw||currentMode==&singleMode){
    currentMode->pos[3]=GLOB.x;Encoder[3].writeCounter((int32_t)GLOB.x);
    syncCtrlPageEncoderMax();
    syncCtrlPageEncoder(GLOB.edit);
    applyDrawSingleYEncoderLimits();
  }
}
void subpatternRememberPageMute(unsigned page,int channel,bool muted) {
  if(subpatternSlot<toern_pattern_slots::count&&page>=1&&page<=maxPages&&channel>=0&&channel<(int)maxY)
    subpatternMetadata[subpatternSlot].mutes[page-1][channel]=muted;
}
void subpatternSyncActiveMetadata() {
  if(subpatternSlot>=toern_pattern_slots::count)return;
  subpatternAdoptSlotBank();
  subpatternBindSlot(subpatternSlot);
  auto &meta=subpatternMetadata[subpatternSlot];meta=SubpatternMetadata{};
  memcpy(meta.mutes,pageMutes,sizeof(pageMutes));
  memcpy(meta.length,voicePageLen,sizeof(voicePageLen));memcpy(meta.pages,voicePageMask,sizeof(voicePageMask));
  memcpy(meta.rows,voiceRowMask,sizeof(voiceRowMask));memcpy(meta.has,hasNotes,sizeof(hasNotes));
  meta.longest=voiceModePages;meta.last=lastPage;
  for(unsigned p=1;p<=maxPages;++p)if(hasNotes[p])meta.mask|=1u<<(p-1);
  publishResidentPageMask(subpatternSlot,meta.mask);
}
FLASHMEM static bool subpatternReadHelperFile(unsigned file,uint8_t &width,uint8_t &letters,uint16_t *pages) {
  char path[36];
  if(!toern_pattern_slots::helperPath(path,sizeof(path),file)||!SD.exists(path))return false;
  File input=SD.open(path);
  if(!input||input.size()<toern_pattern_slots::helperBytes){if(input)input.close();return false;}
  uint8_t raw[toern_pattern_slots::helperBytes];
  const bool readOk=input.read(raw,sizeof(raw))==(int)sizeof(raw);
  input.close();
  if(!readOk||raw[0]!='T'||raw[1]!='S'||raw[2]!='U'||raw[3]!='H'||raw[4]!=1)return false;
  width=raw[5];letters=raw[6];
  if(width!=16&&width!=32)return false;
  for(uint8_t slot=0;slot<toern_pattern_slots::count;++slot)
    pages[slot]=(uint16_t)raw[7+slot*2]|((uint16_t)raw[8+slot*2]<<8);
  return true;
}
FLASHMEM static uint16_t subpatternBankPageMask(const NoteBank *grid) {
  uint16_t mask=0;
  if(!grid||maxX<1)return 0;
  for(uint16_t i=0;i<grid->count;++i) {
    const uint8_t channel=grid->notes[i].channel;
    if(channel<1||channel>16||grid->notes[i].step<1)continue;
    const unsigned page=(grid->notes[i].step-1)/maxX;
    if(page<16)mask|=(uint16_t)(1u<<page);
  }
  return mask;
}
FLASHMEM static void subpatternInstallLivePages(const uint16_t *pages) {
  subpatternHelperFillReader.cancel();subpatternHelperFilling=false;subpatternHelperFillSlot=255;
  subpatternHelperLetters=0;
  for(uint8_t slot=0;slot<toern_pattern_slots::count;++slot) {
    subpatternHelperPages[slot]=pages[slot];
    if(pages[slot])subpatternHelperLetters|=(uint8_t)(1u<<slot);
  }
  subpatternHelperWidth=(uint8_t)maxX;
  subpatternHelperReady=loadedPatternFile()>=1&&loadedPatternFile()<=999;
}
FLASHMEM static void subpatternLoadHelper() {
  subpatternHelperFillReader.cancel();subpatternHelperFilling=false;subpatternHelperFillSlot=255;
  subpatternHelperReady=false;subpatternHelperLetters=subpatternSavedLetters=0;
  subpatternHelperWidth=subpatternSavedWidth=0;
  memset(subpatternHelperPages,0,sizeof(subpatternHelperPages));
  memset(subpatternSavedPages,0,sizeof(subpatternSavedPages));
  if(!subpatternsEnabled)return;
  const unsigned file=loadedPatternFile();
  if(file<1||file>999)return;
  uint8_t width=0,letters=0;uint16_t pages[toern_pattern_slots::count]={};
  if(subpatternReadHelperFile(file,width,letters,pages)&&width==maxX) {
    memcpy(subpatternSavedPages,pages,sizeof(pages));
    memcpy(subpatternHelperPages,pages,sizeof(pages));
    subpatternSavedLetters=subpatternHelperLetters=letters;
    subpatternSavedWidth=subpatternHelperWidth=width;subpatternHelperReady=true;
  } else {
    // Old cards have no helper yet. Seed the active letter and fill siblings
    // cooperatively, one reader tick at a time.
    subpatternSavedWidth=subpatternHelperWidth=(uint8_t)maxX;subpatternHelperReady=true;
    subpatternHelperFillSlot=0;subpatternHelperFillCandidate=0;subpatternHelperFilling=false;
  }
  // The active bank is authoritative for the letter just loaded.
  const uint16_t activeMask=subpatternMetadata[subpatternSlot].mask;
  subpatternRememberPages(subpatternSlot,activeMask);
  if(subpatternHelperFillSlot<toern_pattern_slots::count) {
    subpatternSavedPages[subpatternSlot]=activeMask;
    if(activeMask)subpatternSavedLetters|=(uint8_t)(1u<<subpatternSlot);
    else subpatternSavedLetters&=(uint8_t)~(1u<<subpatternSlot);
  }
}
FLASHMEM static bool subpatternServiceHelperFill() {
  if(subpatternHelperFillSlot>=toern_pattern_slots::count)return false;
  const unsigned file=loadedPatternFile();
  if(file<1||file>999){subpatternHelperFillSlot=255;return false;}
  if(subpatternHelperFillSlot==subpatternSlot){++subpatternHelperFillSlot;return true;}
  if(!subpatternHelperFilling) {
    char path[36];
    auto exists=[](const char *p){return SD.exists(p);};
    if(!toern_pattern_slots::resolve(path,sizeof(path),file,subpatternHelperFillSlot,exists)) {
      subpatternRememberPages(subpatternHelperFillSlot,0);
      subpatternSavedPages[subpatternHelperFillSlot]=0;
      ++subpatternHelperFillSlot;return true;
    }
    subpatternHelperFillReader.begin(path,false,nullptr,maxX);
    subpatternHelperFillCandidate=0;subpatternHelperFilling=true;return true;
  }
  const auto result=subpatternHelperFillReader.tick(SD);
  if(result==SubpatternIoResult::Running)return true;
  if(result!=SubpatternIoResult::Valid&&++subpatternHelperFillCandidate<3) {
    char base[36],path[44];toern_pattern_slots::path(base,sizeof(base),file,subpatternHelperFillSlot);
    snprintf(path,sizeof(path),"%s.%s",base,subpatternHelperFillCandidate==1?"tmp":"bak");
    subpatternHelperFillReader.begin(path,subpatternHelperFillCandidate==1,nullptr,maxX);return true;
  }
  const uint16_t mask=result==SubpatternIoResult::Valid?subpatternHelperFillReader.pageMask():0;
  subpatternRememberPages(subpatternHelperFillSlot,mask);
  subpatternSavedPages[subpatternHelperFillSlot]=mask;
  if(mask)subpatternSavedLetters|=(uint8_t)(1u<<subpatternHelperFillSlot);
  subpatternHelperFilling=false;++subpatternHelperFillSlot;return true;
}
void subpatternFinishHelperFill() {
  for(unsigned i=0;i<200000&&subpatternHelperFillSlot<toern_pattern_slots::count;++i)subpatternServiceHelperFill();
}
void subpatternPersistHelper() {
  if(!subpatternsEnabled||!subpatternHelperReady)return;
  const unsigned file=loadedPatternFile();
  if(file<1||file>999||subpatternHelperWidth!=maxX)return;
  char folder[20],path[36],tmp[40];
  if(!SD.exists("patterns"))SD.mkdir("patterns");
  if(toern_pattern_slots::familyDir(folder,sizeof(folder),file)&&!SD.exists(folder))SD.mkdir(folder);
  if(!toern_pattern_slots::helperPath(path,sizeof(path),file))return;
  snprintf(tmp,sizeof(tmp),"%s.tmp",path);
  uint8_t raw[toern_pattern_slots::helperBytes]={ 'T','S','U','H',1,(uint8_t)maxX,subpatternHelperLetters };
  for(uint8_t slot=0;slot<toern_pattern_slots::count;++slot) {
    raw[7+slot*2]=(uint8_t)subpatternHelperPages[slot];
    raw[8+slot*2]=(uint8_t)(subpatternHelperPages[slot]>>8);
  }
  SD.remove(tmp);
  File output=SD.open(tmp,FILE_WRITE_BEGIN);
  if(!output||!output.truncate(0)||output.write(raw,sizeof(raw))!=sizeof(raw)){if(output)output.close();SD.remove(tmp);return;}
  output.close();
  SD.remove(path);
  if(!SD.rename(tmp,path)){SD.remove(tmp);return;}
  memcpy(subpatternSavedPages,subpatternHelperPages,sizeof(subpatternSavedPages));
  subpatternSavedLetters=subpatternHelperLetters;subpatternSavedWidth=subpatternHelperWidth;
  ++patternStorageRevision;
}
static void acknowledgeSubpatternSave() {
  const auto *bank = subpatternCache[subpatternWritingSlot];
  if (bank && noteBankEqual(*bank, subpatternWriteJob.snapshot()))
    subpatternDirtyMask &= ~(1u << subpatternWritingSlot);
  subpatternAvailable |= 1u << subpatternWritingSlot;
  subpatternEmptyMask &= ~(1u << subpatternWritingSlot);
  deletedSubpatternSlots &= ~(1u << subpatternWritingSlot);
  ++patternStorageRevision;
}

bool subpatternSettleBackgroundSave() {
  if(patternFamilyBusy())return false;
  for(unsigned i=0;i<40000&&subpatternWriteJob.busy();++i) {
    const auto result=subpatternWriteJob.tick(SD);
    if(result==SubpatternIoResult::Running)continue;
    if(result==SubpatternIoResult::Valid) acknowledgeSubpatternSave();
    subpatternWritingSlot=255;subpatternOldSavePending=false;subpatternSaveNew=false;
    return result==SubpatternIoResult::Valid;
  }
  if(subpatternWriteJob.busy())return false;
  subpatternOldSavePending=false;subpatternSaveNew=false;
  return true;
}
FLASHMEM void subpatternPlaceLoadedNotes(uint8_t slot, const NoteBank &loaded) {
  if (slot >= toern_pattern_slots::count) slot = 0;
  NoteBank *target = subpatternSlotBank(slot);
  toern_audio::StateGuard guard;
  noteBankCopy(*target, loaded);
  if (note.bank && note.bank != target) noteBankClear(*note.bank);
  note = target;
  subpatternSlot = slot;
}
void subpatternNotePagesLoaded() {
  subpatternCancelPreview();subpatternAvailable=0;subpatternEmptyMask=0;subpatternDirtyMask=0;
  memset(subpatternCache,0,sizeof(subpatternCache));subpatternResidentMask=0;
  if(subpatternSlot>=toern_pattern_slots::count)subpatternSlot=0;
  subpatternAdoptSlotBank();
  subpatternBindSlot(subpatternSlot);
  cancelLaunchpadSlotMasks();resetResidentPageMasks();
  subpatternSyncActiveMetadata();
  subpatternAvailable|=1u<<subpatternSlot;
  subpatternLoadHelper();
}

// USB song import uses the resident A–H banks and the normal cooperative writer.
// Called only after the complete RAM image has passed its framing/CRC checks.
const char *subpatternTransferError() {
  if(!subpatternsEnabled)return "ERR SUBP_OFF";
  if(loadedPatternFile()<1||loadedPatternFile()>999)return "ERR NO_FAMILY";
  if(patternFamilyBusy()||subpatternPageCopyBusy||fastRecordActive||isRecording||childLockEnabled||imageMode)return "ERR BUSY";
  return nullptr;
}
bool beginTransferredSubpattern(uint8_t slot) {
  if(slot>=toern_pattern_slots::count||subpatternTransferError()||isNowPlaying)return false;
  // Finish/abandon any writer before changing a bank that it might reference.
  if(!subpatternWriteJob.abandon(SD))return false;
  subpatternWritingSlot=255;subpatternOldSavePending=false;subpatternSaveNew=false;
  subpatternCancelPreview();subpatternReady=false;subpatternApplied=false;subpatternSelector=false;
  subpatternFile=loadedPatternFile();
  subpatternBindSlot(subpatternSlot);
  auto bank=subpatternSlotBank(slot);
  if(slot!=subpatternSlot)subpatternDirtyMask|=1u<<subpatternSlot;
  note=bank;subpatternBindSlot(slot);subpatternSlot=subpatternSelected=slot;
  return true;
}
void finishTransferredSubpattern() {
  updateLastPage();
  auto &meta=subpatternMetadata[subpatternSlot];meta=SubpatternMetadata{};
  memcpy(meta.mutes,pageMutes,sizeof(pageMutes));
  if(note.bank){
    for(uint16_t i=0;i<note.bank->count;++i){
      const StoredNote &item=note.bank->notes[i];
      subpatternAddMetadata(meta,(item.step-1)*maxY+(item.row-1),noteFromStored(item));
    }
  }
  subpatternDirtyMask|=1u<<subpatternSlot;
  subpatternEmptyMask&=~(1u<<subpatternSlot);deletedSubpatternSlots&=~(1u<<subpatternSlot);
  subpatternAvailable|=1u<<subpatternSlot;
  GLOB.page=GLOB.edit=GLOB.x=1;editpage=1;beat=beatForUI=1;
  loopCount=1;pendingPage=0;subpatternBoundary=false;
  for(int ch=0;ch<16;++ch)voiceLoopCount[ch]=1;
  ++patternStorageRevision;
}
bool subpatternBrowsePageMask(uint16_t *mask) {
  const uint8_t slot=subpatternSelector?subpatternSelected:subpatternViewSlot;
  if(!mask||!subpatternViewOn||slot>=toern_pattern_slots::count||!subpatternCache[slot])return false;
  *mask=subpatternOverviewMask(slot);return true;
}
bool subpatternPreviewVisible(){return subpatternViewOn&&subpatternCache[subpatternViewSlot];}
bool subpatternForeignGrid(){
  if(!subpatternSelector&&!subpatternSwitchArmed&&!subpatternReady)return false;
  const uint8_t slot=subpatternReady||subpatternSwitchArmed?subpatternPendingSlot:subpatternSelected;
  return slot<toern_pattern_slots::count&&slot!=subpatternSlot;
}
unsigned subpatternCursorPage() {
  unsigned page=0;
  if(subpatternPinnedEditPage(page))return page;
  return GLOB.edit>=1?GLOB.edit:1u;
}
bool subpatternPinnedEditPage(unsigned &page) {
  if(subpatternPreviewVisible()&&subpatternViewPage>=1){page=subpatternViewPage;return true;}
  if(subpatternApplied&&subpatternAppliedPage>=1){page=subpatternAppliedPage;return true;}
  if(subpatternFlowHoldPage){
    const unsigned play=maxX&&beatForUI?((beatForUI-1)/maxX+1):1u;
    if(play==subpatternFlowHoldPage)subpatternFlowHoldPage=0;
    else{page=subpatternFlowHoldPage;return true;}
  }
  if(subpatternForeignGrid()){
    page=subpatternReady?subpatternPendingPage:subpatternSelectedPage;
    if(page<1)page=GLOB.edit>=1?GLOB.edit:1u;
    return page>=1;
  }
  return false;
}
const NoteBank *subpatternViewedBank() {
  if(!subpatternPreviewVisible()||!subpatternCache[subpatternViewSlot])return nullptr;
  return subpatternCache[subpatternViewSlot];
}
unsigned subpatternViewedStep(unsigned ix) {
  return (subpatternViewPage-1)*maxX+ix;
}
Note subpatternViewedNote(unsigned ix,unsigned iy) {
  Note empty{};
  empty.velocity=defaultVelocity;empty.probability=100;empty.condition=1;empty.midiPitch=NOTE_MIDI_PITCH_NONE;
  if(!subpatternPreviewVisible()||ix<1||ix>maxX||iy<1||iy>maxY)return empty;
  const unsigned x=(subpatternViewPage-1)*maxX+ix;if(x>=maxlen||!subpatternCache[subpatternViewSlot])return empty;
  return noteBankCell(*subpatternCache[subpatternViewSlot],(uint16_t)x,(uint8_t)iy,noteDisplayFocus);
}
bool subpatternViewedShadowed(unsigned ix,unsigned iy) {
  if(!subpatternPreviewVisible()||!subpatternCache[subpatternViewSlot])return false;
  const unsigned x=(subpatternViewPage-1)*maxX+ix;
  const unsigned ch = noteBankCell(*subpatternCache[subpatternViewSlot],(uint16_t)x,(uint8_t)iy,noteDisplayFocus).channel;
  unsigned slots = 1;
  if (ch >= 1 && ch <= 8) {
    slots = sampleTrigModeSlider((int)ch) != 0 ? (unsigned)SAMPLE_POLY : 1u;
  }
  NoteGridView viewed = subpatternCache[subpatternViewSlot];
  return toern_grid_paint::canReplaceShadowed(viewed,x,iy,0,MAX_STEPS,maxY,slots);
}
bool subpatternShowingOtherSlot(){return isNowPlaying&&subpatternPreviewVisible()&&subpatternViewSlot!=subpatternSlot;}

FLASHMEM static void stageSelectedSubpattern() {
  if(subpatternReady)return;
  if(!subpatternsEnabled||fastRecordActive||isRecording||subpatternWriteJob.busy())return;
  if(!subpatternSelector&&!subpatternSwitchArmed)return;
  const uint8_t target=subpatternSwitchArmed?subpatternPendingSlot:subpatternSelected;
  if(target>=toern_pattern_slots::count)return;
  if(subpatternLoadingSlot!=target&&!subpatternGridReady)subpatternStartLoad(target);
  if(subpatternLoadPhase!=SubLoadIdle){serviceSubpatternLoad();return;}
  if(!subpatternGridReady||subpatternGridSlot!=target)return;
  if(subpatternViewDirty||!subpatternViewOn)subpatternShowVisible(target);
  if(!subpatternSwitchArmed)return;
  if(target==subpatternSlot){subpatternCancelPreview();return;}
  updateLastPage(); // Capture outgoing RAM occupancy before the ISR can switch banks.
  toern_audio::StateGuard guard;
  if(!subpatternSwitchArmed||!subpatternGridReady||subpatternGridSlot!=target||subpatternSlot==target)return;
  subpatternPendingSlot=target;subpatternPendingPage=subpatternSelectedPage;__DMB();subpatternReady=true;
  if(!isNowPlaying)subpatternCommitAtStepStart();
}
bool appPatternStorageReady(){
  return !subpatternPageCopyBusy&&!patternFamilyBusy()&&!subpatternWriteJob.busy()&&!subpatternWriteJob.incompleteTemporary()&&!subpatternSelector&&!subpatternSwitchArmed&&!subpatternReady;
}
FLASHMEM static void serviceSubpatterns() {
  if(appPerformanceActive())return;
  if(currentMode!=&loadSaveTrack&&subpatternContentReading){cancelSubpatternContentRead();return;}
  if(patternFamilyBusy()){servicePatternFamilyJob();return;}
  if(subpatternPageCopyBusy){serviceSubpatternPageCopy();return;}
  if(subpatternSelector&&currentMode!=&draw){subpatternSelector=false;subpatternCancelPreview();}
  if((!subpatternsEnabled||childLockEnabled||imageMode)&&(subpatternSelector||subpatternSwitchArmed||subpatternReady)) {
    subpatternReady=false;subpatternSelector=false;subpatternCancelPreview();
  }
  if(subpatternReady&&!isNowPlaying){toern_audio::StateGuard guard;subpatternCommitAtStepStart();}
  applyCommittedSubpatternUi();
  if(subpatternWriteJob.busy()) {
    if(isNowPlaying||fastRecordActive||isRecording||subpatternSelector||subpatternSwitchArmed){
      subpatternWriteJob.abandon(SD);subpatternWritingSlot=255;
      subpatternOldSavePending=false;subpatternSaveNew=false;return;
    }
    const auto result=subpatternWriteJob.tick(SD);
    if(result==SubpatternIoResult::Valid){acknowledgeSubpatternSave();
      subpatternWritingSlot=255;subpatternOldSavePending=false;subpatternSaveNew=false;}
    else if(result==SubpatternIoResult::Failed){subpatternRetryAt=millis()+1500;subpatternFailure();
      subpatternWritingSlot=255;subpatternOldSavePending=false;subpatternSaveNew=false;}
    return;
  }
  if(subpatternSelector||subpatternSwitchArmed||subpatternReady){
    stageSelectedSubpattern();
    serviceResidentPageMasks();
    // Only scan siblings after the selected bank's I/O tick has finished.
    if(subpatternLoadPhase==SubLoadIdle)serviceLaunchpadSlotMasks();
    return;
  }
  if(!isNowPlaying&&!fastRecordActive&&!isRecording&&subpatternWriteJob.incompleteTemporary()
      &&(int32_t)(millis()-subpatternRetryAt)>=0){
    if(!subpatternWriteJob.abandon(SD)){subpatternRetryAt=millis()+1500;subpatternFailure();}
    return;
  }
  if(!isNowPlaying&&!fastRecordActive&&!isRecording&&subpatternDirtyMask&&(int32_t)(millis()-subpatternRetryAt)>=0) {
    for(uint8_t slot=0;slot<toern_pattern_slots::count;++slot)if((subpatternDirtyMask&(1u<<slot))&&subpatternCache[slot]) {
      // Explicit deletion must not be undone by a deferred empty-grid save.
      if(deletedSubpatternSlots&(1u<<slot)) {
        bool blank=!subpatternRamHasNotes(subpatternCache[slot]);
        if(blank){subpatternDirtyMask&=~(1u<<slot);continue;}
      }
      if(!SD.exists("patterns"))SD.mkdir("patterns");
      char folder[20],path[36];
      if(toern_pattern_slots::familyDir(folder,sizeof(folder),subpatternFile)&&!SD.exists(folder))SD.mkdir(folder);
      toern_pattern_slots::path(path,sizeof(path),subpatternFile,slot);
      Device settings;subpatternCaptureSettings(settings,subpatternFile);
      if(slot!=subpatternSlot)memcpy(settings.pageMutes,subpatternMetadata[slot].mutes,sizeof(pageMutes));
      subpatternWriteJob.begin(path,subpatternCache[slot],settings,slot,0,FILE_WRITE_BEGIN);
      subpatternWritingSlot=slot;subpatternOldSavePending=true;return;
    }
  }
  serviceResidentPageMasks();
  if(subpatternHelperFillSlot<toern_pattern_slots::count&&subpatternServiceHelperFill())return;
  if(serviceLaunchpadSlotMasks())return;
  if(subpatternIndexBrowser!=patternBrowserRevision||subpatternIndexStorage!=patternStorageRevision
      ||subpatternIndexBusy||!subpatternIndexValid){serviceSubpatternIndex();return;}
  if(serviceSubpatternContentCounts())return;
  serviceSubpatternIndex();
}
FLASHMEM static void drawBrowserDeleteCross(int encoder) {
  int x1, center, x3;
  getIndicatorXPositions(encoder, x1, center, x3);
  ++x1; ++center; ++x3;
  light(x1, 3, UI_RED); light(x3, 3, UI_RED);
  light(center, 4, UI_RED);
  light(x1, 5, UI_RED); light(x3, 5, UI_RED);
}

FLASHMEM void openPatternConfirmation(unsigned target, bool deleting) {
  if (target < 1 || target > 999) return;
  patternConfirmReturnMode = currentMode;
  memcpy(patternConfirmReturnPos, currentMode->pos, sizeof(patternConfirmReturnPos));
  ++patternConfirmRevision;
  patternConfirmResource = 0;
  patternConfirmTarget = target;
  patternConfirmDelete = deleting;
  patternConfirmMode.pos[3] = 0; // NO is always the safe initial choice.
  const bool wasBypassed = bypassModeSwitchDebounce;
  bypassModeSwitchDebounce = true; switchMode(&patternConfirmMode);
  bypassModeSwitchDebounce = wasBypassed;
}

FLASHMEM void showPatternConfirmation() {
  FastLEDclear();
  const bool accept = patternConfirmMode.pos[3] == 1;
  const char *title = patternConfirmDelete ? "DEL?" : "SAVE?";
  if (maxX < 32 && !patternConfirmDelete) {
    // Compact S/E/? glyphs fit SAVE? starting at x=2 on a narrow panel.
    static const uint8_t glyphs[3][5] = {{3,2,3,1,3}, {3,2,3,2,3}, {3,1,1,0,1}};
    static const uint8_t starts[3] = {2,13,15};
    for (unsigned glyph = 0; glyph < 3; ++glyph)
      for (unsigned row = 0; row < 5; ++row)
        for (unsigned col = 0; col < 2; ++col)
          if (glyphs[glyph][row] & (2u >> col)) light(starts[glyph] + col, 15 - row, UI_RED);
    drawText("A", 5, 11, UI_RED); drawText("V", 9, 11, UI_RED);
  } else drawText(title, 2, 11, UI_RED);
  drawText(accept ? "YES" : "NO", 2, 5, accept ? UI_GREEN : UI_BLUE);
  drawIndicator('M', accept ? 'G' : 'X', 4, false, false);
  static int8_t lastChoice = -1;
  static uint32_t lastEntry = 0;
  const int8_t choice = accept ? 1 : 0;
  if (lastChoice != choice || lastEntry != patternConfirmRevision) {
    const uint32_t rgb = accept ? 0x00FF00 : 0x0000FF;
    Encoder[1].writeRGBCode(0x000000); Encoder[3].writeRGBCode(rgb);
    lastChoice = choice; lastEntry = patternConfirmRevision;
  }
  if (maxX >= 32 && patternConfirmResource != 1) drawNumber(patternConfirmTarget, UI_RED, 11);
  FastLEDshow();
}

FLASHMEM void finishPatternConfirmation(bool accept) {
  if (currentMode != &patternConfirmMode) return;
  for (int i = 0; i < NUM_ENCODERS; ++i) pressed[i] = false;
  if (!accept) showCanceledAnimation(false);
  else if (fastRecordActive || isRecording) showPatternResult(false);
  else {
    if (patternConfirmDelete && patternConfirmResource != 0) showPatternResult(deleteConfirmedBrowserResource());
    else if (patternConfirmDelete) deleteSelectedPatternFamily(patternConfirmTarget);
    else if (patternConfirmResource == 2) saveSamplePack(patternConfirmTarget);
    else saveSelectedPatternFamily(patternConfirmTarget, true);
  }
  extern bool kitSavePending();
  const bool returnToBrowser = patternConfirmDelete || !accept || (patternConfirmResource == 0 && !lastPatternSaveOk)
      || (patternConfirmResource == 2 && kitSavePending());
  if (returnToBrowser && patternConfirmReturnMode) {
    Mode *browser = patternConfirmReturnMode;
    const bool wasBypassed = bypassModeSwitchDebounce;
    bypassModeSwitchDebounce = true; switchMode(browser);
    bypassModeSwitchDebounce = wasBypassed;
    memcpy(browser->pos, patternConfirmReturnPos, sizeof(patternConfirmReturnPos));
    if (browser == &loadSaveTrack) {
      browser->pos[2] = 0; SMP_LOAD_SETTINGS = true;
    }
    if (browser == &set_Wav) restoreSampleBrowserSelection(browser->pos[3]);
    else for (int i = 0; i < NUM_ENCODERS; ++i) Encoder[i].writeCounter((int32_t)browser->pos[i]);
  } else if (currentMode != &draw) switchMode(&draw);
  for (int i = 0; i < NUM_ENCODERS; ++i) pressed[i] = false;
  preventPaintUnpaint = true;
}

// Explicit family Save As/delete use the same cooperative I/O budget as staging.
// Nothing is installed until every incoming letter has a validated temporary file.
enum PatternFamilyPhase {
  FamilyIdle,FamilyConfirmScan,FamilySource,FamilyTargetCheck,FamilyRecoverRead,FamilyRecoverExists,
  FamilyRecoverRemove,FamilyRecoverRename,FamilyStage,FamilyStageRam,
  FamilySourceValidate,FamilyCopyOpenIn,FamilyCopyOpenOut,FamilyCopyTruncate,FamilyCopyRead,FamilyCopyWrite,
  FamilyCopyCloseIn,FamilyCopyCloseOut,FamilyCopyValidate,FamilyInstall,
  FamilyBakCheck,FamilyBakRemove,FamilyMoveOld,FamilyMoveNew,
  FamilyCleanupCheck,FamilyCleanupRemove,FamilyRollbackRemove,FamilyRollbackRestore,
  FamilyDeleteCheck,FamilyDeleteRemove,FamilyDeleteClear
};
static PatternFamilyPhase patternFamilyPhase=FamilyIdle;
static unsigned patternFamilyTarget=0,patternFamilySource=0;
static uint8_t patternFamilySlot=0,patternFamilyPart=0,patternFamilySourceMask=0,patternFamilyOldMask=0;
static uint8_t patternFamilyStaged=0,patternFamilyMoved=0,patternFamilyInstalled=0,patternFamilyCandidate=0;
static bool patternFamilyOverwrite=false,patternFamilyFailed=false;
static uint8_t patternFamilyProgress=0;
static SubpatternReader patternFamilyReader;
alignas(SubpatternWriter) static DMAMEM uint8_t patternFamilyWriterStorage[sizeof(SubpatternWriter)];
static SubpatternWriter &patternFamilyWriter = *new (patternFamilyWriterStorage) SubpatternWriter();
static Device patternFamilySettings;
static bool patternFamilySaveVisual=false;
static bool patternSaveFromLooper=false;
static File patternFamilyIn,patternFamilyOut;
static uint8_t patternFamilyBuffer[512];
static size_t patternFamilyLeft=0,patternFamilyCount=0,patternFamilyWritten=0,patternFamilyCopyTotal=0;
static unsigned patternFamilyClearCell=0;

static bool patternFamilyBusy(){return patternFamilyPhase!=FamilyIdle;}
FLASHMEM static void patternFamilyPath(char *out,size_t size,unsigned file,uint8_t slot,uint8_t part=0) {
  char base[36];toern_pattern_slots::path(base,sizeof(base),file,slot);
  snprintf(out,size,part==0?"%s":part==1?"%s.tmp":"%s.bak",base);
}
FLASHMEM static void patternFamilyFinish(bool ok) {
  patternFamilyReader.cancel();patternFamilyWriter.cancel();
  if(patternFamilyIn)patternFamilyIn.close();if(patternFamilyOut)patternFamilyOut.close();
  patternFamilyPhase=FamilyIdle;patternFamilyBlank=nullptr;lastPatternSaveOk=ok;++patternStorageRevision;
  if(patternFamilySaveVisual&&storageTransferIs(false,true))storageTransferFinish(ok,false);
  patternFamilySaveVisual=false;patternSaveFromLooper=false;
  if(ok){subpatternErrorUntil=0;subpatternSuccessUntil=millis()+700;}else subpatternFailure();
  preventPaintUnpaint=false;
}
FLASHMEM static void patternFamilyAbort() {
  patternFamilyReader.cancel();if(patternFamilyIn)patternFamilyIn.close();if(patternFamilyOut)patternFamilyOut.close();
  patternFamilySlot=0;patternFamilyPart=0;patternFamilyPhase=FamilyRollbackRemove;
}
// A manual Save must not disappear merely because a background slot write is
// running. Keep its dirty RAM bank, abandon the temporary safely, then save all.
FLASHMEM static bool prepareManualPatternSave() {
  if(subpatternWriteJob.busy()||subpatternWriteJob.incompleteTemporary()) {
    if(!subpatternWriteJob.abandon(SD)){subpatternFailure();return false;}
    subpatternWritingSlot=255;subpatternOldSavePending=false;subpatternSaveNew=false;
  }
  return true;
}
FLASHMEM static void queuePatternFamilySave(unsigned target) {
  if(patternFamilyBusy()||!prepareManualPatternSave())return;
  if(savedSubpatternMask(target)){openPatternConfirmation(target,false);return;}
  patternFamilyTarget=target;patternFamilySlot=0;patternFamilyPart=0;
  patternFamilyPhase=FamilyConfirmScan;
}
FLASHMEM static bool patternFamilySaveBusy() {
  return patternFamilyBusy() || subpatternPageCopyBusy || subpatternSelector || subpatternSwitchArmed ||
         subpatternReady || fastRecordActive || isRecording;
}
FLASHMEM static void beginPatternFamilySave(unsigned target,bool overwrite) {
  lastPatternSaveOk=false;
  if(patternFamilySaveBusy()||target<1||target>999){subpatternFailure();return;}
  if(!prepareManualPatternSave())return;
  cancelSubpatternContentRead();cancelLaunchpadSlotMasks();
  patternFamilyTarget=target;patternFamilySource=loadedPatternFile();patternFamilyOverwrite=overwrite;
  subpatternCaptureSettings(patternFamilySettings,target);
  patternFamilySourceMask=1u<<subpatternSlot;patternFamilyOldMask=0;patternFamilyStaged=0;
  memset(patternFamilyPageMask,0,sizeof(patternFamilyPageMask));
  patternFamilyMoved=patternFamilyInstalled=0;patternFamilySlot=0;patternFamilyPart=0;patternFamilyFailed=false;
  // Explicit Save commits the whole family, including dirty inactive letters.
  subpatternCancelPreview();
  patternFamilyProgress=0;patternFamilySaveVisual=true;storageTransferBegin(false,true);
  if(!SD.exists("patterns"))SD.mkdir("patterns");
  {
    char folder[20];
    if(toern_pattern_slots::familyDir(folder,sizeof(folder),target)&&!SD.exists(folder))SD.mkdir(folder);
  }
  if(patternFamilySource<1) {
    for(uint8_t s=0;s<toern_pattern_slots::count;++s)
      if(subpatternCache[s])patternFamilySourceMask|=1u<<s;
    patternFamilyPhase=FamilyTargetCheck;
  }else patternFamilyPhase=FamilySource;
}
FLASHMEM static void beginPatternFamilyDelete(unsigned target) {
  if(patternFamilyBusy()||subpatternWriteJob.busy()||subpatternWriteJob.incompleteTemporary()||subpatternReady||target<1||target>999||fastRecordActive||isRecording){subpatternFailure();return;}
  cancelSubpatternContentRead();cancelLaunchpadSlotMasks();subpatternCancelPreview();patternFamilyTarget=target;patternFamilySlot=1;patternFamilyPart=1;patternFamilyFailed=false;
  char helper[36];if(toern_pattern_slots::helperPath(helper,sizeof(helper),target))SD.remove(helper);
  patternFamilySaveVisual=false;
  patternFamilyPhase=FamilyDeleteCheck;
}
FLASHMEM static void servicePatternFamilyJob() {
  if(!patternFamilyBusy()||fastRecordActive||isRecording)return;
  if(patternFamilySaveVisual&&storageTransferIs(false,true)) {
    const unsigned slots=toern_pattern_slots::count;
    const unsigned slot=std::min(slots,(unsigned)patternFamilySlot);
    unsigned percent=0;
    if(patternFamilyPhase>=FamilyCleanupCheck&&patternFamilyPhase<=FamilyCleanupRemove)
      percent=90u+slot*9u/slots;
    else if(patternFamilyPhase>=FamilyInstall&&patternFamilyPhase<=FamilyMoveNew)
      percent=80u+slot*10u/slots;
    else if(patternFamilyPhase>=FamilyStage&&patternFamilyPhase<=FamilyCopyValidate) {
      unsigned fraction=0;
      if(patternFamilyPhase==FamilyStageRam)fraction=patternFamilyWriter.progress();
      else if(patternFamilyPhase>=FamilyCopyRead&&patternFamilyPhase<=FamilyCopyValidate&&patternFamilyCopyTotal)
        fraction=(unsigned)((uint64_t)(patternFamilyCopyTotal-patternFamilyLeft)*100u/patternFamilyCopyTotal);
      percent=10u+(slot*7000u+fraction*70u)/(slots*100u);
    }
    patternFamilyProgress=std::max((unsigned)patternFamilyProgress,std::min(percent,99u));
    storageTransferProgress(patternFamilyProgress);
  }
  char path[40],other[40];
  const auto result=SubpatternIoResult::Running;
  (void)result;
  switch(patternFamilyPhase) {
    case FamilyConfirmScan:
      if(currentMode!=&loadSaveTrack){patternFamilyFinish(false);return;}
      patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot,patternFamilyPart);
      if(SD.exists(path)){const unsigned target=patternFamilyTarget;patternFamilyPhase=FamilyIdle;openPatternConfirmation(target,false);return;}
      if(++patternFamilyPart==3){patternFamilyPart=0;if(++patternFamilySlot==toern_pattern_slots::count){const unsigned target=patternFamilyTarget;patternFamilyPhase=FamilyIdle;beginPatternFamilySave(target,false);}}return;
    case FamilySource:
      if(patternFamilySlot!=subpatternSlot && (deletedSubpatternSlots&(1u<<patternFamilySlot)) &&
          (!subpatternCache[patternFamilySlot]||!subpatternRamHasNotes(subpatternCache[patternFamilySlot]))) {
        // Saving another letter must not resurrect an explicitly deleted blank.
        patternFamilyPart=0;++patternFamilySlot;
      }else if(subpatternCache[patternFamilySlot]){patternFamilySourceMask|=1u<<patternFamilySlot;patternFamilyPart=0;++patternFamilySlot;}
      else {
        patternFamilyPath(path,sizeof(path),patternFamilySource,patternFamilySlot,patternFamilyPart);
        if(SD.exists(path)){patternFamilySourceMask|=1u<<patternFamilySlot;patternFamilyPart=0;++patternFamilySlot;}
        else if(++patternFamilyPart==3){patternFamilyPart=0;++patternFamilySlot;}
      }
      if(patternFamilySlot==toern_pattern_slots::count){patternFamilySlot=0;patternFamilyPart=0;patternFamilyPhase=FamilyTargetCheck;}return;
    case FamilyTargetCheck:
      patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot,patternFamilyPart);
      if(SD.exists(path)) {
        if(!patternFamilyOverwrite){patternFamilyFinish(false);return;}
        patternFamilyCandidate=0;patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot);
        patternFamilyReader.begin(path,false);patternFamilyPhase=FamilyRecoverRead;return;
      }
      if(++patternFamilyPart==3){patternFamilyPart=0;if(++patternFamilySlot==toern_pattern_slots::count){patternFamilySlot=0;patternFamilyPhase=FamilyStage;}}
      return;
    case FamilyRecoverRead: {
      const auto r=patternFamilyReader.tick(SD);if(r==SubpatternIoResult::Running)return;
      if(r==SubpatternIoResult::Valid){
        if(patternFamilyCandidate==0){patternFamilyOldMask|=1u<<patternFamilySlot;
          patternFamilyPart=0;if(++patternFamilySlot==toern_pattern_slots::count){patternFamilySlot=0;patternFamilyPhase=FamilyStage;}else patternFamilyPhase=FamilyTargetCheck;
        }else patternFamilyPhase=FamilyRecoverExists;
        return;
      }
      if(++patternFamilyCandidate==3){patternFamilyFinish(false);return;}
      patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot,patternFamilyCandidate);
      patternFamilyReader.begin(path,patternFamilyCandidate==1);return;
    }
    case FamilyRecoverExists:
      patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot);
      patternFamilyPhase=SD.exists(path)?FamilyRecoverRemove:FamilyRecoverRename;return;
    case FamilyRecoverRemove:
      patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot);
      if(!SD.remove(path)){patternFamilyFinish(false);return;}patternFamilyPhase=FamilyRecoverRename;return;
    case FamilyRecoverRename:
      patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot,patternFamilyCandidate);
      patternFamilyPath(other,sizeof(other),patternFamilyTarget,patternFamilySlot);
      if(!SD.rename(path,other)){patternFamilyFinish(false);return;}
      patternFamilyOldMask|=1u<<patternFamilySlot;patternFamilyPart=0;
      if(++patternFamilySlot==toern_pattern_slots::count){patternFamilySlot=0;patternFamilyPhase=FamilyStage;}else patternFamilyPhase=FamilyTargetCheck;return;
    case FamilyStage: {
      if(patternFamilySlot==toern_pattern_slots::count){patternFamilySlot=0;patternFamilyPhase=FamilyInstall;return;}
      if(!(patternFamilySourceMask&(1u<<patternFamilySlot))){++patternFamilySlot;return;}
      patternFamilyStaged|=1u<<patternFamilySlot;
      const NoteBank *ramGrid=patternFamilySlot==subpatternSlot?note.bank:subpatternCache[patternFamilySlot];
      if(ramGrid) {
        patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot);
        memcpy(patternFamilySettings.pageMutes,patternFamilySlot==subpatternSlot?pageMutes:subpatternMetadata[patternFamilySlot].mutes,sizeof(pageMutes));
        patternFamilyWriter.begin(path,ramGrid,patternFamilySettings,patternFamilySlot,0,FILE_WRITE_BEGIN,true);
        patternFamilyPhase=FamilyStageRam;
      }else {
        patternFamilyPath(path,sizeof(path),patternFamilySource,patternFamilySlot);
        patternFamilyCandidate=0;patternFamilyReader.begin(path,false);patternFamilyPhase=FamilySourceValidate;
      }return;
    }
    case FamilyStageRam: {
      const auto r=patternFamilyWriter.tick(SD);if(r==SubpatternIoResult::Running)return;
      if(r!=SubpatternIoResult::Valid){patternFamilyAbort();return;}
      patternFamilyPageMask[patternFamilySlot]=subpatternBankPageMask(&patternFamilyWriter.snapshot());
      ++patternFamilySlot;patternFamilyPhase=FamilyStage;return;
    }
    case FamilySourceValidate: {
      const auto r=patternFamilyReader.tick(SD);if(r==SubpatternIoResult::Running)return;
      if(r!=SubpatternIoResult::Valid){
        if(++patternFamilyCandidate==3){patternFamilyAbort();return;}
        patternFamilyPath(path,sizeof(path),patternFamilySource,patternFamilySlot,patternFamilyCandidate);
        patternFamilyReader.begin(path,patternFamilyCandidate==1);return;
      }
      patternFamilyPhase=FamilyCopyOpenIn;return;
    }
    case FamilyCopyOpenIn:
      patternFamilyPath(path,sizeof(path),patternFamilySource,patternFamilySlot,patternFamilyCandidate);patternFamilyIn=SD.open(path);
      if(!patternFamilyIn){patternFamilyAbort();return;}patternFamilyCopyTotal=patternFamilyLeft=patternFamilyIn.size();patternFamilyPhase=FamilyCopyOpenOut;return;
    case FamilyCopyOpenOut:
      patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot,1);patternFamilyOut=SD.open(path,FILE_WRITE_BEGIN);
      if(!patternFamilyOut){patternFamilyAbort();return;}patternFamilyPhase=FamilyCopyTruncate;return;
    case FamilyCopyTruncate:
      if(!patternFamilyOut.truncate(0)){patternFamilyAbort();return;}patternFamilyPhase=FamilyCopyRead;return;
    case FamilyCopyRead:
      if(!patternFamilyLeft){patternFamilyPhase=FamilyCopyCloseIn;return;}
      patternFamilyCount=std::min(patternFamilyLeft,sizeof(patternFamilyBuffer));patternFamilyWritten=0;
      if((size_t)patternFamilyIn.read(patternFamilyBuffer,patternFamilyCount)!=patternFamilyCount){patternFamilyAbort();return;}
      patternFamilyPhase=FamilyCopyWrite;return;
    case FamilyCopyWrite: {
      const size_t n=patternFamilyOut.write(patternFamilyBuffer+patternFamilyWritten,patternFamilyCount-patternFamilyWritten);
      if(!n||n>patternFamilyCount-patternFamilyWritten){patternFamilyAbort();return;}patternFamilyWritten+=n;
      if(patternFamilyWritten==patternFamilyCount){patternFamilyLeft-=patternFamilyCount;patternFamilyPhase=FamilyCopyRead;}return;
    }
    case FamilyCopyCloseIn:patternFamilyIn.close();patternFamilyPhase=FamilyCopyCloseOut;return;
    case FamilyCopyCloseOut:
      patternFamilyOut.close();patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot,1);
      patternFamilyReader.begin(path,false);patternFamilyPhase=FamilyCopyValidate;return;
    case FamilyCopyValidate: {
      const auto r=patternFamilyReader.tick(SD);if(r==SubpatternIoResult::Running)return;
      if(r!=SubpatternIoResult::Valid){patternFamilyAbort();return;}
      patternFamilyPageMask[patternFamilySlot]=patternFamilyReader.pageMask();
      ++patternFamilySlot;patternFamilyPhase=FamilyStage;return;
    }
    case FamilyInstall:
      if(patternFamilySlot==toern_pattern_slots::count){patternFamilySlot=0;patternFamilyPart=0;patternFamilyPhase=FamilyCleanupCheck;return;}
      if(patternFamilyOldMask&(1u<<patternFamilySlot)){patternFamilyPhase=FamilyBakCheck;return;}
      if(patternFamilySourceMask&(1u<<patternFamilySlot)){patternFamilyPhase=FamilyMoveNew;return;}
      ++patternFamilySlot;return;
    case FamilyBakCheck:
      patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot,2);
      patternFamilyPhase=SD.exists(path)?FamilyBakRemove:FamilyMoveOld;return;
    case FamilyBakRemove:
      patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot,2);
      if(!SD.remove(path)){patternFamilyAbort();return;}patternFamilyPhase=FamilyMoveOld;return;
    case FamilyMoveOld:
      patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot);
      patternFamilyPath(other,sizeof(other),patternFamilyTarget,patternFamilySlot,2);
      if(!SD.rename(path,other)){patternFamilyAbort();return;}patternFamilyMoved|=1u<<patternFamilySlot;
      if(patternFamilySourceMask&(1u<<patternFamilySlot))patternFamilyPhase=FamilyMoveNew;
      else{++patternFamilySlot;patternFamilyPhase=FamilyInstall;}return;
    case FamilyMoveNew:
      patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot,1);
      patternFamilyPath(other,sizeof(other),patternFamilyTarget,patternFamilySlot);
      if(!SD.rename(path,other)){patternFamilyAbort();return;}
      patternFamilyInstalled|=1u<<patternFamilySlot;++patternFamilySlot;patternFamilyPhase=FamilyInstall;return;
    case FamilyCleanupCheck:
      if(patternFamilySlot==toern_pattern_slots::count){
        subpatternFile=SMP.file=patternFamilyTarget;
        if(subpatternSlot>=toern_pattern_slots::count)subpatternSlot=0;
        subpatternAdoptSlotBank();
        subpatternBindSlot(subpatternSlot);
        subpatternDirtyMask=0;deletedSubpatternSlots=0;subpatternEmptyMask=0;subpatternAvailable=patternFamilySourceMask;
        // Occupancy was captured while each letter was staged. Do not rescan sibling files here.
        subpatternInstallLivePages(patternFamilyPageMask);
        subpatternPersistHelper();
        if(!patternSaveFromLooper && currentMode!=&draw)switchMode(&draw);patternFamilyFinish(true);return;
      }
      if(patternFamilySourceMask&(1u<<patternFamilySlot)){++patternFamilySlot;patternFamilyPart=0;return;}
      patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot,patternFamilyPart);
      if(SD.exists(path)){patternFamilyPhase=FamilyCleanupRemove;return;}
      if(++patternFamilyPart==3){patternFamilyPart=0;++patternFamilySlot;}return;
    case FamilyCleanupRemove:
      patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot,patternFamilyPart);
      if(!SD.remove(path)){patternFamilyFinish(false);return;}
      if(++patternFamilyPart==3){patternFamilyPart=0;++patternFamilySlot;}patternFamilyPhase=FamilyCleanupCheck;return;
    case FamilyRollbackRemove:
      if(patternFamilySlot==toern_pattern_slots::count){patternFamilyFinish(false);return;}
      if(patternFamilyPart==0&&(patternFamilyInstalled&(1u<<patternFamilySlot))){patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot);SD.remove(path);patternFamilyPart=1;return;}
      if(patternFamilyPart<2&&(patternFamilyStaged&(1u<<patternFamilySlot))){patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot,1);SD.remove(path);patternFamilyPart=2;return;}
      patternFamilyPhase=FamilyRollbackRestore;return;
    case FamilyRollbackRestore:
      if(patternFamilyMoved&(1u<<patternFamilySlot)){
        patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot,2);
        patternFamilyPath(other,sizeof(other),patternFamilyTarget,patternFamilySlot);SD.rename(path,other);
      }
      ++patternFamilySlot;patternFamilyPart=0;patternFamilyPhase=FamilyRollbackRemove;return;
    case FamilyDeleteCheck: {
      if(patternFamilySlot==toern_pattern_slots::count&&patternFamilyFailed){patternFamilyFinish(false);return;}
      if(patternFamilySlot==toern_pattern_slots::count+1){
        if(patternFamilyFailed){patternFamilyFinish(false);return;}
        if(patternFamilyTarget!=loadedPatternFile()){patternFamilyFinish(!patternFamilyFailed);return;}
        patternFamilyBlank=&noteBanks[8];
        patternFamilyClearCell=0;patternFamilyPhase=FamilyDeleteClear;return;
      }
      const uint8_t slot=patternFamilySlot%toern_pattern_slots::count;
      patternFamilyPath(path,sizeof(path),patternFamilyTarget,slot,patternFamilyPart%3);
      if(SD.exists(path)){patternFamilyPhase=FamilyDeleteRemove;return;}
      if(++patternFamilyPart==4){patternFamilyPart=1;++patternFamilySlot;}return;
    }
    case FamilyDeleteRemove:
      patternFamilyPath(path,sizeof(path),patternFamilyTarget,patternFamilySlot%toern_pattern_slots::count,patternFamilyPart%3);
      if(!SD.remove(path))patternFamilyFailed=true;
      if(++patternFamilyPart==4){patternFamilyPart=1;++patternFamilySlot;}patternFamilyPhase=FamilyDeleteCheck;return;
    case FamilyDeleteClear: {
      if(patternFamilyBlank)noteBankClear(*patternFamilyBlank);
      patternFamilyClearCell=1;
      if(patternFamilyClearCell) {
        {toern_audio::StateGuard guard;note=patternFamilyBlank;}
        updateLastPage();subpatternNotePagesLoaded();deletedSubpatternSlots=(1u<<toern_pattern_slots::count)-1u;patternFamilyFinish(!patternFamilyFailed);
      }return;
    }
    default:return;
  }
}

static SubpatternReader lpMaskReader;
static bool lpMaskReading = false;

static void cancelLaunchpadSlotMasks() {
  lpMaskReader.cancel();
  lpMaskReading = false;
  lpMaskKnown = 0;
  lpMaskFile = 0;
  lpMaskRev = ~0u;
  memset(lpMaskPages, 0, sizeof(lpMaskPages));
}

static bool serviceLaunchpadSlotMasks() {
  extern bool appControllerKeysViewActive();
  extern void appControllerStateChanged();
  const bool deviceOverview=currentMode==&draw&&(subpatternSelector||subpatternSwitchArmed||subpatternReady);
  if ((!appControllerKeysViewActive()&&!deviceOverview) || !subpatternsEnabled || fastRecordActive || isRecording) {
    if (lpMaskReading) { lpMaskReader.cancel(); lpMaskReading = false; }
    return false;
  }
  const unsigned file = loadedPatternFile();
  if (file < 1 || file > 999 || maxX < 1) {
    if (lpMaskReading) { lpMaskReader.cancel(); lpMaskReading = false; }
    return false;
  }
  if (file != lpMaskFile || patternStorageRevision != lpMaskRev || maxX != lpMaskWidth) {
    lpMaskReader.cancel();
    lpMaskReading = false;
    lpMaskFile = file;
    lpMaskRev = patternStorageRevision;
    lpMaskWidth = maxX;
    lpMaskKnown = 0;
    memset(lpMaskPages, 0, sizeof(lpMaskPages));
  }
  if (lpMaskReading) {
    const auto r = lpMaskReader.tick(SD);
    if (r == SubpatternIoResult::Running) return true;
    if (r == SubpatternIoResult::Valid) {
      const uint16_t mask = lpMaskReader.pageMask();
      if (lpMaskPages[lpMaskScanSlot] != mask) {
        lpMaskPages[lpMaskScanSlot] = mask;
        appControllerStateChanged();
      }
      lpMaskKnown |= (uint8_t)(1u << lpMaskScanSlot);
      lpMaskReading = false;
      return true;
    }
    if (++lpMaskCandidate < 3) {
      char base[36], path[44];
      toern_pattern_slots::path(base, sizeof(base), lpMaskFile, lpMaskScanSlot);
      snprintf(path, sizeof(path), "%s.%s", base, lpMaskCandidate == 1 ? "tmp" : "bak");
      lpMaskReader.begin(path, lpMaskCandidate == 1, nullptr, lpMaskWidth);
      return true;
    }
    lpMaskPages[lpMaskScanSlot] = 0;
    lpMaskKnown |= (uint8_t)(1u << lpMaskScanSlot);
    lpMaskReading = false;
    return true;
  }
  for (uint8_t slot = 0; slot < toern_pattern_slots::count; ++slot) {
    const uint8_t bit = (uint8_t)(1u << slot);
    if (lpMaskKnown & bit) continue;
    if (subpatternHelperReady && subpatternHelperWidth == maxX && file == loadedPatternFile()) {
      lpMaskPages[slot] = subpatternHelperPages[slot];
      lpMaskKnown |= bit;
      continue;
    }
    if (slot == subpatternSlot || (subpatternResidentMask & bit)) {
      if (residentPageMaskWidth == maxX && (residentPageMaskKnown & bit)) {
        lpMaskPages[slot] = residentPageMasks[slot];
        lpMaskKnown |= bit;
      }
      continue;
    }
    char path[36];
    auto exists = [](const char *p) { return SD.exists(p); };
    if (!toern_pattern_slots::resolve(path, sizeof(path), file, slot, exists)) {
      lpMaskPages[slot] = 0;
      lpMaskKnown |= bit;
      return true;
    }
    lpMaskScanSlot = slot;
    lpMaskCandidate = 0;
    lpMaskReader.begin(path, false, nullptr, lpMaskWidth);
    lpMaskReading = true;
    return true;
  }
  return false;
}

FLASHMEM static bool subpatternCellHasNotes(uint8_t slot, unsigned page) {
  if (slot >= toern_pattern_slots::count || page < 1 || page > maxPages) return false;
  return (subpatternOverviewMask(slot) & (uint16_t)(1u << (page - 1))) != 0;
}

uint8_t appControllerCurrentSubpatternSlot() { return subpatternSlot; }

uint8_t appControllerCurrentFileLetterMask() {
  const unsigned file = loadedPatternFile();
  if (file < 1) return 1u;  // show main row even with no file
  uint8_t mask = savedSubpatternMask(file);
  mask |= subpatternContentMask(file);
  mask |= (uint8_t)subpatternAvailable;
  if (file == lpMaskFile && lpMaskRev == patternStorageRevision && lpMaskWidth == maxX) {
    for (uint8_t s = 0; s < toern_pattern_slots::count; ++s) {
      if ((lpMaskKnown & (1u << s)) && lpMaskPages[s]) mask |= (uint8_t)(1u << s);
    }
  }
  mask |= (uint8_t)(1u << subpatternSlot);
  mask |= 1u;  // main letter A always
  return mask;
}

uint16_t appControllerSubpatternPageMask(uint8_t slot) {
  return subpatternOverviewMask(slot);
}

bool appControllerCuedKeysCell(uint8_t &slot, unsigned &page) {
  extern unsigned appControllerPlayheadPage();
  if (!isNowPlaying) return false;
  const unsigned maxPg = std::min((unsigned)std::max(effectivePageCount(), 1), (unsigned)maxPages);
  if (subpatternSwitchArmed || subpatternReady) {
    const uint8_t targetSlot = subpatternPendingSlot;
    if (targetSlot < toern_pattern_slots::count && targetSlot != subpatternSlot) {
      unsigned targetPage = subpatternReady ? subpatternPendingPage : subpatternSelectedPage;
      if (targetPage < 1 || targetPage > maxPg) {
        targetPage = std::max(GLOB.edit, 1u);
        if (targetPage > maxPg) targetPage = 1;
        if (subpatternCache[targetSlot] && !subpatternMetadata[targetSlot].has[targetPage]) {
          targetPage = 1;
          for (unsigned p = 1; p <= maxPg; ++p) {
            if (subpatternMetadata[targetSlot].has[p]) { targetPage = p; break; }
          }
        }
      }
      slot = targetSlot;
      page = targetPage;
      return true;
    }
  }
  const unsigned playPage = appControllerPlayheadPage();
  if (pendingPage >= 1 && pendingPage <= maxPg && pendingPage != playPage) {
    slot = subpatternSlot;
    page = pendingPage;
    return true;
  }
  return false;
}

void appControllerSelectKeysCell(uint8_t slot, unsigned page) {
  if (slot >= toern_pattern_slots::count) return;
  if (childLockEnabled || imageMode || fastRecordActive || isRecording) return;
  const unsigned maxPg = std::min((unsigned)std::max(effectivePageCount(), 1), (unsigned)maxPages);
  const unsigned clampedPage = page >= 1 ? std::min(page, maxPg) : 0u;

  if(patternFamilyBusy()||subpatternPageCopyBusy)return;
  bool sameSlot,hadPageCue;
  {
    // Classify against the bank that is actually active AFTER excluding PIT.
    // Otherwise an old cue may commit between comparison and cancellation.
    toern_audio::StateGuard guard;
    subpatternReady=false;subpatternSwitchArmed=false;
    hadPageCue=pendingPage!=0;pendingPage=0;
    sameSlot=slot==subpatternSlot;
  }
  applyCommittedSubpatternUi();
  subpatternSelector=false;
  subpatternCancelPreview(); // File cleanup stays outside the IRQ guard.
  if(sameSlot){
    subpatternSelected=slot;
    if(clampedPage>=1)appControllerSetEditPage(clampedPage);
    return;
  }
  // Different letter: prepare the exact requested pair, then commit at boundary.
  if(!subpatternsEnabled||loadedPatternFile()<1)return;
  if(!subpatternFile)subpatternFile=loadedPatternFile();
  if(!(subpatternResidentMask&(1u<<subpatternSlot))){
    subpatternSyncActiveMetadata();
    subpatternAvailable|=1u<<subpatternSlot;
  }
  if (isNowPlaying && hadPageCue) {
    // Clear any stale same-slot NEXT page cue so the old slot stays on its current page until switch.
    pendingPage = 0;
    if (GLOB.page >= 1 && GLOB.page <= maxPg) {
      GLOB.edit = GLOB.page;
      editpage = (int)GLOB.page;
    }
  }
  subpatternFile = loadedPatternFile();
  subpatternSelected = slot;
  subpatternPendingSlot = slot;
  subpatternSelectedPage = clampedPage;
  subpatternStartLoad(slot);
  subpatternSwitchArmed = true;
  // Clear, SD read, metadata and the stopped commit all finish in serviceSubpatterns().
}

// Bank addresses are permanent A–H identities. Stage work outside the IRQ
// guard, then publish to that same address. A fill ISR can edit a condition
// during staging, so reject a stale snapshot before changing the destination.
FLASHMEM static bool replacePatternPage(NoteBank &bank, unsigned first, unsigned width,
                                       const StoredNote *source, unsigned count, unsigned sourceFirst,
                                       uint8_t fromVoice, uint8_t toVoice, uint8_t slot, const bool *mutes) {
  static DMAMEM NoteBank before, after;
  const bool active = &bank == note.bank;
  if (slot >= toern_pattern_slots::count || &bank != subpatternSlotBank(slot) || (!mutes && !active)) return false;
  {
    toern_audio::StateGuard guard;
    noteBankCopy(before, bank);
  }
  if (!noteBankStagePage(after, before, first, width, source, count, sourceFirst, fromVoice, toVoice)) {
    noteFullNotice();
    return false;
  }

  SubpatternMetadata meta{};
  for (unsigned i = 0; i < after.count; ++i) {
    const StoredNote &item = after.notes[i];
    subpatternAddMetadata(meta, (item.step - 1) * maxY + item.row - 1, noteFromStored(item));
  }
  if (!voiceMode && loopLength > 0) meta.last = std::min(loopLength, effectivePageCount());
  if (active && voiceMode && loopLength > 0 && (GLOB.singleMode || currentMode == &singleMode)) {
    const unsigned ch = GLOB.currentChannel;
    if (ch >= 1 && ch <= 15) {
      meta.length[ch] = std::min({loopLength, effectivePageCount(), 8});
      meta.longest = std::max(meta.longest, meta.length[ch]);
    }
  }
  {
    toern_audio::StateGuard guard;
    if (active != (&bank == note.bank) || !noteBankEqual(before, bank)) return false;
    memcpy(meta.mutes, active ? pageMutes : subpatternMetadata[slot].mutes, sizeof(meta.mutes));
    if (mutes) memcpy(meta.mutes[(first-1)/width], mutes, sizeof(meta.mutes[0]));
    noteBankCopy(bank, after);
    subpatternMetadata[slot] = meta;
    if (active) {
      memcpy(hasNotes, meta.has, sizeof(meta.has));
      memcpy(voicePageLen, meta.length, sizeof(meta.length));
      memcpy(voicePageMask, meta.pages, sizeof(meta.pages));
      memcpy(voiceRowMask, meta.rows, sizeof(meta.rows));
      if (mutes) memcpy(pageMutes[(first-1)/width], mutes, sizeof(meta.mutes[0]));
      lastPage = meta.last;
      voiceModePages = meta.longest;
    }
  }
  subpatternBindSlot(slot);
  publishResidentPageMask(slot, meta.mask);
  appControllerStateChanged();
  return true;
}

// COPY snapshots one active page now; cold destinations load cooperatively.
// This job never publishes subpatternReady and never activates its destination.
FLASHMEM static void serviceSubpatternPageCopy() {
  if(!subpatternPageCopyBusy||fastRecordActive||isRecording)return;
  if(maxX!=subpatternPageCopyWidth||loadedPatternFile()!=subpatternPageCopyFile){
    subpatternPageCopyBusy=false;subpatternCancelPreview();subpatternFailure();return;
  }
  if(subpatternLoadPhase!=SubLoadIdle)serviceSubpatternLoad();
  if(subpatternLoadPhase!=SubLoadIdle)return;
  const uint8_t target=subpatternPageCopySlot;
  if(!subpatternGridReady||subpatternGridSlot!=target||!subpatternCache[target]){
    subpatternPageCopyBusy=false;subpatternFailure();return;
  }
  auto dest=subpatternCache[target];
  const unsigned first=(subpatternPageCopyPage-1)*maxX+1;
  const unsigned sourceFirst=(subpatternPageCopySourcePage-1)*maxX+1;
  if (!replacePatternPage(*dest, first, maxX, subpatternPageCopyNotes.notes, subpatternPageCopyNotes.count,
                          sourceFirst, 0, 0, target, subpatternPageCopyMutes)) {
    subpatternPageCopyBusy=false;subpatternCancelPreview();subpatternFailure();return;
  }
  subpatternDirtyMask|=1u<<target;subpatternAvailable|=1u<<target;
  subpatternEmptyMask&=~(1u<<target);deletedSubpatternSlots&=~(1u<<target);
  subpatternPageCopyBusy=false;subpatternCancelPreview();
  ++patternStorageRevision;appControllerStateChanged();
  appControllerPageCopied(subpatternPageCopySourceSlot,subpatternPageCopySourcePage,target,subpatternPageCopyPage);
}

bool appControllerCopyKeysCell(uint8_t target,unsigned page) {
  if(target>=toern_pattern_slots::count||page<1||page>(unsigned)effectivePageCount()||maxX<1||maxX>32)return false;
  if(!subpatternsEnabled||childLockEnabled||imageMode||fastRecordActive||isRecording||appPerformanceActive()||patternFamilyBusy()||subpatternPageCopyBusy||loadedPatternFile()<1)return false;
  bool samePage;
  {
    // Freeze the source at the pad press, before any file/encoder cleanup.
    toern_audio::StateGuard guard;
    subpatternReady=false;subpatternSwitchArmed=false;pendingPage=0;
    unsigned sourcePage=isNowPlaying?appControllerPlayheadPage():(subpatternApplied?subpatternAppliedPage:std::max(GLOB.edit,1u));
    sourcePage=std::min(std::max(sourcePage,1u),(unsigned)effectivePageCount());
    subpatternPageCopySourceSlot=subpatternSlot;subpatternPageCopySourcePage=sourcePage;
    samePage=target==subpatternSlot&&page==sourcePage;
    if(!samePage){
      memcpy(subpatternPageCopyMutes,pageMutes[sourcePage-1],sizeof(subpatternPageCopyMutes));
      const unsigned first=(sourcePage-1)*maxX+1;
      noteBankClear(subpatternPageCopyNotes);
      if (note.bank) {
        const int start = noteBankLowerBound(*note.bank, first);
        const int end = noteBankLowerBound(*note.bank, first + maxX);
        subpatternPageCopyNotes.count = end - start;
        memcpy(subpatternPageCopyNotes.notes, note.bank->notes + start, (end - start) * sizeof(StoredNote));
      }
    }
  }
  applyCommittedSubpatternUi();
  subpatternSelector=false;subpatternCancelPreview();
  if(samePage){appControllerPageCopied(subpatternPageCopySourceSlot,subpatternPageCopySourcePage,target,page);return true;}
  if(!prepareManualPatternSave())return false;
  cancelSubpatternContentRead();cancelLaunchpadSlotMasks();
  if(!subpatternFile)subpatternFile=loadedPatternFile();
  if(!(subpatternResidentMask&(1u<<subpatternSlot)))subpatternSyncActiveMetadata();
  subpatternPageCopySlot=target;subpatternPageCopyPage=page;
  subpatternPageCopyWidth=maxX;subpatternPageCopyFile=loadedPatternFile();

  subpatternPageCopyBusy=true;subpatternStartLoad(target);
  return true;
}

#if TOERN_APP_LOOPER
// Export the active DRAW grid to the matching pattern slot. Leave the live
// pattern number, transport and the destination's other banks alone.
FLASHMEM int looperSavePattern(unsigned slot, bool start) {
  alignas(SubpatternWriter) static DMAMEM uint8_t storage[sizeof(SubpatternWriter)];
  static SubpatternWriter &writer = *new (storage) SubpatternWriter();
  if (start) {
    if (patternFamilySaveBusy() || subpatternWriteJob.busy()) return 0;
    char folder[20], path[36];
    if (!toern_pattern_slots::familyDir(folder, sizeof(folder), slot)) return -1;
    if ((!SD.exists("patterns") && !SD.mkdir("patterns")) ||
        (!SD.exists(folder) && !SD.mkdir(folder))) return -1;
    toern_pattern_slots::path(path, sizeof(path), slot, 0);
    Device settings;
    subpatternCaptureSettings(settings, slot);
    settings.pack = slot;
    for (unsigned ch = 5; ch <= 8; ++ch) {
      settings.samplePathRel[ch][0] = 0;
      settings.sp0Active[ch] = false;
    }
    writer.begin(path, note.bank, settings, 0, 0, FILE_WRITE_BEGIN);
  }
  const auto result = writer.tick(SD);
  if (result == SubpatternIoResult::Running) return 1;
  if (result != SubpatternIoResult::Valid) return -1;
  ++patternStorageRevision;
  return 2;
}
#endif

// Playback checkpoints use the same validated temp/backup format as numbered
// patterns. Keep the writer's source private while users edit the live bank.
// Teensy RAM2 is not initialized at startup. Construct File handles and state
// explicitly, including after a warm reset with stale RAM.
#include <new>
alignas(SubpatternWriter) static DMAMEM uint8_t playbackWriterStorage[sizeof(SubpatternWriter)];
static SubpatternWriter &playbackWriter = *new (playbackWriterStorage) SubpatternWriter();

void clearSubpatternScratchBanks() {
  noteBankClear(subpatternPageCopyNotes);

}
static bool playbackSnapshotSaved = false;
static uint8_t playbackSlot = 0, playbackDeleted = 0;
static uint32_t playbackCheckMs = 0;

static void cancelPlaybackAutosave() {
  if (playbackWriter.busy() || playbackWriter.incompleteTemporary())
    playbackWriter.abandon(SD);
  playbackSnapshotSaved = false;
  playbackCheckMs = millis();
}

FLASHMEM static void servicePlaybackAutosave() {
  extern bool sdSerialServerClientConnected();
  extern bool kitSavePending();
  if (fastRecordActive || isRecording || pendingStartFastRecord) return;
  const uint32_t now = millis();
  if (!playbackWriter.busy() && now - playbackCheckMs < 30000u) return;
  if (!isNowPlaying || (currentMode != &draw && currentMode != &singleMode)
      || appPerformanceActive() || !appPatternStorageReady() || kitSavePending()
      || playSdWav1.isPlaying() || sdSerialServerClientConnected()) {
    if (playbackWriter.busy()) cancelPlaybackAutosave();
    return;
  }
  if (playbackWriter.busy()) {
    const auto result = playbackWriter.tick(SD);
    if (result != SubpatternIoResult::Running) {
      playbackSnapshotSaved = result == SubpatternIoResult::Valid;
      playbackCheckMs = millis();
    }
    return;
  }

  playbackCheckMs = now;
  const unsigned file = loadedPatternFile();
  const uint8_t slot = subpatternFile == file ? subpatternSlot : 0;
  static DMAMEM Device settings;
  subpatternCaptureSettings(settings, file);
  if (playbackSnapshotSaved && slot == playbackSlot && playbackDeleted == deletedSubpatternSlots
      && playbackWriter.matchesSettings(settings)
      && note.bank && noteBankEqual(*note.bank, playbackWriter.snapshot())) return;

  // Switching is disarmed above. Copy only RAM here, never mask audio during SD I/O.
  playbackSnapshotSaved = false;
  playbackSlot = slot;
  playbackDeleted = deletedSubpatternSlots;
  playbackWriter.begin(AUTOSAVE_PATH, note.bank, settings,
                       playbackSlot, playbackDeleted, FILE_WRITE_BEGIN);
}
