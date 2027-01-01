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

const void *currentGrid() {
    NoteGridView grid = appEditableGrid();
    return grid.dense ? (const void *)grid.dense : (const void *)grid.bank;
}

void setListening(bool enabled) {
    toern_audio::StateGuard guard;
    scribeCapture.listen(enabled);
}

bool takeInput(InputBlock &block) { return scribeCapture.take(block); }

// A forward-quantized cell may already exist when the next tick reads it.
// Expire the skip after exactly one tick, even if the page or grid changes.
struct PendingAttack {
    const void *cell;
    int voice;
    uint8_t pitch;
};
static PendingAttack pending[16]{};
static uint16_t pendingRows;
bool skipAttack(const void *cell, unsigned row, int voice, uint8_t pitch) {
    if (row > 15 || !(pendingRows & (1u << row))) return false;
    const auto &entry = pending[row];
    return (entry.cell == nullptr || entry.cell == cell) && entry.voice == voice && entry.pitch == pitch;
}
void endStep() { pendingRows = 0; }

struct HeldNote {
    unsigned step;
    uint8_t pitch;
};
static HeldNote held[16]{};
static uint16_t heldRows;
void releaseNotes() { heldRows = 0; }

static unsigned gridStep(int voice, unsigned globalStep) {
    if (!globalStep) return 0;
    unsigned step = appRecordStep(globalStep);
    if (voiceMode && !songModeActive && !childLockEnabled && !appPerformanceActive() && maxX > 0) {
        const unsigned page = voicePageFor(voice, (globalStep - 1) / maxX + 1);
        step = (page - 1) * maxX + (globalStep - 1) % maxX + 1;
    }
    return step;
}

// Only extend attacks SCRIBE actually placed. Wait for pitch evidence beyond
// the boundary, then add a glide after the sequencer has read that column.
FLASHMEM void sustainNotes(const void *grid, int voice, const uint8_t *pitches, unsigned count,
                           uint32_t through, bool overwrite) {
    if (!heldRows) return;
    toern_audio::StateGuard guard;
    if (!isNowPlaying || grid != currentGrid() || voice != currentVoice() ||
        synthMidiArpEnabled(voice) || isChildVoiceDisabled(voice)) {
        releaseNotes();
        return;
    }
    const unsigned step = gridStep(voice, sequencerRecordBeat);
    const unsigned previous = gridStep(voice, sequencerPreviousRecordBeat);
    if (!step || step >= maxlen || !previous || previous >= maxlen) return;
    auto cells = appEditableGrid();
    for (unsigned row = 1; row <= 15; ++row) {
        const unsigned bit = 1u << row;
        if (!(heldRows & bit)) continue;
        auto &key = held[row];
        if (std::find(pitches, pitches + count, key.pitch) == pitches + count) {
            heldRows &= ~bit;
            continue;
        }
        if (key.step == step || int32_t(through - sequencerRecordStepStartedUs) < 0) continue;
        if (key.step != previous) continue;
        const Note from = cells[previous][row];
        Note to = cells[step][row];
        if (from.channel != voice || from.midiPitch != key.pitch ||
            (to.channel && (!overwrite || to.channel != voice ||
                            (to.midiPitch == key.pitch && to.condition == 1)))) {
            heldRows &= ~bit;
            continue;
        }
        to = from;
        to.condition = NOTE_CONDITION_GLIDE;
        cells[step][row] = to;
        key.step = step;
        extendLastPageForLiveNote(voice, row, step);
    }
}

FLASHMEM void writeNotes(const void *grid, int voice, const uint8_t *pitches, unsigned count, uint32_t onset, bool overwrite) {
    if (voice <= 0 || !isNowPlaying || isChildVoiceDisabled(voice) || !inputAvailable()) return;
    toern_audio::StateGuard guard;
    if (!isNowPlaying || voice != currentVoice() || grid != currentGrid()) return;
    const auto globalStep = scribeClock.nearest(onset, beat, sequencerRecordStepDurationUs);
    if (!globalStep) return;
    const unsigned step = gridStep(voice, globalStep);
    if (step < 1 || step >= maxlen) return;
    count = std::min(count, 3u);
    auto cells = appEditableGrid()[step];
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
        Note cell{};
        cell.channel = voice;
        cell.velocity = defaultVelocity;
        cell.probability = 100;
        cell.condition = 1;
        cell.midiPitch = pitches[i];
        cells[row] = cell;
        if (globalStep == beat) {
            pending[row] = {nullptr, voice, pitches[i]};
            pendingRows |= 1u << row;
        }
        if ((voice == 11 || voice == 13 || voice == 14) && !synthMidiArpEnabled(voice)) {
            held[row] = {step, pitches[i]};
            heldRows |= 1u << row;
        }
        extendLastPageForLiveNote(voice, row, step);
    }
}
}
