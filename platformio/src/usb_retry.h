#pragma once
#include <stdint.h>

struct UsbRetry {
  uint32_t since = 0;
  unsigned attempts = 0;
  bool pending = false;
  bool due(uint32_t now) const {
    return pending && attempts < 3 && uint32_t(now - since) >= 1200;
  }
  void observe(uint8_t status, uint32_t now) {
    if (status == 0 || status == 2) {
      pending = false;
      attempts = 0;
    } else if (!pending || status == 3) {
      if (pending) ++attempts;
      since = now;
      pending = true;
    }
  }
};
