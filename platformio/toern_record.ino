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
  if (isRecording) return;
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

  // open WAV on SD (next free rec_XX.wav in the dedicated samples/recs folder)
  (void)fnr;
  (void)snr;
  char path[160];
  char tmpName[65];
  generateNextNumericName(0, tmpName, sizeof(tmpName));
  int ch = GLOB.currentChannel;
  if (ch < 1 || ch >= maxFiles) ch = 1;
  // Recorded files always go into samples/recs (created on demand).
  if (!SD.exists("samples")) SD.mkdir("samples");
  if (!SD.exists("samples/recs")) SD.mkdir("samples/recs");
  snprintf(path, sizeof(path), "samples/recs/%s", tmpName);
  if (SD.exists(path)) SD.remove(path);
  File f = SD.open(path, O_WRONLY | O_CREAT | O_TRUNC);
  if (!f) { return; }
  // write 44‑byte WAV header for 16‑bit/mono/44 100 Hz
  writeWavHeader(f, AUDIO_SAMPLE_RATE_EXACT, 16, 1);
  // write all your samples in one chunk
  f.write((uint8_t *)recBuffer, recWriteIndex * sizeof(int16_t));
  finalizeWavHeader(f, recWriteIndex * sizeof(int16_t));

  f.close();

  sampleBrowserInvalidate();
  snprintf(SMP.samplePathRel[ch], 128, "recs/%s", tmpName);
  extern void invalidateShowWaveBrowserSync();
  invalidateShowWaveBrowserSync();
  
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
}

// --------------------
void startFastRecord() {
  if (fastRecordActive) return;
#if TOERN_APP_TUNE
  if (toern_tune::monitorEnabled()) toern_tune::stopSession();
#endif

  // Handle different recording modes based on recChannelClear
  if (!toernAppPausesSequencer() && (recChannelClear == 1 || recChannelClear == 3)) {
    // ON / ON1: Clear all existing notes of channel, then add triggers/notes
    clearAllNotesOfChannel();
  }
  // OFF mode (recChannelClear == 0): Add triggers/notes as soon as recording starts
  // FIX mode (recChannelClear == 2): Don't manipulate any notes - just record

   paintMode = false;
            freshPaint = true;
            unpaintMode = false;
            pressed[3] = false;
            
            // Reset paint/unpaint prevention flag when starting fast record
            extern bool preventPaintUnpaint;
            preventPaintUnpaint = false;
            
  // Only add triggers/notes if not in FIX mode
  if (!toernAppPausesSequencer() && recChannelClear != 2) {
    note[beat][GLOB.currentChannel+1].channel = GLOB.currentChannel;
    note[beat][GLOB.currentChannel+1].velocity = defaultVelocity;
    note[beat][GLOB.currentChannel+1].probability = 100;
    note[beat][GLOB.currentChannel+1].condition = 1;
    note[beat][GLOB.currentChannel+1].midiPitch = NOTE_MIDI_PITCH_NONE;
  }
            
  // 1) Stop & clear any queued audio so old data never sneaks in
  queue1.end();
  while (queue1.available()) {
    queue1.readBuffer();
    queue1.freeBuffer();
  }

  // 2) Reset our write index and drop counter
  int ch = GLOB.currentChannel;
  fastRecordChannel = (uint8_t)constrain(ch, 0, 255);
  
  // Immediately stop any playing sound on the recording channel
  extern void samplePolyStopAll(int ch);
  if (ch >= 0 && ch <= 8) {
    samplePolyStopAll(ch);  // stop all poly readers before we overwrite sampled[ch]
  }
  
  fastRecWriteIndex[ch] = 0;
  // For ON1 mode, don't drop initial audio - we want a perfect loop from beat 1
  // For other modes, drop first ~25ms to avoid noise/click at start (reduced from 200ms)
  if (recChannelClear == 3) {
    fastDropRemaining = 0;  // ON1 mode: no drop, capture from beat 1
  } else {
    fastDropRemaining = FAST_DROP_BLOCKS;  // Other modes: drop first ~25ms
  }

  // 3) Restart recording queue
  queue1.begin();
  fastRecordActive = true;
  applySpkrHardware();

  // Red border is armed + shown from main loop before this runs.
  // Do not FastLED.show() here — ON1 starts from the playNote ISR.
  
  setInputMonitorGain(recInputMonitorGain());

  //Serial.printf("FAST RECORD ▶ ch%u (dropping %d blocks)\n", ch, FAST_DROP_BLOCKS);
}

