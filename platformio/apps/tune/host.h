#pragma once

// Included by the firmware sketch after the codec and monitor graph are defined.
namespace toern_tune {
static volatile int selectedGuide = 0;
static InputSource activeInput = InputSource::Mic;

static bool guideCell(const Note &cell, int voice) {
  return cell.channel == voice && cell.condition != NOTE_CONDITION_FILL;
}

int gridVoice() {
  const Note &cell = appEditableGrid()[constrain(GLOB.x, 1u, MAX_STEPS)]
                                     [constrain(GLOB.y, 1u, (unsigned)maxY)];
  if (cell.channel && cell.condition != NOTE_CONDITION_FILL) return cell.channel;
  return GLOB.currentChannel;
}

static int stoppedGuideNote(int voice) {
  if (voice <= 0 || maxX == 0 || isChildVoiceDisabled(voice)) return -1;
  const auto grid = appEditableGrid();
  const unsigned cursor = constrain(GLOB.x, 1u, MAX_STEPS);
  const unsigned row = constrain(GLOB.y, 1u, (unsigned)maxY);
  if (guideCell(grid[cursor][row], voice)) return tuneMidiForGridNote(grid[cursor][row], row);

  const unsigned start = (cursor - 1) / maxX * maxX + 1;
  const unsigned end = std::min(start + maxX - 1, MAX_STEPS);
  for (unsigned step = start; step <= end; ++step) {
    for (unsigned y = 1; y <= (unsigned)maxY; ++y) {
      if (guideCell(grid[step][y], voice)) return tuneMidiForGridNote(grid[step][y], y);
    }
  }
  return -1;
}

void selectGuide(int voice) {
  if (voice == selectedGuide) return;
  toern_audio::StateGuard guard;
  selectedGuide = voice;
  tuneMonitor.setGuideNote(isNowPlaying ? -1 : stoppedGuideNote(voice));
}
int guideVoice() { return selectedGuide; }
void setGuideNote(int midi) { tuneMonitor.setGuideNote(midi); }
void configure(int octaves, unsigned speed, unsigned amount) {
  toern_audio::StateGuard guard;
  tuneMonitor.configure(octaves, speed, amount);
}
Status status() {
  toern_audio::StateGuard guard;
  return tuneMonitor.status();
}
bool monitorEnabled() { return tuneMonitor.active(); }

FLASHMEM bool setMonitor(bool enabled, InputSource source) {
  const bool wasActive = tuneMonitor.active();
  if ((!enabled && !wasActive) || (enabled && wasActive && source == activeInput)) return true;
  if (enabled) {
    if (isRecording || fastRecordActive) return false;
    if (wasActive) {
      toern_audio::StateGuard guard;
      mixer_end.gain(3, 0.0f);
    }
    activeInput = source;
    const bool mic = source == InputSource::Mic;
    sgtl5000_1.inputSelect(mic ? AUDIO_INPUT_MIC : AUDIO_INPUT_LINEIN);
    sgtl5000_1.micGain(mic ? micGain : 0);
    if (!mic) sgtl5000_1.lineInLevel(lineInLevel);
  }
  {
    toern_audio::StateGuard guard;
    tuneMonitor.setActive(enabled);
    mixer_end.gain(3, enabled ? 0.65f : normalInputMonitorGain);
  }
  applySpkrHardware();
  if (!enabled) {
    sgtl5000_1.inputSelect(recInput);
    sgtl5000_1.micGain(recInput == AUDIO_INPUT_MIC ? micGain : 0);
    if (recInput == AUDIO_INPUT_LINEIN) sgtl5000_1.lineInLevel(lineInLevel);
  }
  return true;
}

void stopSession() {
  setMonitor(false, activeInput);
  selectGuide(0);
}
}
