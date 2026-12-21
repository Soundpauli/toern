#pragma once

// Included by the sketch after audio, grid and MIDI timing are defined.
namespace toern_scribe {

bool inputAvailable() {
#if TOERN_APP_TUNE
    if (toern_tune::monitorEnabled()) return false;
#endif
    return !isRecording && !fastRecordActive;
}

int currentVoice() {
    const int voice = GLOB.currentChannel;
    return (voice >= 1 && voice <= 8) || voice == 11 || voice == 13 || voice == 14 ? voice : 0;
}

const void *currentGrid() { return appEditableGrid(); }

void setListening(bool enabled) {
    toern_audio::StateGuard guard;
    scribeCapture.listen(enabled);
}

bool takeInput(InputBlock &block) { return scribeCapture.take(block); }

FLASHMEM void writeNotes(const void *grid, int voice, const uint8_t *pitches, unsigned count, uint32_t onset, bool overwrite) {
    if (voice <= 0 || !isNowPlaying || isChildVoiceDisabled(voice) || !inputAvailable()) return;
    toern_audio::StateGuard guard;
    if (!isNowPlaying || voice != currentVoice() || grid != currentGrid()) return;
    const auto globalStep = scribeClock.nearest(onset, beat, sequencerRecordStepDurationUs);
    if (!globalStep) return;
    unsigned step = appRecordStep(globalStep);
    if (voiceMode && !songModeActive && !childLockEnabled && !appPerformanceActive() && maxX > 0) {
        const unsigned page = voicePageFor(voice, (globalStep - 1) / maxX + 1);
        step = (page - 1) * maxX + (globalStep - 1) % maxX + 1;
    }
    if (step < 1 || step >= maxlen) return;
    count = std::min(count, 3u);
    auto *cells = appEditableGrid()[step];
    uint16_t occupied = 0;
    for (unsigned row = 1; row <= 15; ++row) {
        if (cells[row].channel && (!overwrite || cells[row].channel != voice)) occupied |= 1u << row;
    }
    uint16_t reserved = 0;
    uint8_t rows[3]{};
    bool any = false;
    for (unsigned i = 0; i < count; ++i) {
        int row = midiPitchToGridRow(voice, pitches[i]);
        if (occupied & (1u << row)) continue;
        if (reserved & (1u << row)) {
            const int alternate = row <= 3 ? row + 12 : row - 12;
            if (alternate < 1 || alternate > 15 || ((occupied | reserved) & (1u << alternate))) continue;
            row = alternate;
        }
        reserved |= 1u << row;
        rows[i] = row;
        any = true;
    }
    if (!any) return;
    if (overwrite) {
        for (unsigned row = 1; row <= 15; ++row)
            if (cells[row].channel == voice) cells[row] = Note{};
    }
    for (unsigned i = 0; i < count; ++i) {
        const unsigned row = rows[i];
        if (!row) continue;
        Note &cell = cells[row];
        cell.channel = voice;
        cell.velocity = defaultVelocity;
        cell.probability = 100;
        cell.condition = 1;
        cell.midiPitch = pitches[i];
        extendLastPageForLiveNote(voice, row, step);
    }
}
}
