#include <Arduino.h>
#include <SD.h>
#include "toern_grid_config_reader.h"
#include "toern_grid_defaults.h"

namespace toern_grid {
namespace {
Config cardConfig{};
const Config *active = &defaults;

int readFileByte(void *file) {
  return static_cast<File *>(file)->read();
}
} // namespace

const Config &activeConfig() { return *active; }

FLASHMEM bool loadConfigFromCard() {
  active = &defaults;
  File file = SD.open("/controls.json", FILE_READ);
  if (!file) return false;
  cardConfig = {};
  const bool valid = file.size() <= maxFileBytes && ConfigReader(readFileByte, &file).parse(cardConfig);
  file.close();
  if (valid) active = &cardConfig;
  else Serial.println("CONTROLS: invalid /controls.json, using stock bindings");
  return valid;
}

} // namespace toern_grid
