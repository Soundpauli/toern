#if TOERN_FIELD_DEBUG
ToernFieldDebug fieldDebug;

static uint32_t fieldDebugAgeUs(uint32_t lastUs) {
  if (!lastUs) return 0;
  return (uint32_t)micros() - lastUs;
}

FLASHMEM void printFieldPerf() {
  extern int clockMode;
  extern bool pendingStartOnBar;
  extern bool getAnalogExtClock();
  extern uint8_t getAnalogInPpqn();
  extern uint8_t getAnalogInHoldMs();
  extern uint32_t getAnalogClockPeriodUs();
  extern unsigned long effectiveTransportRecvDelayMs();
  extern uint32_t toernI2cErrors(), toernI2cSkipped(), toernI2cMaxUs(), toernI2cRecoveries();
  extern bool toernFnHeld();
  extern bool toernNeoSliderAnyPresent();
  extern uint8_t toernNeoSliderPresentMask();
  extern Mode filterMode;
  const uint32_t nowMs = millis();
  const bool modulr = exttouch;
  Serial.printf("CONFIG {\"ok\":true,\"schema\":\"toern-field-debug/1\",\"firmware\":\"%s\",\"commit\":\"%s\",",
                VERSION, TOERN_BUILD_COMMIT);
  Serial.printf("\"exttouch\":%u,\"i2c_hz\":%u,\"faders\":%u,\"fader_mask\":%u,",
                unsigned(exttouch), exttouch ? 25000u : 100000u, unsigned(toernNeoSliderAnyPresent()),
                unsigned(toernNeoSliderPresentMask()));
  Serial.printf("\"clock_mode\":%d,\"analog_ext\":%s,\"ppqn\":%u,\"hold_ms\":%u,\"period_us\":%lu,\"syc_recv_ms\":%lu,",
                clockMode, getAnalogExtClock() ? "true" : "false",
                unsigned(getAnalogInPpqn()), unsigned(getAnalogInHoldMs()),
                (unsigned long)getAnalogClockPeriodUs(),
                (unsigned long)effectiveTransportRecvDelayMs());
  // Print bpm as tenths so the JSON value is always present.
  const int bpmTenths = (int)lroundf(SMP.bpm * 10.0f);
  const int bpmWhole = bpmTenths / 10;
  int bpmFrac = bpmTenths % 10;
  if (bpmFrac < 0) bpmFrac = -bpmFrac;
  Serial.printf("\"bpm\":%d.%d,\"playing\":%s,\"pending_start\":%s,\"beat\":%u,",
                bpmWhole, bpmFrac, isNowPlaying ? "true" : "false",
                pendingStartOnBar ? "true" : "false", unsigned(beat));
  Serial.printf("\"mode\":\"%s\",\"filter\":%s,\"fn_held\":%s,\"fn_down\":%s,",
                currentMode && currentMode->name ? currentMode->name : "",
                currentMode == &filterMode ? "true" : "false",
                toernFnHeld() ? "true" : "false",
                modulr ? (digitalReadFast(BUTTON_D) == LOW ? "true" : "false")
                       : (readDebouncedTouch(4) ? "true" : "false"));
  Serial.printf("\"analog\":{\"pulses\":%lu,\"missed_edges\":%lu,\"queue_drops\":%lu,\"isr_max_us\":%lu,\"steps\":%lu},",
                (unsigned long)fieldDebug.analogPulses, (unsigned long)fieldDebug.analogMissedEdges,
                (unsigned long)fieldDebug.analogQueueDrops, (unsigned long)fieldDebug.analogIsrMaxUs,
                (unsigned long)fieldDebug.analogSteps);
  Serial.printf("\"i2c\":{\"errors\":%lu,\"skipped\":%lu,\"max_us\":%lu,\"recoveries\":%lu,\"encoder_poll_max_us\":%lu},",
                (unsigned long)toernI2cErrors(), (unsigned long)toernI2cSkipped(),
                (unsigned long)toernI2cMaxUs(), (unsigned long)toernI2cRecoveries(),
                (unsigned long)fieldDebug.encoderPollMaxUs);
  Serial.printf("\"loop\":{\"max_us\":%lu,\"stalls\":%lu,\"last_stall_us\":%lu,\"last_stall_stage\":\"%s\",\"stage_max_us\":{",
                (unsigned long)loopTiming.loopMaximum, (unsigned long)loopTiming.stalls,
                (unsigned long)loopTiming.lastStallUs, ToernLoopTiming::name(loopTiming.lastStallStage));
  for (unsigned i = 0; i < ToernLoopTiming::Count; ++i) {
    Serial.printf("%s\"%s\":%lu", i ? "," : "", ToernLoopTiming::name((ToernLoopTiming::Stage)i),
                  (unsigned long)loopTiming.maximum[i]);
  }
  Serial.print("}},");
  Serial.printf("\"autosave\":{\"busy\":%s,\"max_us\":%lu},",
                fieldDebug.autosaveBusy ? "true" : "false",
                (unsigned long)fieldDebug.autosaveMaxUs);
  Serial.printf("\"pause\":{\"calls\":%lu,\"enc3_press_ms\":%lu,\"enc3_short\":%lu,\"enc3_long\":%lu},",
                (unsigned long)fieldDebug.pauseCalls, (unsigned long)fieldDebug.enc3PressMs,
                (unsigned long)fieldDebug.enc3Short, (unsigned long)fieldDebug.enc3Long);
  Serial.print("\"touch\":[");
  for (uint8_t i = 0; i < 5; ++i) {
    Serial.printf("%s{\"value\":%u,\"count\":%lu}", i ? "," : "",
                  unsigned(fieldDebug.touch[i]), (unsigned long)fieldDebug.touchCount[i]);
  }
  Serial.print("],\"encoder\":[");
  for (uint8_t i = 0; i < 4; ++i) {
    Serial.printf("%s{\"turn\":%d,\"press\":%u,\"moves\":%lu,\"presses\":%lu}", i ? "," : "",
                  (int)fieldDebug.encoderTurn[i], unsigned(fieldDebug.encoderPress[i]),
                  (unsigned long)fieldDebug.encoderMoves[i], (unsigned long)fieldDebug.encoderPresses[i]);
  }
  Serial.print("],\"clock_io\":{");
  Serial.printf("\"rx_overruns\":%lu,\"max_queue_age_us\":%lu,",
                (unsigned long)toern_midi::rxOverruns, (unsigned long)toern_midi::maxQueueAgeUs);
  Serial.printf("\"in_analog\":%lu,\"in_analog_age_us\":%lu,\"in_analog_period_us\":%lu,",
                (unsigned long)fieldDebug.analogPulses,
                (unsigned long)fieldDebugAgeUs(fieldDebug.clockInAnalogLastUs),
                (unsigned long)fieldDebug.clockInAnalogPeriodUs);
  Serial.printf("\"in_midi\":%lu,\"in_midi_age_us\":%lu,\"in_midi_period_us\":%lu,",
                (unsigned long)fieldDebug.clockInMidi,
                (unsigned long)fieldDebugAgeUs(fieldDebug.clockInMidiLastUs),
                (unsigned long)fieldDebug.clockInMidiPeriodUs);
  Serial.printf("\"out_midi\":%lu,\"out_midi_age_us\":%lu,\"out_midi_period_us\":%lu,",
                (unsigned long)fieldDebug.clockOutMidi,
                (unsigned long)fieldDebugAgeUs(fieldDebug.clockOutMidiLastUs),
                (unsigned long)fieldDebug.clockOutMidiPeriodUs);
  Serial.printf("\"out_analog\":%lu,\"out_analog_age_us\":%lu,\"out_analog_period_us\":%lu},",
                (unsigned long)fieldDebug.clockOutAnalog,
                (unsigned long)fieldDebugAgeUs(fieldDebug.clockOutAnalogLastUs),
                (unsigned long)fieldDebug.clockOutAnalogPeriodUs);
  Serial.print("\"fader\":[");
  for (uint8_t i = 0; i < 4; ++i) {
    const uint32_t age = (!modulr || !fieldDebug.faderLastOkMs[i]) ? 0 : (nowMs - fieldDebug.faderLastOkMs[i]);
    Serial.printf("%s{\"used\":%s,\"ok\":%lu,\"fail\":%lu,\"raw\":%u,\"pos\":%u,\"vol\":%d,\"age_ms\":%lu}",
                  i ? "," : "", modulr ? "true" : "false",
                  (unsigned long)fieldDebug.faderOk[i], (unsigned long)fieldDebug.faderFail[i],
                  unsigned(fieldDebug.faderRaw[i]), unsigned(fieldDebug.faderPos[i]),
                  (int)fieldDebug.faderVol[i], (unsigned long)age);
  }
  Serial.printf("],\"cpu_bp\":%u,\"audio_blocks\":%u}\n",
                (unsigned)lroundf(AudioProcessorUsage() * 100.0f),
                unsigned(AudioMemoryUsage()));
}
#endif
