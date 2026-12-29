#pragma once
#include "toern_apps_config.h"
class MIDIDeviceBase;
// Shared, lazy USB-host hardware. Apps only read the port they recognize.
bool appUsbMidiHostService();
MIDIDeviceBase *appUsbMidiHostPort();
bool appUsbMidiHostAvailable();
const char *appUsbMidiHostStatus();
void appUsbMidiHostTick();
void appUsbMidiHostReport();
void appUsbMapReserve(bool active);
MIDIDeviceBase *appUsbRawMidiPort();
