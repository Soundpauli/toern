"""Check field-debug counters and the CONFIG PERF command surface."""
from pathlib import Path
import json
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
header = (root / 'platformio/src/toern_field_debug.h').read_text()
settings = (root / 'platformio/toern_settings_serial.ino').read_text()
printer = (root / 'platformio/toern_field_debug.ino').read_text()
midi = (root / 'platformio/toern_midi.ino').read_text()
ino = (root / 'platformio/toern.ino').read_text()
touch = (root / 'platformio/toern_touch_input.ino').read_text()

assert 'void updateNeoSliderVolume()' in ino
assert 'FLASHMEM void updateNeoSliderVolume()' not in ino
assert 'if (!strcmp(args, "PERF"))' in settings
assert 'printFieldPerf()' in settings
perf = settings[settings.index('if (!strcmp(args, "PERF"))'):settings.index('if (!strcmp(args, "STOP"))')]
assert 'sdSerNoteHostPresent' not in perf
assert 'printFieldPerf()' in perf
assert 'CONFIG PERF' not in printer
assert '"schema\\":\\"toern-field-debug/1\\"' in printer
assert 'fieldDebugNoteAnalogQueueDrop' in midi
assert 'fieldDebugNoteAnalogStep' in midi
assert 'fieldDebugNoteAnalogIn' in midi
assert 'fieldDebugNoteMidiClockIn' in midi
assert 'fieldDebugNoteMidiClockOut' in midi
assert 'fieldDebugNoteAnalogOut' in midi
assert 'fieldDebugNoteTouch' in touch
assert 'fieldDebugNoteEncoder' in ino
assert 'fieldDebugNoteFaderVol' in ino
assert 'fader_mask' in printer
assert '\\"touch\\":[' in printer
assert '\\"encoder\\":[' in printer
assert '\\"clock_io\\":{' in printer
assert 'sdSerNoteHostPresent' not in printer
assert '%.1f' not in printer
assert '%d.%d' in printer
assert '#define TOERN_APP_SCRIBE 0' in (root / 'platformio/toern_apps_config.h').read_text()

