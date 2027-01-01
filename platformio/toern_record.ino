// WAV header helpers, RAM recording, and fast-record capture.


void writeWavHeader(File &file, uint32_t sampleRate, uint8_t bitsPerSample, uint16_t numChannels) {
  uint32_t byteRate = sampleRate * numChannels * bitsPerSample / 8;
  uint8_t blockAlign = numChannels * bitsPerSample / 8;

  // WAV header (44 bytes)
  uint8_t header[44] = {
    'R', 'I', 'F', 'F',
    0, 0, 0, 0,  // <- file size - 8 (filled in later)
    'W', 'A', 'V', 'E',
    'f', 'm', 't', ' ',
    16, 0, 0, 0,  // PCM chunk size
    1, 0,         // Audio format (1 = PCM)
    (uint8_t)(numChannels & 0xff), (uint8_t)(numChannels >> 8),
    (uint8_t)(sampleRate & 0xff), (uint8_t)((sampleRate >> 8) & 0xff),
    (uint8_t)((sampleRate >> 16) & 0xff), (uint8_t)((sampleRate >> 24) & 0xff),
    (uint8_t)(byteRate & 0xff), (uint8_t)((byteRate >> 8) & 0xff),
    (uint8_t)((byteRate >> 16) & 0xff), (uint8_t)((byteRate >> 24) & 0xff),
    blockAlign, 0,
    bitsPerSample, 0,
    'd', 'a', 't', 'a',
    0, 0, 0, 0  // <- data chunk size (filled in later)
  };

  file.write(header, 44);
}

void finalizeWavHeader(File &file, uint32_t dataSize) {
  uint32_t riffSize = dataSize + 36;
  uint8_t riffBytes[4] = {
    (uint8_t)(riffSize & 0xff),
    (uint8_t)((riffSize >> 8) & 0xff),
    (uint8_t)((riffSize >> 16) & 0xff),
    (uint8_t)((riffSize >> 24) & 0xff)
  };
  uint8_t dataBytes[4] = {
    (uint8_t)(dataSize & 0xff),
    (uint8_t)((dataSize >> 8) & 0xff),
    (uint8_t)((dataSize >> 16) & 0xff),
    (uint8_t)((dataSize >> 24) & 0xff)
  };

  if (!file.seek(4)) return;
  file.write(riffBytes, sizeof(riffBytes));
  if (!file.seek(40)) return;
  file.write(dataBytes, sizeof(dataBytes));
  file.seek(44 + dataSize);
}

// REC input monitor into mixer_end in3. Mute while VOL>SPKR is ON (electrical feedback).
// Speaker amp is also forced off while capturing (see applySpkrHardware).
float recInputMonitorGain() {
  if (getSpkrEnabled()) return 0.0f;  // spkrEnabled == speaker ON
  const float maxPlaybackGain = MIX_BUS_HEADROOM * MIX_END_SAMPLES_GAIN;
  if (recMode == 1) {
    return mapf((float)micGain, 0.0f, 63.0f, 0.0f, maxPlaybackGain);
  }
  return mapf((float)lineInLevel, 0.0f, 15.0f, 0.0f, maxPlaybackGain);
}

static int recRamDropRemaining = 0;

void startRecordingRAM() {
  if (isRecording || fastRecordActive || countInPending || countInActive || pendingStartFastRecord) return;
#if TOERN_APP_TUNE
  if (toern_tune::monitorEnabled()) toern_tune::stopSession();
#endif

  if (playSdWav1.isPlaying()) playSdWav1.stop();
  // Drain any stale blocks from queue1 before starting fresh capture
  queue1.end();
  while (queue1.available()) {
    queue1.readBuffer();
    queue1.freeBuffer();
  }
  recTime = 0;
  recWriteIndex = 0;
  // Drop initial ~25ms (5 blocks) while the one-shot WS2812Serial DMA transfer (~15.4ms)
  // finishes and the +5V/+3.3VA rails settle, matching startFastRecord().
  recRamDropRemaining = FAST_DROP_BLOCKS;
  
  // Reset peak recording index for fresh waveform display
  extern int peakRecIndex;
  peakRecIndex = 0;
  
  queue1.begin();  // start filling 128‑sample blocks
  isRecording = true;
  applySpkrHardware();

  setInputMonitorGain(recInputMonitorGain());
}

