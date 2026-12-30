// Adapt the firmware app's framework calls to the existing simulator device.
#include <emscripten.h>
#include <Audio.h>
#include <cstdlib>
#include "toern_app_api.h"
#include "apps/looper/host.h"

static ToernApp *app;
static AudioStream *stream;
static bool foreground;
static unsigned pads, clockMs;
static Note notes[APP_PATTERN_COLUMNS][17]{};
static ToernNoteGrid grid = notes;
static unsigned page = 1, edit = 1, cursor = 1, step = 1, uiStep = 1;
static uint16_t loop = 1;
static int editorPage = 1;
static ToernPatternAccess pattern{grid,edit,page,cursor,step,uiStep,loop,editorPage};

bool toernRegisterApp(ToernApp *value) { app = value; return true; }
ToernApp *toernActiveApp() { return foreground ? app : nullptr; }
uint32_t millis() { return clockMs; }
bool appReadTouch(int i) { return pads & (1u << i); }
int appGetEncoder(int i) { return app->mode->pos[i]; }
void appSetEncoder(int i, int v) { app->mode->pos[i] = v; }
void appSetEncoderRange(int i,int low,int high,int v) {
    app->mode->minValues[i] = low;
    app->mode->maxValues[i] = high;
    appSetEncoder(i, v);
}
void appSetEncoderColor(int i, uint32_t rgb) { EM_ASM({ Module.host.ring($0,$1); }, i, rgb); }
void appClearLeds() { EM_ASM({ Module.host.clear(); }); }
EM_JS(void, pixel, (int x,int y,int rgb), { Module.host.pixel(x,y,rgb); });
EM_JS(void, label, (const char* text,int x,int y,int rgb), { Module.host.text(UTF8ToString(text),x,y,rgb); });
void appSetPixel(int x,int y,CRGB c) { pixel(x,y,c.packed()); }
void appDrawText(const char *s,int x,int y,CRGB c) { label(s,x,y,c.packed()); }
void appShowLeds() {}
int appMatrixWidth() { return EM_ASM_INT({ return Module.host.width(); }); }
int appGlyphWidth(unsigned char c) { return EM_ASM_INT({ return Module.host.glyph($0); }, c); }
EM_JS(int, voiceColor, (int ch), { return Module.host.voiceColor(ch); });
CRGB appVoiceColor(int ch) { return CRGB(voiceColor(ch)); }
int appVoicePitchRow(int ch) { return ch+1; }
float appBpm() { return EM_ASM_DOUBLE({ return Module.host.bpm(); }); }
bool appIsPlaying() { return EM_ASM_INT({ return Module.host.playing(); }); }
void appPlay(bool fromStart) { EM_ASM({ Module.host.play(true); }, fromStart); }
void appPause() { EM_ASM({ Module.host.play(false); }); }
bool appInPatternEditor() { return EM_ASM_INT({ return Module.host.inDraw(); }); }
EM_JS(void, showDraw, (), { Module.host.draw(); });
void looperOpenDraw() { foreground = false; showDraw(); }
EM_JS(void, filter, (int ch), { Module.host.filter(ch); });
void appOpenFilterScreen(int ch) { foreground = false; filter(ch); }
EM_JS(void, returnToLooper, (), { Module.host.enter(); });
void toernLaunchAppById(const char *) { returnToLooper(); }
bool looperClockLost() { return EM_ASM_INT({ return Module.host.clockLost(); }); }
bool looperConnect(AudioStream &audio, const unsigned char *voices) { EM_ASM({ Module.host.connect(HEAPU8.slice($0,$0+4)); }, voices); stream = &audio; return true; }
ToernPatternAccess &appPattern() { return pattern; }
bool appVoiceMuted(int voice, bool) { return EM_ASM_INT({ return Module.host.voiceMuted($0); }, voice); }
int appGetEditVoiceVolume(int voice) { return EM_ASM_INT({ return Module.host.voiceVolume($0); }, voice); }
void appSetEditVoiceVolume(int voice, int volume) { EM_ASM({ Module.host.setVoiceVolume($0, $1); }, voice, volume); }
void looperInstallTake(unsigned voice, int take, unsigned frames, LooperTakeReader read) {
    auto *pcm = static_cast<int16_t *>(std::malloc(frames * sizeof(int16_t)));
    if (!pcm) return;
    read(take, 0, pcm, frames);
    EM_ASM({ Module.host.installTake($0, $1, $2); }, voice, pcm, frames);
    std::free(pcm);
}
void looperPreparePattern() { memset(notes,0,sizeof(notes)); }
static unsigned gridSpan;
bool looperExtendGrid(unsigned span) { gridSpan = span; return span <= APP_PATTERN_STEPS; }
EM_JS(void, publishGrid, (const Note *data, unsigned span, const uint8_t *voices, const bool *active), {
    Module.host.grid(HEAPU8.subarray(data,data+258*17*5),span,
        HEAPU8.slice(voices,voices+4),HEAPU8.slice(active,active+4));
});
void looperPatternVoices(const uint8_t voices[4],const bool active[4]) {
    publishGrid(&notes[0][0], gridSpan, voices, active);
}
void appUpdatePatternLength() {}
void appRequestRedraw() {}
bool looperRecallSession(unsigned slot, bool reload) { return EM_ASM_INT({ return Module.host.recall($0,$1); }, slot, reload); }
int looperSeedKit(unsigned slot,bool start) { return EM_ASM_INT({ return Module.host.save($0,$1,true); }, slot, start); }
int looperSavePattern(unsigned slot,bool start) { return EM_ASM_INT({ return Module.host.save($0,$1,false); }, slot, start); }
bool kitSavePending() { return false; }
void storageTransferBegin(bool kit,bool saving) { EM_ASM({ Module.host.progress(0,$1); }, kit, saving); }
void storageTransferShowKitSave() { EM_ASM({ Module.host.progress(0,true); }); }
bool storageTransferIs(bool kit,bool saving) { return EM_ASM_INT({ return Module.host.transferring($1); }, kit, saving); }
void storageTransferProgress(unsigned percent) { EM_ASM({ Module.host.progress($0); }, percent); }
void storageTransferFinish(bool ok,bool white) { EM_ASM({ Module.host.result($0); }, ok, white); }
bool storageResultVisible() { return EM_ASM_INT({ return Module.host.resultVisible(); }); }

