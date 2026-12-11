// =============================================================================
// Toern Built-in App: AGEN (Live Autogen generative performance mode)
// =============================================================================

#if !defined(TOERN_APP_AGEN) || TOERN_APP_AGEN
FLASHMEM static void launchAgenApp() {
  appOpenModeSetting(69);
}

ToernApp agenApp = {
  "AGEN",
  "AGEN",
  CRGB(64, 255, 160),
  nullptr,
  APP_FLAG_SHOW_IN_APPS_MENU,
  launchAgenApp,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr
};
TOERN_REGISTER_APP(agenApp);
#endif
