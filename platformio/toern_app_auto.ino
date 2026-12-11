// =============================================================================
// Toern Built-in App: AUTO (One-shot multi-page song generator)
// =============================================================================

#if !defined(TOERN_APP_AUTO) || TOERN_APP_AUTO
FLASHMEM static void launchAutoApp() {
  appOpenModeSetting(15);
}

ToernApp autoApp = {
  "AUTO",
  "AUTO",
  CRGB(255, 165, 0),
  nullptr,
  APP_FLAG_SHOW_IN_APPS_MENU,
  launchAutoApp,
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
TOERN_REGISTER_APP(autoApp);
#endif