callbacks = ino[ino.index('void staticButtonPushed('):ino.index('void staticThresholds(')]
code = r'''
#include <cassert>
#include <cstdint>
#define TOERN_FIELD_DEBUG 1
''' + header + r'''
ToernFieldDebug fieldDebug;
int currentEncoderIndex = 0;
struct i2cEncoderLibV2 {
  enum { PUSHR=1, PUSHP=2 };
  int status=0;
  bool readStatus(int mask) {return status & mask;}
  void updateStatus();
} Encoder[4];
unsigned physical=0, releases=0;
unsigned appPhysicalPanelButtons(){return physical;}
void appPanelPhysicalButton(int i, bool down){
  if (down) physical |= 1u<<i;
  else if (physical & (1u<<i)) { physical &= ~(1u<<i); ++releases; }
}
''' + callbacks + r'''
void i2cEncoderLibV2::updateStatus(){
  if(readStatus(PUSHR)) staticButtonReleased(this);
  if(readStatus(PUSHP)) staticButtonPushed(this);
}
int main() {
  fieldDebugNoteAnalogPulse(false);
  fieldDebugNoteAnalogPulse(true);
  fieldDebugNoteAnalogIn(1000);
  fieldDebugNoteAnalogIn(1500);
  fieldDebugNoteAnalogQueueDrop();
  fieldDebugNoteAnalogIsrUs(40);
  fieldDebugNoteAnalogIsrUs(12);
  fieldDebugNoteAnalogStep();
  fieldDebugNoteEncoderPollUs(900);
  fieldDebugNoteFader(0, true, 400, 1000);
  fieldDebugNoteFader(0, false, 0, 1010);
  fieldDebugNoteFaderVol(0, 42);
  fieldDebugNoteTouch(0, true);
  fieldDebugNoteTouch(0, true);
  fieldDebugNoteTouch(0, false);
  Encoder[1].status = i2cEncoderLibV2::PUSHR | i2cEncoderLibV2::PUSHP;
  pollEncoderStatus(1);
  assert(!physical && releases == 1);
  fieldDebugNoteEncoder(1, 7, false);
  assert(!fieldDebug.encoderPress[1] && fieldDebug.encoderPresses[1] == 1);
  Encoder[1].status = i2cEncoderLibV2::PUSHP;
  pollEncoderStatus(1);
  assert(physical == 2 && releases == 1);
  fieldDebugNoteEncoder(1, 7, true);
  Encoder[1].status = i2cEncoderLibV2::PUSHR;
  pollEncoderStatus(1);
  assert(!physical && releases == 2 && fieldDebug.encoderPresses[1] == 2);
  fieldDebugNoteEncoder(2, 7, false);
  fieldDebugNoteEncoder(2, 8, true);
  fieldDebugNoteMidiClockIn(0xfffffff0u);
  fieldDebugNoteMidiClockIn(0x10u);
  assert(fieldDebug.clockInMidiPeriodUs == 32);
  fieldDebug.clockInMidi = 0;
  fieldDebugNoteMidiClockIn(2000);
  fieldDebugNoteMidiClockIn(2500);
  fieldDebugNoteMidiClockOut(3000);
  fieldDebugNoteAnalogOut(4000);
  fieldDebugNoteEnc3Release(80, false);
  fieldDebugNoteEnc3Long();
  fieldDebugNotePause();
  fieldDebugNoteAutosave(1500, true);
  assert(fieldDebug.analogPulses == 2);
  assert(fieldDebug.analogMissedEdges == 1);
  assert(fieldDebug.analogQueueDrops == 1);
  assert(fieldDebug.analogIsrMaxUs == 40);
  assert(fieldDebug.analogSteps == 1);
  assert(fieldDebug.clockInAnalogPeriodUs == 500);
  assert(fieldDebug.encoderPollMaxUs == 900);
  assert(fieldDebug.faderOk[0] == 1 && fieldDebug.faderFail[0] == 1 && fieldDebug.faderRaw[0] == 400);
  assert(fieldDebug.faderPos[0] == 623 && fieldDebug.faderVol[0] == 42);
  assert(fieldDebug.touch[0] == 0 && fieldDebug.touchCount[0] == 1);
  assert(fieldDebug.encoderTurn[2] == 8 && fieldDebug.encoderPress[2] == 1);
  assert(fieldDebug.encoderMoves[2] == 1 && fieldDebug.encoderPresses[2] == 1);
  assert(fieldDebug.clockInMidi == 2 && fieldDebug.clockInMidiPeriodUs == 500);
  assert(fieldDebug.clockOutMidi == 1 && fieldDebug.clockOutAnalog == 1);
  assert(fieldDebug.enc3Short == 1 && fieldDebug.enc3Long == 1 && fieldDebug.enc3PressMs == 80);
  assert(fieldDebug.pauseCalls == 1);
  assert(fieldDebug.autosaveBusy == 1 && fieldDebug.autosaveMaxUs == 1500);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    src, exe = Path(tmp) / 'field.cpp', Path(tmp) / 'field'
    src.write_text(code)
    flags = ['-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform == 'darwin' else []
    subprocess.run(['c++', '-std=c++17', *flags, '-I', str(root / 'platformio'), str(src), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)

printer_src = printer[printer.index('static uint32_t fieldDebugAgeUs'):printer.rindex('#endif')]
mock = r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cmath>
#include <string>
#define FLASHMEM
#define TOERN_FIELD_DEBUG 1
#define VERSION "v3.12-dbg"
#define TOERN_BUILD_COMMIT "test"
#define BUTTON_D 1
#define LOW 0
''' + header + r'''
#include "src/toern_loop_timing.h"
struct Mode { const char *name; };
struct SerialMock {
  std::string output;
  void printf(const char *format, ...) {
    char buffer[4096];
    va_list args; va_start(args, format); vsnprintf(buffer, sizeof(buffer), format, args); va_end(args);
    output += buffer;
  }
  void print(const char *text) { output += text; }
} Serial;
ToernFieldDebug fieldDebug;
ToernLoopTiming loopTiming;
namespace toern_midi { uint32_t rxOverruns=3, maxQueueAgeUs=4000; }
Mode draw{"DRAW"}, filterMode{"FILTER"};
Mode *currentMode = &draw;
int clockMode = 0;
bool pendingStartOnBar = false, isNowPlaying = true, exttouch = false;
unsigned beat = 3;
struct { float bpm = 120.0f; } SMP;
uint32_t nowMs = 5000;
uint32_t nowUs = 8000;
bool getAnalogExtClock() { return true; }
uint8_t getAnalogInPpqn() { return 4; }
uint8_t getAnalogInHoldMs() { return 2; }
uint32_t getAnalogClockPeriodUs() { return 125000; }
unsigned long effectiveTransportRecvDelayMs() { return 0; }
uint32_t toernI2cErrors() { return 1; }
uint32_t toernI2cSkipped() { return 2; }
uint32_t toernI2cMaxUs() { return 300; }
uint32_t toernI2cRecoveries() { return 0; }
bool toernFnHeld() { return false; }
bool toernNeoSliderAnyPresent() { return exttouch; }
uint8_t toernNeoSliderPresentMask() { return exttouch ? 15 : 0; }
uint32_t millis() { return nowMs; }
uint32_t micros() { return nowUs; }
int digitalReadFast(int) { return 1; }
bool readDebouncedTouch(int) { return false; }
float AudioProcessorUsage() { return 0.12f; }
int AudioMemoryUsage() { return 20; }
''' + printer_src + r'''
int main(int argc, char **argv) {
  exttouch = argc > 1 && argv[1][0] == '1';
  fieldDebugNoteAnalogPulse(false);
  fieldDebugNoteAnalogIn(7000);
  fieldDebugNoteAnalogStep();
  fieldDebugNoteTouch(4, true);
  fieldDebugNoteEncoder(0, 3, true);
  fieldDebugNoteFader(0, true, 400, 4900);
  fieldDebugNoteFaderVol(0, 55);
  loopTiming.loopMaximum = 1200;
  printFieldPerf();
  fputs(Serial.output.c_str(), stdout);
}
'''
flags = ['-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform == 'darwin' else []
with tempfile.TemporaryDirectory() as tmp:
    src, exe = Path(tmp) / 'perf.cpp', Path(tmp) / 'perf'
    src.write_text(mock)
    subprocess.run(['c++', '-std=c++17', *flags, '-I', str(root / 'platformio'), str(src), '-o', str(exe)], check=True)
    for panel, expect_touch, expect_mask, expect_used in (('0', 0, 0, False), ('1', 1, 15, True)):
        line = subprocess.check_output([str(exe), panel], text=True).strip()
        assert line.startswith('CONFIG ')
        payload = json.loads(line[7:])
        assert payload['schema'] == 'toern-field-debug/1'
        assert payload['firmware'] == 'v3.12-dbg'
        assert payload['bpm'] == 120.0
        assert payload['exttouch'] == expect_touch
        assert payload['fader_mask'] == expect_mask
        assert payload['i2c_hz'] == (25000 if expect_touch else 100000)
        assert payload['analog']['pulses'] == 1 and payload['analog']['steps'] == 1
        assert payload['touch'][4]['value'] == 1 and payload['touch'][4]['count'] == 1
        assert payload['encoder'][0]['turn'] == 3 and payload['encoder'][0]['press'] == 1
        assert payload['clock_io']['rx_overruns'] == 3
        assert payload['clock_io']['max_queue_age_us'] == 4000
        assert payload['clock_io']['in_analog'] == 1
        assert payload['clock_io']['in_analog_age_us'] == 1000
        assert payload['fader'][0]['used'] is expect_used
        assert payload['fader'][0]['pos'] == 623
        assert payload['fader'][0]['vol'] == 55
        if expect_used:
            assert payload['fader'][0]['age_ms'] == 100
        else:
            assert payload['fader'][0]['age_ms'] == 0
print('PASS: field debug counters, non-FLASHMEM fader poll, SCRIBE default off, CONFIG PERF JSON.')
