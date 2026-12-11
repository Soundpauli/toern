// Launchpad USB-host implementation lives in src/toern_launchpad.cpp
// (kept out of the .ino concatenation so Arduino auto-prototypes do not
// break on MIDIDeviceBase before USBHost_t36.h is visible).

#if TOERN_APP_LAUNCHPAD
static bool g_launchpadAppEnabled = true;

static void launchpadAppBackgroundTick() {
  if (g_launchpadAppEnabled) launchpadHostService();
}

static void launchpadAppToggle() {
  g_launchpadAppEnabled = !g_launchpadAppEnabled;
  switchMode(&menu);
}

ToernApp launchpadApp = {
  "LPAD",
  "LPAD",
  CRGB(0, 220, 120),
  nullptr,
  APP_FLAG_BACKGROUND_SERVICE | APP_FLAG_SHOW_IN_APPS_MENU,
  launchpadAppToggle,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  launchpadAppBackgroundTick
};
TOERN_REGISTER_APP(launchpadApp);
#endif
