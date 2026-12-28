#pragma once
#include <algorithm>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "toern_kit_source.h"
#include "toern_kit_paths.h"

// Cooperative KIT export. Each tick performs at most one filesystem operation
// or one bounded 2 KB read/write. Audio/MIDI IRQs are never masked here.
namespace toern_kit_io {
constexpr size_t transferBytes=2048;
enum class Result : uint8_t { Idle, Running, Saved, Failed, Cancelled };
struct Source { const int16_t *pcm=nullptr; uint32_t samples=0; const char *pathRel=nullptr; };

template<class File> class Writer {
public:
  // Only this raw sector buffer may live in Teensy's NOLOAD DMA memory.
  // File objects and state require ordinary C++ startup initialization.
  explicit Writer(uint8_t (&sector)[transferBytes]) : buffer_(sector) {}
  bool begin(unsigned target, const Source (&sources)[8], int writeFlags) {
    if(busy()||target>999)return false;
    first_=0; limit_=8; archive_=false; reversed_=false;
    target_=target;memcpy(sources_,sources,sizeof(sources_));flags_=writeFlags;progress_=0;
    for(const auto &source:sources)if(source.samples&&!source.pcm)return false;
    for(unsigned i=0;i<8;++i) {
      sourcePaths_[i][0]=0;
      if(sources[i].samples&&validSourcePath(sources[i].pathRel))
        memcpy(sourcePaths_[i],sources[i].pathRel,strlen(sources[i].pathRel)+1);
    }
    slot_=0;staged_=installed_=backed_=0;cancel_=committed_=rollbackFailed_=false;
    result_=Result::Running;state_=KitsRootExists;return true;
  }
  // Reuse the same verification and rollback for one SP0 slot or a new take.
  bool beginVoice(unsigned voice, Source source, int flags, bool archive) {
    if (!voice || voice>8) return false;
    Source inputs[8]{};
    inputs[voice-1]=source;
    if (!begin(0,inputs,flags)) return false;
    first_=slot_=voice-1;
    limit_=voice;
    archive_=archive;
    return true;
  }
  void setReversed(bool reverse, unsigned pad=0) { reversed_=reverse; pad_=pad; }
  unsigned takeNumber() const { return number_; }
  bool busy()const{return result_==Result::Running;}
  Result result()const{return result_;}
  void cancel(){cancel_=true;}
  unsigned progress()const {return progress_;}
  template<class FS> Result tick(FS &fs) {
    if(!busy())return result_;
    if(cancel_&&!committed_&&state_<CloseAbortIn) {failure_=Result::Cancelled;state_=CloseAbortIn;}
    char dest[32],tmp[40],bak[40];paths(dest,tmp,bak);
    switch(state_) {
      case KitsRootExists:
        state_=fs.exists(archive_?"samples":"kits")?DirExists:KitsRootMake;break;
      case KitsRootMake:
        if(!fs.mkdir(archive_?"samples":"kits"))return fail();state_=DirExists;break;
      case DirExists: {
        char dir[16];directory(dir);
        state_=fs.exists(dir)?(archive_?FindName:Start):DirMake;break;
      }
      case DirMake: {
        char dir[16];directory(dir);
        if(!fs.mkdir(dir))return fail();state_=archive_?FindName:Start;break;
      }
      case FindName:
        if (!fs.exists(dest)) state_=Start;
        else if (++number_>999999) { number_=1;return fail(); }
        break;
      case Start:
        offset_=0;total_=0;crc_=verifyCrc_=0;state_=TempExists;break;
      case TempExists: state_=fs.exists(tmp)?TempRemove:OutOpen;break;
      case TempRemove: if(!fs.remove(tmp))return fail();state_=OutOpen;break;
      case OutOpen: out_=fs.open(tmp,flags_);if(!out_)return fail();staged_|=1u<<slot_;state_=Truncate;break;
      case Truncate:
        if(!out_.truncate(0))return fail();
        if(sources_[slot_].samples>0x7FFFFF95u)return fail();
        audioEnd_=sources_[slot_].samples?44u+sources_[slot_].samples*2u:0;
        total_=audioEnd_+(sourcePaths_[slot_][0]?sourceChunkBytes:0);
        state_=total_?Header:CloseIn;break;
      case Header:
        header(buffer_,audioEnd_-44u,total_-audioEnd_);
        if(out_.write(buffer_,44)!=44)return fail();
        crc_=crc(crc_,buffer_,44);offset_=44;state_=offset_==audioEnd_?SourceChunk:Write;break;
      case Write:
        count_=std::min((uint32_t)transferBytes,audioEnd_-offset_);
        if (reversed_) {
          const auto &src=sources_[slot_];
          for (unsigned i=0;i<count_;i+=2)
            memcpy(buffer_+i,src.pcm+pad_+src.samples-1-(offset_-44u+i)/2,2);
        } else memcpy(buffer_,reinterpret_cast<const uint8_t*>(sources_[slot_].pcm)+(offset_-44u),count_);
        if(out_.write(buffer_,count_)!=count_)return fail();
        crc_=crc(crc_,buffer_,count_);offset_+=count_;
        progress_=slot_*11u+(unsigned)((uint64_t)offset_*5u/total_);
        state_=offset_==audioEnd_?SourceChunk:Write;break;
      case SourceChunk:
        if(sourcePaths_[slot_][0]) {
          memset(buffer_,0,sourceChunkBytes);memcpy(buffer_,"tsrc",4);buffer_[4]=sourcePathBytes;
          memcpy(buffer_+8,sourcePaths_[slot_],strlen(sourcePaths_[slot_])+1);
          if(out_.write(buffer_,sourceChunkBytes)!=sourceChunkBytes)return fail();
          crc_=crc(crc_,buffer_,sourceChunkBytes);offset_+=sourceChunkBytes;
        }
        state_=CloseIn;break;
      case CloseIn: if(in_)in_.close();state_=CloseOut;break;
      case CloseOut: out_.close();state_=VerifyOpen;break;
      case VerifyOpen:
        in_=fs.open(tmp);if(!in_||in_.size()!=total_)return fail();
        offset_=0;state_=total_?VerifyRead:VerifyClose;break;
      case VerifyRead:
        count_=std::min((uint32_t)transferBytes,total_-offset_);
        if((size_t)in_.read(buffer_,count_)!=count_)return fail();
        verifyCrc_=crc(verifyCrc_,buffer_,count_);offset_+=count_;
        progress_=slot_*11u+5u+(unsigned)((uint64_t)offset_*6u/total_);
        if(offset_==total_)state_=VerifyClose;break;
      case VerifyClose:
        in_.close();if(verifyCrc_!=crc_)return fail();
        progress_=(slot_+1u)*11u;
        if(++slot_<limit_)state_=Start;else {slot_=first_;state_=archive_?Install:BackupExists;}break;
      // Stage and verify all eight slots before replacing any primary.
      case BackupExists: state_=fs.exists(bak)?PrimaryRecoveryCheck:PrimaryExists;break;
      case PrimaryRecoveryCheck: state_=fs.exists(dest)?BackupRemove:Recover;break;
      case Recover: if(!fs.rename(bak,dest))return fail();state_=PrimaryExists;break;
      case BackupRemove: if(!fs.remove(bak))return fail();state_=PrimaryExists;break;
      case PrimaryExists: state_=fs.exists(dest)?BackupMove:Install;break;
      case BackupMove: if(!fs.rename(dest,bak))return fail();backed_|=1u<<slot_;state_=Install;break;
      case Install:
        if(!fs.rename(tmp,dest))return fail();installed_|=1u<<slot_;staged_&=~(1u<<slot_);
        progress_=89u+slot_;
        if(++slot_<limit_)state_=BackupExists;else {committed_=true;slot_=first_;state_=CleanupBackup;}break;
      case CleanupBackup:
        // New primaries are committed. A failed cleanup may leave a harmless
        // prior generation; it must not turn an installed KIT into a failure.
        if(backed_&(1u<<slot_))fs.remove(bak);
        if(++slot_==limit_){progress_=100;result_=Result::Saved;state_=Idle;}break;
      case CloseAbortIn: if(in_)in_.close();state_=CloseAbortOut;break;
      case CloseAbortOut: if(out_)out_.close();slot_=first_;state_=RollbackRemove;break;
      case RollbackRemove:
        if(installed_&(1u<<slot_)) {
          if(!fs.remove(dest)){rollbackFailed_=true;backed_&=~(1u<<slot_);}
        }
        state_=RollbackRestore;break;
      case RollbackRestore:
        if(backed_&(1u<<slot_))if(!fs.rename(bak,dest))rollbackFailed_=true;
        state_=RollbackTemp;break;
      case RollbackTemp:
        if(staged_&(1u<<slot_))fs.remove(tmp);
        if(++slot_==limit_){result_=rollbackFailed_?Result::Failed:failure_;state_=Idle;}
        else state_=RollbackRemove;break;
      default: break;
    }
    return result_;
  }
private:
  Result fail(){failure_=Result::Failed;state_=CloseAbortIn;rollbackFailed_=false;return result_;}
  void directory(char (&dir)[16]) const {
    if (archive_) strcpy(dir,"samples/recs");
    else toern_kit_paths::dir(dir,sizeof(dir),target_);
  }
  void paths(char *dest,char *tmp,char *bak)const {
    if (archive_) snprintf(dest,32,"samples/recs/rec_%02u.wav",number_);
    else toern_kit_paths::wav(dest,32,target_,slot_+1);
    snprintf(tmp,40,"%s.kit-tmp",dest);snprintf(bak,40,"%s.kit-bak",dest);
  }
  static uint32_t crc(uint32_t value,const uint8_t *data,size_t size) {
    value=~value;
    while(size--){value^=*data++;for(unsigned bit=0;bit<8;++bit)value=(value>>1)^((value&1)?0xEDB88320u:0);}
    return ~value;
  }
  static void header(uint8_t *out,uint32_t bytes,uint32_t extra) {
    static const uint8_t base[44]={'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,
      1,0,1,0,0x44,0xAC,0,0,0x88,0x58,1,0,2,0,16,0,'d','a','t','a',0,0,0,0};
    memcpy(out,base,44);const uint32_t riff=bytes+36+extra;memcpy(out+4,&riff,4);memcpy(out+40,&bytes,4);
  }
  enum State {Idle,KitsRootExists,KitsRootMake,DirExists,DirMake,FindName,Start,TempExists,TempRemove,OutOpen,Truncate,
    Header,Write,SourceChunk,CloseIn,CloseOut,VerifyOpen,VerifyRead,VerifyClose,BackupExists,PrimaryRecoveryCheck,
    Recover,BackupRemove,PrimaryExists,BackupMove,Install,CleanupBackup,
    CloseAbortIn,CloseAbortOut,RollbackRemove,RollbackRestore,RollbackTemp} state_=Idle;
  unsigned first_=0,limit_=8,number_=1,pad_=0;
  bool archive_=false,reversed_=false;
  Source sources_[8]{};File in_,out_;
  char sourcePaths_[8][sourcePathBytes]{};
  uint8_t *const buffer_;
  unsigned target_=0,slot_=0,progress_=0;int flags_=0;
  uint32_t total_=0,audioEnd_=0,offset_=0,count_=0,crc_=0,verifyCrc_=0;
  uint8_t staged_=0,installed_=0,backed_=0;
  bool cancel_=false,committed_=false,rollbackFailed_=false;
  Result result_=Result::Idle,failure_=Result::Failed;
};
} // namespace toern_kit_io
