#pragma once

// Included by the firmware sketch after the codec and monitor graph are defined.
namespace toern_tune {
static volatile int selectedGuide = 0;

void selectGuide(int voice) {
  if (voice == selectedGuide) return;
  toern_audio::StateGuard guard;
  selectedGuide = voice;
  tuneMonitor.setRoot(-1);
}
int guideVoice() { return selectedGuide; }
void setGuideNote(int midi) { tuneMonitor.setRoot(midi); }
void configure(Scale scale, unsigned speed, unsigned amount) {
  toern_audio::StateGuard guard;
  tuneMonitor.configure(scale, speed, amount);
}
Status status() {
  toern_audio::StateGuard guard;
  return tuneMonitor.status();
}
FLASHMEM bool setMonitor(bool enabled) {
  if (enabled == tuneMonitor.active()) return true;
  if (enabled) {
    if (isRecording || fastRecordActive) return false;
    sgtl5000_1.inputSelect(AUDIO_INPUT_MIC);
    sgtl5000_1.micGain(micGain);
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
  }
  return true;
}
}