void flushAudioQueueToRAM2() {
  if (!isRecording) return;
  // each AudioRecordQueue block is 128 samples
  while (queue1.available() && recWriteIndex + 128 <= BUFFER_SAMPLES) {
    auto block = (int16_t *)queue1.readBuffer();
    if (recRamDropRemaining > 0) {
      recRamDropRemaining--;
      queue1.freeBuffer();
      continue;
    }
    memcpy(recBuffer + recWriteIndex, block, 128 * sizeof(int16_t));
    recWriteIndex += 128;
    queue1.freeBuffer();
  }
  // The buffer need not end on a whole audio block.
  if (recWriteIndex + 128 > BUFFER_SAMPLES) {
    stopRecordingRAM(0, 0);
  }
}

void stopRecordingRAM(int fnr, int snr) {
  if (!isRecording) return;
  // Stop the producer first. The drain below also handles a full buffer.
  queue1.end();
  while (queue1.available()) {
    if (recRamDropRemaining > 0) {
      recRamDropRemaining--;
      queue1.readBuffer();
    } else if (recWriteIndex + 128 <= BUFFER_SAMPLES) {
      auto block = (int16_t *)queue1.readBuffer();
      memcpy(recBuffer + recWriteIndex, block, 128 * sizeof(int16_t));
      recWriteIndex += 128;
    } else {
      queue1.readBuffer();
    }
    queue1.freeBuffer();
  }
  isRecording = false;
  applySpkrHardware();

  // Disable audio input monitoring
  setInputMonitorGain(0.0);

  if (recWriteIndex < 128) return;

  // Publish RAM immediately. The archive job owns this voice until verified.
  (void)fnr;
  (void)snr;
  int ch = GLOB.currentChannel;
  if (ch < 1 || ch >= maxFiles) ch = 1;
  // Reload the sample metadata after recording and copy directly into the voice's RAM slot
  extern bool sampleIsLoaded;
  extern bool firstcheck;
  extern CachedSample previewCache;
  extern void beginChannelSampleReload(unsigned int ch);
  extern void endChannelSampleReload(unsigned int ch);
  extern float rateFactor;
  
  sampleIsLoaded = false;  // Force reload of new recording
  firstcheck = true;       // Reset check flag
  previewCache.valid = false;  // Invalidate cache so new recording is loaded

  // Also load the newly recorded buffer directly into sampled[ch] so the voice plays it immediately
  beginChannelSampleReload((unsigned int)ch);
  int16_t *targetBuffer = (int16_t *)sampled[ch];
  int bufferSamples = (int)(sizeof(sampled[ch]) / 2);
  int samplesToCopy = (int)min((size_t)bufferSamples, recWriteIndex);
  if (samplesToCopy > 0) {
    memcpy(targetBuffer, recBuffer, (size_t)samplesToCopy * sizeof(int16_t));
    const int END_PAD_SAMPLES = 1024;
    int pad = min(END_PAD_SAMPLES, bufferSamples - samplesToCopy);
    if (pad > 0) {
      memset(targetBuffer + samplesToCopy, 0, (size_t)pad * sizeof(int16_t));
    }
    int playLen = samplesToCopy + pad;
    loadedSampleRate[ch] = 3;
    loadedSampleLen[ch] = playLen;
    samplerAddSample(ch, 36, targetBuffer, playLen, rateFactor);
    channelDirection[ch] = 1;
  }
  endChannelSampleReload((unsigned int)ch);
  queueVoiceTake(ch, samplesToCopy, false);
}