extern "C" {
EMSCRIPTEN_KEEPALIVE void enterLooper(unsigned now, unsigned held) {
    foreground = true; clockMs = now; pads = held; app->onEnter();
}
EMSCRIPTEN_KEEPALIVE void updateLooper(unsigned now, unsigned held, bool visible) {
    clockMs = now; pads = held; foreground = visible;
    if (foreground) app->onTouches();
    app->onBackgroundLoop();
    if (foreground) app->onDraw();
}
EMSCRIPTEN_KEEPALIVE void turnLooper(int i,int delta) {
    const auto &m = *app->mode;
    appSetEncoder(i, std::clamp(appGetEncoder(i)+delta,int(m.minValues[i]),int(m.maxValues[i])));
}
EMSCRIPTEN_KEEPALIVE void pressLooper(int i,int event) {
    uint8_t states[4]{}; states[i]=event; app->onButtons(states);
}
EMSCRIPTEN_KEEPALIVE void stepLooper(unsigned col,float bpm) { looperClockStep(col,bpm); }
EMSCRIPTEN_KEEPALIVE void stopLooper() { looperTransportStop(); }
EMSCRIPTEN_KEEPALIVE bool hitLooper(int ch) { return looperGridHit(ch); }
EMSCRIPTEN_KEEPALIVE void footLooper(unsigned cc,unsigned v) { looperFootCommand(cc,v); }
EMSCRIPTEN_KEEPALIVE int16_t *looperInput() { return stream ? stream->input.data : nullptr; }
EMSCRIPTEN_KEEPALIVE int16_t *audioLooper(bool input) {
    if (!stream) return nullptr;
    memset(stream->outputs,0,sizeof(stream->outputs));
    stream->hasInput=input;
    stream->update();
    return stream->outputs[0].data;
}
}
