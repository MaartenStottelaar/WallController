//*****************************************************
//  Name            : ui.h
//  Application     : WallController
//  Description     : user interface logic: rest screen, menu, rotary encoder and remote handling.
//
//  Rest screen (power on)   : turning = volume, short click = power off, long click = menu.
//  Rest screen (power off)  : short click = power on.
//  Menu                     : Source -> Bass -> Treble -> Balance; turning changes the item,
//                             short click = next item (after Balance back to the rest screen),
//                             long click = back to the rest screen.
//  After a rest period (default 5 s, set by the RPi) the menu falls back to the rest screen.
//  Remote: bass / treble / balance keys show the matching menu item, the other keys act on the
//  rest screen.
//
//  No hardware access: display output goes through ui_view.h, state through audio.h.
//*****************************************************

#ifndef UI_H
#define UI_H

#include <stdint.h>
#include <stdbool.h>
#include "encoder.h"
#include "ir.h"

typedef enum
{
	UI_VIEW_WAIT = 0,		// no link to the RPi yet, or not configured yet
	UI_VIEW_OFF,			// power off
	UI_VIEW_REST,			// source + volume
	UI_VIEW_MENU
} ui_view_t;

typedef enum
{
	UI_ITEM_SOURCE = 0,
	UI_ITEM_BASS,
	UI_ITEM_TREBLE,
	UI_ITEM_BALANCE,
	UI_ITEM_COUNT
} ui_item_t;

void UI_Init(void);
void UI_Tick1ms(void);						// call from SysTick_Handler
void UI_Process(void);						// call from the main loop: timeouts + redraw

void UI_OnEncoderDelta(int32_t detents);	// + = clockwise
void UI_OnEncoderEvent(ENC_EVENT_T event);
void UI_OnIr(const IR_FRAME_T *frame);

// display name of a menu item: "Source", "Bass", "Treble", "Balance" ("" for an unknown item)
const char *UI_ItemName(ui_item_t item);

ui_view_t UI_GetView(void);
ui_item_t UI_GetItem(void);					// valid in UI_VIEW_MENU

#endif /* UI_H */