// --------------------
// Performance voices use samplePolyData directly. No allocation, filesystem
// access or sampler-library registration is needed for the first retrigger.
static void publishOn1Take() {
  toern_audio::StateGuard guard;
  if (!on1QueueStarted) return;
  const unsigned ch = armedFastVoice;
  const size_t frames = queue1.finishCapture();
  on1QueueStarted = false;
  if (!validFastVoice(ch) || ch != fastRecordChannel) return;
  fastRecWriteIndex[ch] = frames;
  samplePolyData[ch] = reinterpret_cast<int16_t *>(sampled[ch]);
  samplePolyFrames[ch] = loadedSampleLen[ch] = frames;
  samplePolyChannels[ch] = 1;
  loadedSampleRate[ch] = 3;
  channelDirection[ch] = 1;
  on1Published = true;
}

// The bank transaction removes only this voice on this page and publishes
// the complete trigger together with the other voices and playback masks.
static bool placeFastRecordTrigger(unsigned channel, unsigned step) {
  if (!maxX || !step || step >= maxlen || !validFastVoice(channel)) return false;
  const unsigned first = step - (step - 1) % maxX;
  const unsigned dest = recChannelClear == toern_rec::Sync ? step : first;
  const unsigned row = channel + 1;
  const Note trigger{(uint8_t)channel, (uint8_t)defaultVelocity, 100, 1, NOTE_MIDI_PITCH_NONE};
  if (note.bank) {
    const StoredNote record = storedFromNote(dest, row, trigger);
    return replacePatternPage(*note.bank, first, maxX, &record, 1, first,
                              channel, channel, subpatternSlot, nullptr);
  }
  if (!note.dense || (note.dense[dest][row].channel && note.dense[dest][row].channel != channel)) return false;
  for (unsigned x = first; x < first + maxX && x < maxlen; ++x)
    for (unsigned y = 1; y <= maxY; ++y)
      if (note.dense[x][y].channel == channel) note.dense[x][y].channel = 0;
  note.dense[dest][row] = trigger;
  updateLastPage();
  return true;
}

void startFastRecord() {
  if (fastRecordActive) return;
  const int ch = armedFastVoice;
  if (!validFastVoice(ch) || isRecording) {
    if (on1QueueStarted) {
      toern_audio::StateGuard guard;
      queue1.finishCapture();
      on1QueueStarted = false;
      applySpkrHardware();
    }
    cancelFastArm();
    return;
  }
  invalidateVoiceSave(ch);
  cancelKitSaveForSampleChange(ch);
  const bool aligned = on1QueueStarted;
#if TOERN_APP_TUNE
  if (toern_tune::monitorEnabled()) toern_tune::stopSession();
#endif

  paintMode = false;
  freshPaint = true;
  unpaintMode = false;
  pressed[3] = false;
  extern bool preventPaintUnpaint;
  preventPaintUnpaint = false;

  if (!toernAppPausesSequencer()) {
    const unsigned step = aligned ? recordingStartBeat : (isNowPlaying ? appRecordStep(beatForUI) : GLOB.x);
    if ((recChannelClear == 1 || recChannelClear == toern_rec::Sync) &&
        !placeFastRecordTrigger(ch, step)) subpatternFailure();
  }
  presentRecordingBorder();
  if (!aligned) {
    queue1.end();
    queue1.clear();
  }
  fastRecordChannel = ch;
  
  // Immediately stop any playing sound on the recording channel
  extern void samplePolyStopAll(int ch);
  if (!aligned) {
    samplePolyStopAll(ch);  // stop all poly readers before we overwrite sampled[ch]
  }
  
  fastRecWriteIndex[ch] = 0;
  // For ON1 mode, don't drop initial audio - we want a perfect loop from beat 1
  // For other modes, drop first ~25ms to avoid noise/click at start (reduced from 200ms)
  if (aligned || SMP_FAST_REC == toern_rec::On1) {
    fastDropRemaining = 0;  // ON1 mode: no drop, capture from beat 1
  } else {
    fastDropRemaining = FAST_DROP_BLOCKS;  // Other modes: drop first ~25ms
  }

  if (!aligned) queue1.begin();
  fastRecordActive = true;
  pendingStartFastRecord = false;
  applySpkrHardware();

  setInputMonitorGain(recInputMonitorGain());

  //Serial.printf("FAST RECORD ▶ ch%u (dropping %d blocks)\n", ch, FAST_DROP_BLOCKS);
}

