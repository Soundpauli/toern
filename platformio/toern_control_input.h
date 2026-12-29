#pragma once
#include <stdint.h>
// Synthetic panel input merges with physical controls; it never replaces them.
void appMapPanelInput(uint8_t buttons, uint8_t touches);
void appInjectPanelButtons(uint8_t buttons);
void appInjectPanelTouches(uint8_t touches); // Already-debounced held states
void appInjectPanelTurn(int encoder,int delta);
void appMixerQueueEncoderTurn(int encoder,int delta);
void appMixerClearEncoderTurns();
void appReleasePanelInput();
uint8_t appPhysicalPanelButtons();
void appRefreshAudioRouting();

// Framework polling hooks, not app-specific protocol handlers.
void appPanelPhysicalButton(int encoder,bool down);
bool appPanelTouchHeld(int pad);
bool appPanelButtonHeld(int encoder);
bool appPanelTurnPending();
void appApplyPanelTurn(int encoder,int &raw,bool allowWrite,bool fnConsumed);
