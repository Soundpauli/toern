#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <algorithm>
#include "toern_note_store.h"
#if defined(__IMXRT1062__)
#include "toern_audio_runtime.h"
#endif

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
  void begin(const char *path, bool requirePitch, NoteBank *grid = nullptr, unsigned pageWidth = 16, bool *settingsBits = nullptr, size_t settingsFirst = 0, size_t settingsCount = 0, Settings *settings = nullptr) {
    cancel(); snprintf(path_, sizeof(path_), "%s", path);
    settingsBits_=settingsBits;settingsFirst_=settingsFirst;settingsCount_=settingsCount;
    settings_ = settings;
    keyCount_ = 0;
    pitchRecord_ = 0;
    sawExtras_ = false;
    memset(identity_, 0, sizeof(identity_));
    required_ = requirePitch; grid_ = grid; if (grid_) noteBankClear(*grid_);
    state_ = Open; result_ = Result::Running;
    offset_ = 0; end_ = baseBytes; pitch_ = false; hasNotes_ = false;
    tailAt_ = 0; extraLeft_ = 0; sawIdentity_ = false;
    pageWidth_ = pageWidth > 0 ? pageWidth : 16; pageMask_ = 0; memset(header_, 0, 8); memset(cell_, 0, 4);
  }
  void cancel() { if (file_) file_.close(); state_=Idle; result_=Result::Missing; }
  Result result() const { return result_; }
  bool busy() const { return result_ == Result::Running; }
  size_t imageBytes() const { return size_; }
  const uint8_t *identity() const { return identity_; }
  bool hasNotes()const{return hasNotes_;}
  uint16_t pageMask()const{return pageMask_;}
  unsigned progress()const{return result_==Result::Valid?100u:(unsigned)std::min((size_t)99,offset_*100u/pitchEnd);}
  template<class FS> Result tick(FS &fs) {
    if (!busy()) return result_;
    if (state_ == Open) {
      file_=fs.open(path_);
      if (!file_) { result_=Result::Missing; state_=Idle; return result_; }
      size_=file_.size();
      if (size_ < baseBytes || (size_ != baseBytes && size_ < pitchEnd) || (required_ && size_ < pitchEnd)) return finish(Result::Invalid);
      end_=size_ >= baseBytes+8 ? baseBytes+8 : baseBytes;
      state_=Read; return result_;
    }
    if (state_ == Close) { file_.close(); state_=Idle; result_=pending_; return result_; }
    const size_t n=std::min(sizeof(buffer_), end_-offset_);
    if ((size_t)file_.read(buffer_,n)!=n) return finish(Result::Invalid);
    for (size_t i=0;i<n;++i) {
      const size_t at=offset_+i; const uint8_t v=buffer_[i];
      if(at<notesBytes&&at%4==0&&v>=1&&v<=16) {
        if (keyCount_ == NOTE_STORE_CAP) return finish(Result::Invalid);
        keys_[keyCount_++] = (uint16_t)((at / 4) * 16 + v - 1);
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
          // Prefix cells are unique and already sorted. Capacity was checked
          // when reading the channel byte, even if a sector split this cell.
          if (value.channel) grid_->notes[grid_->count++] = storedFromNote(1+cell/Rows, 1+cell%Rows, value);
        }
      } else if (at==notesBytes && v!=0xFF) return finish(Result::Invalid);
      else if (at==notesBytes+1 && v!=0xFE) return finish(Result::Invalid);
      if (settings_ && at >= notesBytes + 2 && at < baseBytes)
        reinterpret_cast<uint8_t *>(settings_)[at - notesBytes - 2] = v;
      if(settingsBits_&&at>=notesBytes+2+settingsFirst_&&at<notesBytes+2+settingsFirst_+settingsCount_)
        settingsBits_[at-notesBytes-2-settingsFirst_]=v!=0;
      if (at>=baseBytes && at<baseBytes+8) header_[at-baseBytes]=v;
      if (pitch_ && at>=baseBytes+8 && at<pitchEnd && grid_ && pitchRecord_ < grid_->count) {
        auto &note = grid_->notes[pitchRecord_];
        const size_t cell = (note.step - 1) * Rows + note.row - 1;
        if (at - baseBytes - 8 == cell) {
          note.midiPitch = v <= 127 ? v : 255;
          ++pitchRecord_;
        }
      }
      if (pitch_ && at>=pitchEnd && !takeTailByte(v)) return finish(Result::Invalid);
    }
    offset_+=n;
    if (offset_==baseBytes+8) {
      static const uint8_t expected[8]={'T','P','I','T',1,0x10,0,0};
      pitch_=memcmp(header_,expected,8)==0;
      if (pitch_) { if(size_<pitchEnd)return finish(Result::Invalid); end_=size_>pitchEnd?size_:pitchEnd; }
      else return finish(Result::Invalid);
    }
    if (offset_==end_ && (extraLeft_ || tailAt_)) return finish(Result::Invalid);
    if(offset_==end_) return finish(required_&&!pitch_?Result::Invalid:Result::Valid);
    return result_;
  }