// --------------------
void flushAudioQueueToRAM() {
  if (fastRecordActive) {
    int ch = fastRecordChannel;
    if (!validFastVoice(ch)) { pendingStopFastRecord = true; return; }
    auto &idx = fastRecWriteIndex[ch];

    // Treat your byte buffer as an int16_t array for cleaner pointer math:
    int16_t *dest = reinterpret_cast<int16_t *>(sampled[ch]);

    // Pull every pending block
    while (queue1.available()) {
      int16_t *block = (int16_t *)queue1.readBuffer();

      if (fastDropRemaining > 0) {
        fastDropRemaining--;
        queue1.freeBuffer();
        continue;
      }

      if (idx >= FASTREC_MAX_SAMPLES) {
        queue1.freeBuffer();
        pendingStopFastRecord = true;
        break;
      }

      size_t room = FASTREC_MAX_SAMPLES - idx;
      size_t n = (room < (size_t)AUDIO_BLOCK_SAMPLES) ? room : (size_t)AUDIO_BLOCK_SAMPLES;
      memcpy(dest + idx, block, n * sizeof(int16_t));
      idx += n;
      queue1.freeBuffer();

      if (idx >= FASTREC_MAX_SAMPLES) {
        pendingStopFastRecord = true;
        break;
      }
    }
    return;  // skip your SD path
  }
}

