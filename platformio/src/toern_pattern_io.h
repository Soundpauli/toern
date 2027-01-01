#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <algorithm>
#include "toern_note_store.h"

// Cooperative pattern I/O. A tick performs at most one 512-byte read/write or
// one filesystem transition. Callers must return to their event loop between ticks.
namespace toern_pattern_io {
enum class Result : uint8_t { Running, Valid, Missing, Invalid, Failed };

template<class File, class Note, class Settings, unsigned Steps, unsigned Rows>
class Reader {
public:
  static constexpr size_t cells = Steps * Rows;
  static constexpr size_t notesBytes = cells * 4;
  static constexpr size_t baseBytes = notesBytes + 2 + sizeof(Settings);
  static constexpr size_t pitchEnd = baseBytes + 8 + cells;
  void begin(const char *path, bool requirePitch, NoteBank *grid = nullptr, unsigned pageWidth = 16, bool *settingsBits = nullptr, size_t settingsFirst = 0, size_t settingsCount = 0) {
    cancel(); snprintf(path_, sizeof(path_), "%s", path);
    settingsBits_=settingsBits;settingsFirst_=settingsFirst;settingsCount_=settingsCount;
    required_ = requirePitch; grid_ = grid; if (grid_) noteBankClear(*grid_);
    state_ = Open; result_ = Result::Running;
    offset_ = 0; end_ = baseBytes; pitch_ = false; hasNotes_ = false; overflow_ = false;
    tailAt_ = 0; extraLeft_ = 0; sawIdentity_ = false;
    pageWidth_ = pageWidth > 0 ? pageWidth : 16; pageMask_ = 0; memset(header_, 0, 8); memset(cell_, 0, 4);
  }
  void cancel() { if (file_) file_.close(); state_=Idle; result_=Result::Missing; }
  Result result() const { return result_; }
  bool busy() const { return result_ == Result::Running; }
  bool hasNotes()const{return hasNotes_;}
  uint16_t pageMask()const{return pageMask_;}
  unsigned progress()const{return result_==Result::Valid?100u:(unsigned)std::min((size_t)99,offset_*100u/pitchEnd);}
  template<class FS> Result tick(FS &fs) {
    if (!busy()) return result_;
    if (state_ == Open) {
      file_=fs.open(path_);
      if (!file_) { result_=Result::Missing; state_=Idle; return result_; }
      size_=file_.size();
      if (size_ < baseBytes || (required_ && size_ < pitchEnd)) return finish(Result::Invalid);
      end_=size_ >= baseBytes+8 ? baseBytes+8 : baseBytes;
      state_=Read; return result_;
    }
    if (state_ == Close) { file_.close(); state_=Idle; result_=pending_; return result_; }
    const size_t n=std::min(sizeof(buffer_), end_-offset_);
    if ((size_t)file_.read(buffer_,n)!=n) return finish(Result::Invalid);
    for (size_t i=0;i<n;++i) {
      const size_t at=offset_+i; const uint8_t v=buffer_[i];
      if(at<notesBytes&&at%4==0&&v>=1&&v<=16) {
        hasNotes_=true;
        const unsigned page=(unsigned)(((at/4)/Rows)/pageWidth_);
        if(page<16)pageMask_|=(uint16_t)(1u<<page);
      }
      if (at<notesBytes && grid_) {
        cell_[at%4]=v;
        if (at%4==3) {
          Note value{};
          value.channel=cell_[0]<=16?cell_[0]:0;
          value.velocity=std::min(cell_[1],(uint8_t)127);
          value.probability=std::min(cell_[2],(uint8_t)100);
          value.condition=cell_[3];
          value.midiPitch=255;
          const size_t cell=at/4;
          if (value.channel && !noteBankLoadCell(*grid_, (uint16_t)(1+cell/Rows), (uint8_t)(1+cell%Rows), value)) overflow_=true;
        }
      } else if (at==notesBytes && v!=0xFF) return finish(Result::Invalid);
      else if (at==notesBytes+1 && v!=0xFE) return finish(Result::Invalid);
      if(settingsBits_&&at>=notesBytes+2+settingsFirst_&&at<notesBytes+2+settingsFirst_+settingsCount_)
        settingsBits_[at-notesBytes-2-settingsFirst_]=v!=0;
      if (at>=baseBytes && at<baseBytes+8) header_[at-baseBytes]=v;
      if (pitch_ && at>=baseBytes+8 && at<pitchEnd && grid_) {
        const size_t cell=at-baseBytes-8;
        const uint16_t step=(uint16_t)(1+cell/Rows); const uint8_t row=(uint8_t)(1+cell%Rows);
        Note primary{};
        if (noteBankPrimary(*grid_, step, row, primary)) {
          primary.midiPitch=v<=127?v:255;
          noteBankPut(*grid_, step, row, primary);
        }
      }
      if (pitch_ && at>=pitchEnd && grid_ && !takeTailByte(v)) return finish(Result::Invalid);
    }
    offset_+=n;
    if (offset_==baseBytes+8) {
      static const uint8_t expected[8]={'T','P','I','T',1,0x10,0,0};
      pitch_=memcmp(header_,expected,8)==0;
      if (pitch_) { if(size_<pitchEnd)return finish(Result::Invalid); end_=size_>pitchEnd?size_:pitchEnd; }
      else if(required_) return finish(Result::Invalid);
      else if(size_>baseBytes+8) end_=size_;
    }
    if (offset_==end_ && (overflow_ || extraLeft_ || tailAt_)) return finish(Result::Invalid);
    if(offset_==end_) return finish(required_&&!pitch_?Result::Invalid:Result::Valid);
    return result_;
  }
private:
  Result finish(Result value) { pending_=value; state_=Close; return Result::Running; }
  enum State { Idle, Open, Read, Close } state_=Idle;
  bool *settingsBits_=nullptr;size_t settingsFirst_=0,settingsCount_=0;
  File file_; char path_[40]{}; uint8_t buffer_[512]{},header_[8]{};
  NoteBank *grid_=nullptr;
  size_t offset_=0,end_=0,size_=0; unsigned pageWidth_=16; uint16_t pageMask_=0;
  bool required_=false,pitch_=false,hasNotes_=false,overflow_=false,sawIdentity_=false;
  uint8_t cell_[4]{}, tail_[8]{}; size_t tailAt_=0; uint16_t extraLeft_=0;
  Result result_=Result::Missing,pending_=Result::Missing;
  bool takeTailByte(uint8_t v) {
    if (extraLeft_) {
      tail_[tailAt_++]=v;
      if (tailAt_<8) return true;
      const uint16_t step=(uint16_t)(tail_[0] | (tail_[1]<<8));
      Note value{};
      value.channel=tail_[3]; value.velocity=std::min(tail_[4],(uint8_t)127);
      value.probability=std::min(tail_[5],(uint8_t)100); value.condition=tail_[6];
      value.midiPitch=tail_[7]<=127?tail_[7]:255;
      tailAt_=0; --extraLeft_;
      if (!value.channel || step<1 || step>Steps || tail_[2]<1 || tail_[2]>Rows) return false;
      return noteBankPut(*grid_, step, tail_[2], value);
    }
    if (tailAt_<8) {
      tail_[tailAt_++]=v;
      if (tailAt_<8) return true;
      if (!sawIdentity_ && memcmp(tail_, "TSUB", 4)==0) { sawIdentity_=true; tailAt_=0; return true; }
      if (memcmp(tail_, "TNOT", 4)==0 && tail_[4]==1) {
        extraLeft_=(uint16_t)(tail_[6] | (tail_[7]<<8));
        tailAt_=0;
        return extraLeft_<=NOTE_STORE_CAP;
      }
      return false;
    }
    return false;
  }
};

template<class File, class Note, class Settings, unsigned Steps, unsigned Rows>
class Writer {
public:
  using ReadJob=Reader<File,Note,Settings,Steps,Rows>;
  static constexpr size_t legacyBytes=ReadJob::pitchEnd+8;
  static constexpr size_t totalBytes=legacyBytes; // empty or single-note cells keep the old size
  size_t imageBytes()const{return totalBytes_;}
  void begin(const char *path, const NoteBank *grid, const Settings &settings,
             uint8_t slot, uint8_t deleted, int flags, bool stageOnly=false) {
    const bool discardOwned=ownsTemporary_ && offset_<totalBytes_ && strcmp(path_,path)==0;
    cancel(); snprintf(path_,sizeof(path_),"%s",path);
    snprintf(tmp_,sizeof(tmp_),"%s.tmp",path); snprintf(bak_,sizeof(bak_),"%s.bak",path);
    grid_=grid; memcpy(&settings_,&settings,sizeof(settings_)); flags_=flags; stageOnly_=stageOnly;
    extraCount_=grid_?noteBankExtraCount(*grid_):0;
    totalBytes_=legacyBytes+(extraCount_?(8u+extraCount_*8u):0u);
    const uint8_t tail[8]={'T','S','U','B',1,slot,0,deleted}; memcpy(identity_,tail,8);
    offset_=0; candidate_=0; ownsTemporary_=discardOwned; moved_=false; sawInvalid_=false; state_=discardOwned?OwnTempExists:Check; result_=Result::Running;
    reader_.begin(path_,false);
  }
  void cancel() { reader_.cancel(); if(file_)file_.close(); state_=Idle; result_=Result::Missing; }
  bool matchesSettings(const Settings &settings) const {
    return memcmp(&settings_, &settings, sizeof(settings_)) == 0;
  }
  bool incompleteTemporary()const{return ownsTemporary_&&offset_<totalBytes_;}
  template<class FS> bool abandon(FS &fs) {
    const bool incomplete=incompleteTemporary();
    cancel();
    if(incomplete&&fs.remove(tmp_))ownsTemporary_=false;
    return !incompleteTemporary();
  }
  bool busy()const{return result_==Result::Running;}
  unsigned progress()const{
    if(result_==Result::Valid)return 100;
    const unsigned written=(unsigned)(offset_*80u/std::max(totalBytes_,(size_t)1));
    return std::min(99u,written+(offset_==totalBytes_?reader_.progress()*19u/100u:0u));
  }
  Result result()const{return result_;}
  template<class FS> Result tick(FS &fs) {
    if(!busy())return result_;
    switch(state_) {
      case OwnTempExists: state_=fs.exists(tmp_)?OwnTempRemove:Check;if(state_==Check)ownsTemporary_=false;return result_;
      case OwnTempRemove: if(!fs.remove(tmp_))return fail();ownsTemporary_=false;state_=Check;return result_;
      case Check: {
        const Result r=reader_.tick(fs); if(r==Result::Running)return result_;
        if(r==Result::Valid) {
          if(candidate_==0){state_=Open;return result_;}
          state_=CheckRemove;return result_;
        }
        sawInvalid_|=r!=Result::Missing;
        if(++candidate_<3){reader_.begin(candidate_==1?tmp_:bak_,candidate_==1);return result_;}
        if(sawInvalid_)return fail();
        state_=Open;return result_;
      }
      case CheckRemove: exists_=fs.exists(path_);state_=exists_?Remove:Recover;return result_;
      case Remove: if(!fs.remove(path_))return fail();state_=Recover;return result_;
      case Recover: if(!fs.rename(candidate_==1?tmp_:bak_,path_))return fail();state_=Open;return result_;
      case Open:
        file_=fs.open(tmp_,flags_);if(!file_)return fail();ownsTemporary_=true;state_=Truncate;return result_;
      case Truncate: if(!file_.truncate(0)){state_=FailedClose;return result_;}state_=Write;return result_;
      case Write: {
        const size_t n=std::min(sizeof(buffer_),totalBytes_-offset_);
        for(size_t i=0;i<n;++i)buffer_[i]=byteAt(offset_+i);
        const size_t nWritten=file_.write(buffer_,n);if(!nWritten||nWritten>n){state_=FailedClose;return result_;}
        offset_+=nWritten;if(offset_==totalBytes_)state_=Close;return result_;
      }
      case Close: file_.close();reader_.begin(tmp_,true);state_=Verify;return result_;
      case Verify: {
        const Result r=reader_.tick(fs);if(r==Result::Running)return result_;
        if(r!=Result::Valid)return fail();if(stageOnly_)return success();state_=DestExists;return result_;
      }
      case DestExists: exists_=fs.exists(path_);state_=exists_?BakExists:Install;return result_;
      case BakExists: exists_=fs.exists(bak_);state_=exists_?RemoveBak:MoveOld;return result_;
      case RemoveBak: if(!fs.remove(bak_))return fail();state_=MoveOld;return result_;
      case MoveOld: if(!fs.rename(path_,bak_))return fail();moved_=true;state_=Install;return result_;
      case Install:
        if(!fs.rename(tmp_,path_)){if(moved_){state_=Rollback;return result_;}return fail();}
        ownsTemporary_=false;reader_.begin(path_,true);state_=VerifyFinal;return result_;
      case VerifyFinal: {
        const Result r=reader_.tick(fs);if(r==Result::Running)return result_;
        return r==Result::Valid?success():fail();
      }
      case Rollback: fs.rename(bak_,path_);return fail();
      case FailedClose: file_.close();state_=FailedCleanup;return result_;
      case FailedCleanup: if(fs.remove(tmp_))ownsTemporary_=false;return fail();
      default:return fail();
    }
  }
private:
  Note primaryAt(size_t cell)const {
    Note value{};
    value.probability=100; value.condition=1; value.midiPitch=255;
    if(grid_) noteBankPrimary(*grid_, (uint16_t)(1+cell/Rows), (uint8_t)(1+cell%Rows), value);
    return value;
  }
  uint8_t extraByte(size_t at)const {
    if(at<4){static const uint8_t magic[4]={'T','N','O','T'}; return magic[at];}
    if(at==4)return 1; if(at==5)return 0;
    if(at==6)return (uint8_t)(extraCount_&0xFF); if(at==7)return (uint8_t)(extraCount_>>8);
    const size_t index=(at-8)/8, field=(at-8)%8;
    uint16_t seen=0;
    if(grid_) for(uint16_t i=0;i<grid_->count;++i){
      if(noteBankIsPrimary(*grid_, grid_->notes[i])) continue;
      if(seen++!=index) continue;
      const StoredNote &n=grid_->notes[i];
      switch(field){
        case 0:return (uint8_t)(n.step&0xFF); case 1:return (uint8_t)(n.step>>8);
        case 2:return n.row; case 3:return n.channel; case 4:return n.velocity;
        case 5:return n.probability; case 6:return n.condition; default:return n.midiPitch;
      }
    }
    return 0;
  }
  uint8_t byteAt(size_t at)const {
    if(at<ReadJob::notesBytes){const Note n=primaryAt(at/4);
      switch(at%4){case 0:return n.channel;case 1:return n.velocity;case 2:return n.probability;default:return n.condition;}}
    if(at==ReadJob::notesBytes)return 0xFF;if(at==ReadJob::notesBytes+1)return 0xFE;
    if(at<ReadJob::baseBytes)return ((const uint8_t*)&settings_)[at-ReadJob::notesBytes-2];
    static const uint8_t header[8]={'T','P','I','T',1,0x10,0,0};
    if(at<ReadJob::baseBytes+8)return header[at-ReadJob::baseBytes];
    if(at<ReadJob::pitchEnd){const Note n=primaryAt(at-ReadJob::baseBytes-8); return n.midiPitch;}
    if(at<legacyBytes)return identity_[at-ReadJob::pitchEnd];
    return extraByte(at-legacyBytes);
  }
  Result fail(){state_=Idle;result_=Result::Failed;return result_;}
  Result success(){state_=Idle;result_=Result::Valid;return result_;}
  enum State{Idle,OwnTempExists,OwnTempRemove,Check,CheckRemove,Remove,Recover,Open,Truncate,Write,Close,Verify,DestExists,BakExists,RemoveBak,MoveOld,Install,VerifyFinal,Rollback,FailedClose,FailedCleanup}state_=Idle;
  File file_;ReadJob reader_;Settings settings_{};const NoteBank *grid_=nullptr;
  size_t totalBytes_=legacyBytes; uint16_t extraCount_=0;
  char path_[32]{},tmp_[40]{},bak_[40]{};uint8_t buffer_[512]{},identity_[8]{};
  size_t offset_=0;int flags_=0;uint8_t candidate_=0;bool moved_=false,exists_=false,stageOnly_=false,sawInvalid_=false,ownsTemporary_=false;
  Result result_=Result::Missing;
};
}
