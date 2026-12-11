#include "toern_usb_midi_host.h"
#include <Arduino.h>
#if TOERN_USB_HOST
#include <USBHost_t36.h>
#include <new>

// EHCI descriptors must be zero-initialized, uncached RAM1 (not DMAMEM).
alignas(USBHost) static uint8_t hostStore[sizeof(USBHost)];
alignas(USBHub) static uint8_t hubStore[sizeof(USBHub)];
alignas(MIDIDevice_BigBuffer) static uint8_t midiStore[sizeof(MIDIDevice_BigBuffer)];
static USBHost *host;
static MIDIDevice_BigBuffer *port;
static uint32_t lastTask;
FLASHMEM bool appUsbMidiHostAvailable(){return true;}
FLASHMEM bool appUsbMidiHostService(){
  // Preserve the established codec/I2C startup window before enabling EHCI.
  if(millis()<8000)return false;
  if(!host){
    host=new(hostStore) USBHost();
    new(hubStore) USBHub(*host);
    port=new(midiStore) MIDIDevice_BigBuffer(*host);
    host->begin();lastTask=millis();
  }
  if(uint32_t(millis()-lastTask)>=1){lastTask=millis();host->Task();}
  return true;
}
FLASHMEM MIDIDeviceBase *appUsbMidiHostPort(){return port&&*port?port:nullptr;}
#else
FLASHMEM bool appUsbMidiHostAvailable(){return false;}
FLASHMEM bool appUsbMidiHostService(){return false;}
FLASHMEM MIDIDeviceBase *appUsbMidiHostPort(){return nullptr;}
#endif