FLASHMEM void stopFastRecord() {
  if (!fastRecordActive) return;
  if (on1QueueStarted) publishOn1Take();
  pendingStopFastRecord = false;
  // CRITICAL: Disable audio input first to stop new data from entering queue
  setInputMonitorGain(0.0);
  
  int ch = fastRecordChannel;
  if (!validFastVoice(ch)) {
    queue1.end();
    fastRecordActive = recordingBorderArmed = false;
    fastRecordChannel = 0;
    applySpkrHardware();
    return;
  }
  auto &idx = fastRecWriteIndex[ch];
  int16_t *dest = reinterpret_cast<int16_t *>(sampled[ch]);
  
  // Flush all remaining audio data while fastRecordActive is still true
  // Use multiple passes to ensure we capture all data for the final beat
  int flushCount = 0;
  int lastQueueSize = -1;
  int stableCount = 0;
  
  // Continue flushing until queue is empty or no progress is made
  while (fastRecordActive && queue1.available()) {
    int currentQueueSize = queue1.available();
    flushAudioQueueToRAM();
    flushCount++;
    
    // Check if queue size changed (progress made)
    if (currentQueueSize == lastQueueSize) {
      stableCount++;
      // If queue size hasn't changed for 3 passes, likely done
      if (stableCount >= 3) break;
    } else {
      stableCount = 0;
      lastQueueSize = currentQueueSize;
    }
    
    // Safety limit to prevent infinite loops
    if (flushCount >= 100) break;
  }
  
  // Now safe to stop recording
  fastRecordActive = false;
  pendingStopFastRecord = false;
  on1Published = false;
  applySpkrHardware();
  fastRecordChannel = 0;
  recordingBorderArmed = false;
  pendingStartFastRecord = false;
  fastRecWaitRelease = true;
  
  // Flush one more time before ending the queue
  flushAudioQueueToRAM();
  
  queue1.end();
  
  // Final aggressive flush of any remaining data in the queue
  // Continue until queue is completely empty or buffer is full
  flushCount = 0;
  lastQueueSize = -1;
  stableCount = 0;
  
  while (queue1.available() && idx < FASTREC_MAX_SAMPLES) {
    int currentQueueSize = queue1.available();
    int16_t *block = (int16_t *)queue1.readBuffer();
    size_t room = FASTREC_MAX_SAMPLES - idx;
    size_t n = (room < (size_t)AUDIO_BLOCK_SAMPLES) ? room : (size_t)AUDIO_BLOCK_SAMPLES;
    memcpy(dest + idx, block, n * sizeof(int16_t));
    idx += n;
    queue1.freeBuffer();
    flushCount++;
    
    // Check if queue size changed (progress made)
    if (currentQueueSize == lastQueueSize) {
      stableCount++;
      // If queue size hasn't changed for 3 passes, likely done
      if (stableCount >= 3) break;
    } else {
      stableCount = 0;
      lastQueueSize = currentQueueSize;
    }
    
    // Safety limit to prevent infinite loops
    if (flushCount >= 100) break;
  }

  // Capture and its final queued samples are finished. Present the released
  // state before any blocking WAV/SP0 writes, with no LED traffic in capture.
  extern void presentRecordingStopped();
  presentRecordingStopped();
  
  // Reset recording start beat tracking
  recordingStartBeat = 0;
  
  // Reset absolute beat counter
  extern volatile unsigned int recordingBeatCount;
  recordingBeatCount = 0;
  
  loadedSampleLen[ch] = idx;
  loadedSampleRate[ch] = 3;

  // Register before persistence. Keep the already-triggered poly readers live.
  // Performance triggers use the published slot directly, so library allocation
  // can run with the audio IRQ enabled.
  _samplers[ch].removeAllSamples();
  _samplers[ch].addSample(36, dest, idx, 1);
  {
    toern_audio::StateGuard guard;
    samplePolyData[ch] = dest;
    samplePolyFrames[ch] = idx;
    samplePolyChannels[ch] = 1;
    channelDirection[ch] = 1;
    applySampleEnvelopeParams(ch);
  }

  if (idx >= 128) queueVoiceTake(ch, idx, true);
}

#if TOERN_APP_FIREWORK
#include "apps/firework/firework_chop.h"

// Scratch capture for FIREWORK. The take lands in the preview slot, then the
// silence chop writes each onset onto voices 1-8.
static bool scratchChopActive = false;
static bool scratchChopReady = false;
static uint32_t scratchChopFrames = 0;
static int scratchChopDrop = 0;

bool scratchChopRecordActive() {
  return scratchChopActive;
}

uint32_t scratchChopRecordLimit() {
  return (uint32_t)(FASTREC_MAX_SAMPLES / 2);
}

bool scratchChopRecordReady() {
  return scratchChopReady;
}

uint32_t scratchChopRecordFrames() {
  return scratchChopFrames;
}

static void drainScratchChopQueue() {
  if (!scratchChopActive) return;
  int16_t *dest = reinterpret_cast<int16_t *>(sampled[0]);
  while (queue1.available()) {
    int16_t *block = (int16_t *)queue1.readBuffer();
    if (scratchChopDrop > 0) {
      scratchChopDrop--;
      queue1.freeBuffer();
      continue;
    }
    if (scratchChopFrames >= scratchChopRecordLimit()) {
      queue1.freeBuffer();
      break;
    }
    size_t room = scratchChopRecordLimit() - scratchChopFrames;
    size_t n = room < (size_t)AUDIO_BLOCK_SAMPLES ? room : (size_t)AUDIO_BLOCK_SAMPLES;
    memcpy(dest + scratchChopFrames, block, n * sizeof(int16_t));
    scratchChopFrames += (uint32_t)n;
    queue1.freeBuffer();
  }
}

