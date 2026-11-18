//*****************************************************
//  Name            : ui_view.h
//  Application     : WallController
//  Description     : display output of the user interface (to be implemented on the OLED, see display.c).
//                    ui_view.c holds placeholders that only print on the debug console.
//*****************************************************

#ifndef UI_VIEW_H
#define UI_VIEW_H

#include <stdint.h>
#include <stdbool.h>
#include "audio.h"
#include "ui.h"

// no link to the RPi and/or not configured yet
void UIVIEW_Waiting(bool linkUp, bool configured);

// power off (display off / standby screen)
void UIVIEW_Off(void);

// rest screen: source and volume (state.mute for a mute indicator)
void UIVIEW_Rest(const audio_state_t *state, const audio_limits_t *limits, const char *sourceName);

// menu item; the value to show is in state (source name for UI_ITEM_SOURCE)
void UIVIEW_Menu(ui_item_t item, const audio_state_t *state, const audio_limits_t *limits, const char *sourceName);

#endif /* UI_VIEW_H */