private:
  Result finish(Result value) { pending_=value; state_=Close; return Result::Running; }
  enum State { Idle, Open, Read, Close } state_=Idle;
  Settings *settings_ = nullptr;
  uint8_t identity_[8]{};
  bool sawExtras_ = false;
  // 12-bit cell + 4-bit voice. Keep verify-only and loading semantics identical.
  uint16_t keys_[NOTE_STORE_CAP], keyCount_ = 0, pitchRecord_ = 0;
  bool *settingsBits_=nullptr;size_t settingsFirst_=0,settingsCount_=0;
  File file_; char path_[64]{}; uint8_t buffer_[512]{},header_[8]{};
  NoteBank *grid_=nullptr;
  size_t offset_=0,end_=0,size_=0; unsigned pageWidth_=16; uint16_t pageMask_=0;
  bool required_=false,pitch_=false,hasNotes_=false,sawIdentity_=false;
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
      const unsigned row = tail_[2];
      if (!value.channel || value.channel > 16 || step < 1 || step > Steps || !row || row > Rows)
        return false;
      const uint16_t cell = ((step - 1) * Rows + row - 1) * 16;
      const uint16_t key = cell + value.channel - 1;
      auto pos = std::lower_bound(keys_, keys_ + keyCount_, key);
      // The prefix owns the lowest channel. An extra needs a lower sibling
      // and may occur exactly once, including when validating without a grid.
      if (pos == keys_ || pos[-1] < cell || (pos != keys_ + keyCount_ && *pos == key))
        return false;
      std::move_backward(pos, keys_ + keyCount_, keys_ + keyCount_ + 1);
      *pos = key;
      ++keyCount_;
      return !grid_ || noteBankPut(*grid_, step, row, value);
    }
    if (tailAt_<8) {
      tail_[tailAt_++]=v;
      if (tailAt_<8) return true;
      if (!sawIdentity_ && !sawExtras_ && memcmp(tail_, "TSUB", 4)==0 && tail_[4]==1 && tail_[5]<8) {
        memcpy(identity_, tail_, 8); sawIdentity_=true; tailAt_=0; return true;
      }
      if (!sawExtras_ && memcmp(tail_, "TNOT", 4)==0 && tail_[4]==1 && tail_[5]==0) {
        sawExtras_=true;
        extraLeft_=(uint16_t)(tail_[6] | (tail_[7]<<8));
        tailAt_=0;
        return extraLeft_ <= NOTE_STORE_CAP - keyCount_;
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
             uint8_t slot, uint8_t deleted, int flags, bool stageOnly=false, bool replaceInvalid=false) {
    const bool discardOwned=ownsTemporary_ && offset_<totalBytes_ && strcmp(path_,path)==0;
    cancel(); snprintf(path_,sizeof(path_),"%s",path);
    snprintf(tmp_,sizeof(tmp_),"%s.tmp",path); snprintf(bak_,sizeof(bak_),"%s.bak",path);
    if (grid) {
      // The timer can consume a fill condition while playback is running.
#if defined(__IMXRT1062__)
      toern_audio::StateGuard guard;
#endif
      noteBankCopy(snapshot_, *grid);
    } else {
      noteBankClear(snapshot_);
    }
    replaceInvalid_ = replaceInvalid;
    record_ = 0;
    pendingBytes_ = sentBytes_ = 0;
    memcpy(&settings_,&settings,sizeof(settings_)); flags_=flags; stageOnly_=stageOnly;
    extraCount_=noteBankExtraCount(snapshot_);
    totalBytes_=legacyBytes+(extraCount_?(8u+extraCount_*8u):0u);
    const uint8_t tail[8]={'T','S','U','B',1,slot,0,deleted}; memcpy(identity_,tail,8);
    offset_=0; candidate_=0; ownsTemporary_=discardOwned; moved_=false; sawInvalid_=false; state_=discardOwned?OwnTempExists:Check; result_=Result::Running;
    reader_.begin(path_,false);
  }
  void cancel() { reader_.cancel(); if(file_)file_.close(); state_=Idle; result_=Result::Missing; }
  const NoteBank &snapshot() const { return snapshot_; }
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
        if(sawInvalid_ && !replaceInvalid_)return fail();
        state_=Open;return result_;
      }
      case CheckRemove: exists_=fs.exists(path_);state_=exists_?Remove:Recover;return result_;
      case Remove: if(!fs.remove(path_))return fail();state_=Recover;return result_;
      case Recover: if(!fs.rename(candidate_==1?tmp_:bak_,path_))return fail();state_=Open;return result_;
      case Open:
        file_=fs.open(tmp_,flags_);if(!file_)return fail();ownsTemporary_=true;state_=Truncate;return result_;
      case Truncate: if(!file_.truncate(0)){state_=FailedClose;return result_;}state_=Write;return result_;
      case Write: {
        if (sentBytes_ == pendingBytes_) {
          pendingBytes_ = std::min(sizeof(buffer_), totalBytes_ - offset_);
          sentBytes_ = 0;
          for (size_t i = 0; i < pendingBytes_; ++i) buffer_[i] = byteAt(offset_ + i);
        }
        const size_t remaining = pendingBytes_ - sentBytes_;
        const size_t written = file_.write(buffer_ + sentBytes_, remaining);
        if (!written || written > remaining) { state_ = FailedClose; return result_; }
        sentBytes_ += written;
        offset_ += written;
        if (offset_ == totalBytes_) state_ = Close;
        return result_;
      }
      case Close: file_.close();reader_.begin(tmp_,true);state_=Verify;return result_;
      case Verify: {
        const Result r=reader_.tick(fs);if(r==Result::Running)return result_;
        if (r != Result::Valid || reader_.imageBytes() != totalBytes_) return fail();
        if (stageOnly_) return success();
        state_ = DestExists;
        return result_;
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
        return r==Result::Valid && reader_.imageBytes()==totalBytes_ ? success() : fail();
      }
      case Rollback: fs.rename(bak_,path_);return fail();
      case FailedClose: file_.close();state_=FailedCleanup;return result_;
      case FailedCleanup: if(fs.remove(tmp_))ownsTemporary_=false;return fail();
      default:return fail();
    }
  }