static void finishScratchChopCapture(bool keep) {
  if (!scratchChopActive) return;
  setInputMonitorGain(0.0);
  drainScratchChopQueue();
  queue1.end();
  while (queue1.available()) {
    queue1.readBuffer();
    queue1.freeBuffer();
  }
  scratchChopActive = false;
  applySpkrHardware();
  scratchChopReady = keep && scratchChopFrames >= 128;
  if (!scratchChopReady) scratchChopFrames = 0;
}

bool startScratchChopRecord() {
  if (scratchChopActive || scratchChopReady || isRecording || fastRecordActive ||
      pendingStartFastRecord || countInActive || countInPending) return false;
  for (unsigned ch = 1; ch < maxFiles; ++ch) {
    if (voiceSaving(ch)) return false;
  }
#if TOERN_APP_TUNE
  if (toern_tune::monitorEnabled()) toern_tune::stopSession();
#endif
  if (playSdWav1.isPlaying()) playSdWav1.stop();
  stopSdPreviewIfPlaying();
  // The take must stay silent apart from the input. Stop voices and keep the
  // monitor off so firework hits, tails and the speaker cannot leak in.
  extern void samplePolyStopAll(int ch);
  for (int ch = 1; ch <= 8; ++ch) samplePolyStopAll(ch);
  beginChannelSampleReload(0);
  queue1.end();
  queue1.clear();
  while (queue1.available()) {
    queue1.readBuffer();
    queue1.freeBuffer();
  }
  scratchChopFrames = 0;
  scratchChopDrop = FAST_DROP_BLOCKS;
  scratchChopReady = false;
  queue1.begin();
  scratchChopActive = true;
  applySpkrHardware();
  setInputMonitorGain(0.0);
  endChannelSampleReload(0);
  return true;
}

void stopScratchChopRecord() {
  finishScratchChopCapture(true);
}

void cancelScratchChopRecord() {
  finishScratchChopCapture(false);
  scratchChopReady = false;
  scratchChopFrames = 0;
}

void serviceScratchChopRecord() {
  if (!scratchChopActive) return;
  drainScratchChopQueue();
  if (scratchChopFrames >= scratchChopRecordLimit()) finishScratchChopCapture(true);
}

void clearScratchChopReady() {
  scratchChopReady = false;
}

int chopScratchRecordToVoices() {
  if (!scratchChopReady) return 0;
  const int16_t *source = reinterpret_cast<const int16_t *>(sampled[0]);
  FireworkSlice slices[8];
  const int count = fireworkChopSilence(source, scratchChopFrames, slices, 8);
  scratchChopReady = false;
  if (count <= 0) {
    scratchChopFrames = 0;
    return 0;
  }

  const uint32_t slotFrames = (uint32_t)(sizeof(sampled[0]) / sizeof(int16_t));
  for (int i = 0; i < count; ++i) {
    const unsigned ch = (unsigned)(i + 1);
    uint32_t frames = slices[i].frames;
    if (slices[i].start >= scratchChopFrames) continue;
    if (slices[i].start + frames > scratchChopFrames) frames = scratchChopFrames - slices[i].start;
    if (frames > slotFrames) frames = slotFrames;
    if (frames < 128) continue;
    beginChannelSampleReload(ch);
    int16_t *dest = reinterpret_cast<int16_t *>(sampled[ch]);
    memcpy(dest, source + slices[i].start, (size_t)frames * sizeof(int16_t));
    const uint32_t pad = slotFrames - frames < 1024 ? slotFrames - frames : 1024;
    if (pad) memset(dest + frames, 0, (size_t)pad * sizeof(int16_t));
    const uint32_t playLen = frames + pad;
    SampleRate[ch] = 3;
    loadedSampleRate[ch] = 3;
    loadedSampleLen[ch] = playLen;
    channelDirection[ch] = 1;
    samplerAddSample((int)ch, 36, dest, playLen, 1);
    endChannelSampleReload(ch);
    queueVoiceTake(ch, frames, true);
  }
  scratchChopFrames = 0;
  return count;
}
#endif
