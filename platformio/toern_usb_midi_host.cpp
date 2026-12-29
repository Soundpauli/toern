#include "toern_usb_midi_host.h"
#include <Arduino.h>
#if TOERN_USB_HOST
#include <USBHost_t36.h>
#include <new>
#include "src/usb_retry.h"

// EHCI descriptors must be zero-initialized, uncached RAM1 (not DMAMEM).
alignas(USBHost) static uint8_t hostStore[sizeof(USBHost)];
alignas(USBHub) static uint8_t hubStore[sizeof(USBHub)];
alignas(MIDIDevice_BigBuffer) static uint8_t midiStore[sizeof(MIDIDevice_BigBuffer)];
static USBHost *host;
static MIDIDevice_BigBuffer *port;
static uint32_t lastTask;
static bool ready;
static UsbRetry retry;
static uint8_t root;
static unsigned resets;
FLASHMEM const char *appUsbMidiHostStatus() {
  if (root == 2) return "OTHER";
  if (retry.attempts) return retry.attempts == 3 && uint32_t(millis()-retry.since)>=1200 ? "FAIL" : "RETRY";
  return root ? "INIT" : "WAIT";
}
FLASHMEM bool appUsbMidiHostAvailable(){return true;}
FLASHMEM bool appUsbMidiHostService(){
  // Preserve the established codec/I2C startup window before enabling EHCI.
  if(!host && millis()<8000)return false;
  if(!host){
    host=new(hostStore) USBHost();
    new(hubStore) USBHub(*host);
    port=new(midiStore) MIDIDevice_BigBuffer(*host);
    host->begin();lastTask=millis();
  }
  const uint32_t now = millis();
  if (!ready) {
    // Let VBUS discharge so an already connected peripheral boots with the host ready.
    if (uint32_t(now-lastTask) < 300) return false;
    host->finishBegin();
    ready = true;
  }
  if (now != lastTask) {
    lastTask = now;
    root = host->rootStatus(retry.due(now));
    if (root == 3 && retry.pending) ++resets;
    retry.observe(root, now);
    host->Task();
    port->pumpOutput();
  }
  return true;
}
static bool mapped;
FLASHMEM void appUsbMapReserve(bool active) { mapped = active; }
FLASHMEM MIDIDeviceBase *appUsbRawMidiPort(){return ready&&port&&*port?port:nullptr;}
FLASHMEM MIDIDeviceBase *appUsbMidiHostPort(){return mapped ? nullptr : appUsbRawMidiPort();}
FLASHMEM void appUsbMidiHostReport() {
  auto *peer = appUsbRawMidiPort();
  Serial.printf("OK USB state=%s vid=%04X pid=%04X resets=%u free=%u\n",
                peer ? "MIDI" : !host ? "OFF" : appUsbMidiHostStatus(),
                peer ? peer->idVendor() : 0, peer ? peer->idProduct() : 0,
                resets, peer ? peer->outputSpace() : 0);
}
FLASHMEM void appUsbMidiHostTick() {
  if (host) appUsbMidiHostService();
}
#else
void appUsbMidiHostReport(){Serial.println("OK USB state=DISABLED");}
void appUsbMidiHostTick(){}
const char *appUsbMidiHostStatus(){return "NO USB";}
FLASHMEM bool appUsbMidiHostAvailable(){return false;}
FLASHMEM bool appUsbMidiHostService(){return false;}
FLASHMEM MIDIDeviceBase *appUsbMidiHostPort(){return nullptr;}
#endif
