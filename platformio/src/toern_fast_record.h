#pragma once

namespace toern_rec {
// Keep the EEPROM ids of existing options. CLEAR 2 and 3 are retired.
constexpr int On1 = 5;
constexpr int Sync = 5;
constexpr int clearOptions[] = {0, 1, Sync, 4};
inline int clearIndex(int mode) {
  return mode == 4 ? 3 : mode == Sync ? 2 : mode == 1 ? 1 : 0;
}

}