// --------------------
void flushAudioQueueToRAM() {
  if (fastRecordActive) {
    int ch = fastRecordChannel;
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
  // CRITICAL: Disable audio input first to stop new data from entering queue
  setInputMonitorGain(0.0);
  
  int ch = fastRecordChannel;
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
  
  // Save recording start beat before resetting (needed for ON1 mode note placement)
  unsigned int savedStartBeat = recordingStartBeat;
  
  // Reset recording start beat tracking
  recordingStartBeat = 0;
  
  // Reset absolute beat counter
  extern unsigned int recordingBeatCount;
  recordingBeatCount = 0;
  
  loadedSampleLen[ch] = idx;
  loadedSampleRate[ch] = 3;

  // Also publish under samples/recs/ so SET_WAV (SMP) can browse/trim/edit the take,
  // matching stopRecordingRAM(). SP0 copy below keeps the live pack slot in sync.
  if (ch >= 1 && ch < maxFiles && idx >= 128) {
    extern size_t sdIoChunkSize();
    extern void sdIoYield();
    extern void sdIoBeginAudioSafe();
    extern void sdIoEndAudioSafe();
    char path[160];
    char tmpName[65];
    generateNextNumericName(0, tmpName, sizeof(tmpName));
    if (!SD.exists("samples")) SD.mkdir("samples");
    if (!SD.exists("samples/recs")) SD.mkdir("samples/recs");
    snprintf(path, sizeof(path), "samples/recs/%s", tmpName);
    if (SD.exists(path)) SD.remove(path);
    sdIoBeginAudioSafe();
    File f = SD.open(path, O_WRONLY | O_CREAT | O_TRUNC);
    if (f) {
      writeWavHeader(f, AUDIO_SAMPLE_RATE_EXACT, 16, 1);
      const size_t CHUNK = sdIoChunkSize();
      uint8_t *dataPtr = reinterpret_cast<uint8_t *>(sampled[ch]);
      uint32_t dataBytes = (uint32_t)idx * sizeof(int16_t);
      for (uint32_t offset = 0; offset < dataBytes; offset += CHUNK) {
        size_t n = min(CHUNK, (size_t)(dataBytes - offset));
        f.write(dataPtr + offset, n);
        sdIoYield();
      }
      finalizeWavHeader(f, dataBytes);
      f.close();
      sampleBrowserInvalidate();
      snprintf(SMP.samplePathRel[ch], 128, "recs/%s", tmpName);
      SMP.samplePathRel[ch][127] = 0;
      GLOB.seek = 0;
      GLOB.seekEnd = 100;
      extern void invalidateShowWaveBrowserSync();
      invalidateShowWaveBrowserSync();
      extern CachedSample previewCache;
      previewCache.valid = false;
      extern bool sampleIsLoaded;
      extern bool firstcheck;
      sampleIsLoaded = false;
      firstcheck = true;
    }
    sdIoEndAudioSafe();
  }
  
  // Auto-save recorded sample to samplepack 0 (deferred while sequencer is playing)
  copySampleToSamplepack0(ch);
  saveSp0StateToEEPROM();
  
  // Now load into sampler (do this after saves to minimize interruption)
  samplerRemoveSamples(ch);
  samplerAddSample(ch,
    36,                            // MIDI note #
    (int16_t*)sampled[ch],         // reinterpret bytes → int16_t
    idx,                           // sample-count
    rateFactor
  );
  channelDirection[ch] = 1;
  
  // For ON1 mode: Set note at x=1 after recording and copy are complete
  if (!toernAppPausesSequencer() && recChannelClear == 3 && savedStartBeat > 0) {
    // Find the next x=1 position (beat 1 in the next bar)
    // Since recording stopped at maxX, the next x=1 is at the start of the next bar
    unsigned int nextBeat1 = ((savedStartBeat - 1) / maxX + 1) * maxX + 1;
    // Set note at x=1
    note[nextBeat1][ch+1].channel = ch;
    note[nextBeat1][ch+1].velocity = defaultVelocity;
    note[nextBeat1][ch+1].probability = 100;
    note[nextBeat1][ch+1].condition = 1;
    note[nextBeat1][ch+1].midiPitch = NOTE_MIDI_PITCH_NONE;
  }
  
  // give back your knob color + preview
 // Encoder[0].writeRGBCode(CRGBToUint32(col[ch]));
 // samplerNoteEvent(ch, 36, defaultVelocity, true, false);
  //Serial.printf("◀ FASTREC ch%u, %u samples\n", ch, (unsigned)idx);

}