private:
  // Each image section traverses the immutable sorted snapshot once.
  const StoredNote *primaryAt(size_t cell) {
    const unsigned step = 1 + cell / Rows, row = 1 + cell % Rows;
    while (record_ < snapshot_.count) {
      const auto &n = snapshot_.notes[record_];
      if (n.step > step || (n.step == step && n.row > row)) return nullptr;
      if (n.step == step && n.row == row) return &n;
      ++record_;
    }
    return nullptr;
  }
  uint8_t byteAt(size_t at) {
    if (at < ReadJob::notesBytes) {
      const auto *n = primaryAt(at / 4);
      switch (at % 4) {
        case 0: return n ? n->channel : 0;
        case 1: return n ? n->velocity : 0;
        case 2: return n ? n->probability : 100;
        default: return n ? n->condition : 1;
      }
    }
    if(at==ReadJob::notesBytes)return 0xFF;if(at==ReadJob::notesBytes+1)return 0xFE;
    if(at<ReadJob::baseBytes)return ((const uint8_t*)&settings_)[at-ReadJob::notesBytes-2];
    static const uint8_t header[8]={'T','P','I','T',1,0x10,0,0};
    if(at<ReadJob::baseBytes+8)return header[at-ReadJob::baseBytes];
    if(at<ReadJob::pitchEnd) {
      const size_t cell = at - ReadJob::baseBytes - 8;
      if (!cell) record_ = 0;
      const auto *n = primaryAt(cell);
      return n ? n->midiPitch : 255;
    }
    if(at<legacyBytes)return identity_[at-ReadJob::pitchEnd];
    const size_t extra = at - legacyBytes;
    if (extra < 8) {
      static const uint8_t magic[] = {'T','N','O','T',1,0};
      record_ = 0;
      if (extra < 6) return magic[extra];
      return extra == 6 ? (uint8_t)extraCount_ : (uint8_t)(extraCount_ >> 8);
    }
    const unsigned field = (extra - 8) % 8;
    if (!field) while (noteBankIsPrimary(snapshot_, record_)) ++record_;
    const auto &n = snapshot_.notes[record_];
    switch (field) {
      case 0: return (uint8_t)n.step;
      case 1: return (uint8_t)(n.step >> 8);
      case 2: return n.row;
      case 3: return n.channel;
      case 4: return n.velocity;
      case 5: return n.probability;
      case 6: return n.condition;
      default: ++record_; return n.midiPitch;
    }
  }
  Result fail(){state_=Idle;result_=Result::Failed;return result_;}
  Result success(){state_=Idle;result_=Result::Valid;return result_;}
  enum State{Idle,OwnTempExists,OwnTempRemove,Check,CheckRemove,Remove,Recover,Open,Truncate,Write,Close,Verify,DestExists,BakExists,RemoveBak,MoveOld,Install,VerifyFinal,Rollback,FailedClose,FailedCleanup}state_=Idle;
  File file_;ReadJob reader_;Settings settings_{};NoteBank snapshot_;
  unsigned record_=0;
  size_t pendingBytes_=0, sentBytes_=0;
  bool replaceInvalid_=false;
  size_t totalBytes_=legacyBytes; uint16_t extraCount_=0;
  char path_[32]{},tmp_[40]{},bak_[40]{};uint8_t buffer_[512]{},identity_[8]{};
  size_t offset_=0;int flags_=0;uint8_t candidate_=0;bool moved_=false,exists_=false,stageOnly_=false,sawInvalid_=false,ownsTemporary_=false;
  Result result_=Result::Missing;
};
}
