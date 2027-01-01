// Generic bridge between an optional performance provider and core sequencing.
// No app engine, settings, musical rules or app-owned buffers belong here.
static const ToernPerformance *g_performance = nullptr;

bool appRegisterPerformance(const ToernPerformance *provider) {
  if (!provider || !provider->active || (g_performance && g_performance != provider)) return false;
  g_performance = provider;
  return true;
}

bool appPerformanceActive() { return g_performance && g_performance->active(); }
bool appViewingPerformance() { return appPerformanceActive() && g_performance->viewingOutput && g_performance->viewingOutput(); }
void appTogglePerformanceView() { if (appPerformanceActive() && g_performance->toggleView) g_performance->toggleView(); }
NoteGridView appPerformanceGrid() { return appPerformanceActive() && g_performance->outputGrid ? NoteGridView(g_performance->outputGrid()) : note; }
NoteGridView appEditableGrid() { return appPerformanceActive() && g_performance->editableGrid ? NoteGridView(g_performance->editableGrid()) : note; }
unsigned appPerformancePage() { return appPerformanceActive() && g_performance->outputPage ? g_performance->outputPage() : GLOB.edit; }
unsigned appRecordStep(unsigned step) { return appPerformanceActive() && g_performance->recordStep ? g_performance->recordStep(step) : step; }
void appFocusEditPage() { if (appPerformanceActive() && g_performance->focusEditPage) g_performance->focusEditPage(); }
void appClearPerformanceSource(unsigned channel) { if (appPerformanceActive() && g_performance->clearSource) g_performance->clearSource(channel); }
unsigned appPerformanceVolume(int channel) { return appPerformanceActive() && g_performance->volume ? g_performance->volume(channel) : (channel >= 1 && channel <= 14 ? SMP.channelVol[channel] : 0); }
void appPerformanceManualVolume(int channel, unsigned volume) { if (appPerformanceActive() && g_performance->manualVolume) g_performance->manualVolume(channel, volume); }
bool appPerformanceMuted(int channel) { return appPerformanceActive() && g_performance->muted && g_performance->muted(channel); }
void appPerformanceSetMute(int channel, bool muted) { if (appPerformanceActive() && g_performance->setMute) g_performance->setMute(channel, muted); }
void appPerformancePrepareStep() { if (appPerformanceActive() && g_performance->prepareStep) g_performance->prepareStep(); }
void appPerformanceAdvanceStep() { if (appPerformanceActive() && g_performance->advanceStep) g_performance->advanceStep(); }
void appStopPerformance() { if (appPerformanceActive() && g_performance->stop) g_performance->stop(); }
bool appPerformanceStatusVisible() { return appPerformanceActive() && g_performance->statusVisible && g_performance->statusVisible(); }
void appDrawPerformanceStatus() { if (appPerformanceStatusVisible() && g_performance->drawStatus) g_performance->drawStatus(); }
bool appDrawPerformancePages() {
  if (!appPerformanceActive() || !g_performance->drawPages) return false;
  g_performance->drawPages();
  return true;
}
void appPrintPerformanceState() {
  if (g_performance && g_performance->printState) g_performance->printState();
  else Serial.print("{\"active\":false}");
}
uint8_t appPerformanceGenerationRole(uint8_t channel) {
  return g_performance && g_performance->generationRole ? g_performance->generationRole(channel) : channel;
}
