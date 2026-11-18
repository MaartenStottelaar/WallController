//*****************************************************
//  Name            : ui_view.c
//  Application     : WallController
//  Description     : PLACEHOLDERS for the display routines, see ui_view.h.
//                    Replace the PRINTF calls with u8g2 drawing (display.c).
//*****************************************************

#include "ui_view.h"
#include "fsl_debug_console.h"
#include "display.h"
#include "use.h"

// Print the screens on the debug console. Comment this line out to test the RS485 link without
// any PRINTF in the main loop.
//#define WC_DEBUG_UI

#ifdef WC_DEBUG_UI
static const char * const itemNames[UI_ITEM_COUNT] = { "Source", "Bass", "Treble", "Balance" };

void UIVIEW_Waiting(bool linkUp, bool configured)
{
	PRINTF("[UI] waiting: link=%d configured=%d\r\n", (int)linkUp, (int)configured);
}

void UIVIEW_Off(void)
{
	PRINTF("[UI] off\r\n");
}

void UIVIEW_Rest(const audio_state_t *state, const audio_limits_t *limits, const char *sourceName)
{
	(void)limits;
	PRINTF("[UI] rest: source=%u '%s' volume=%d%s\r\n", (unsigned)state->source, sourceName,
	       (int)state->value[AUDIO_P_VOLUME], state->mute ? " MUTE" : "");
}

void UIVIEW_Menu(ui_item_t item, const audio_state_t *state, const audio_limits_t *limits, const char *sourceName)
{
	(void)limits;
	switch (item)
	{
	case UI_ITEM_SOURCE:
		PRINTF("[UI] menu %s: %u '%s'\r\n", itemNames[item], (unsigned)state->source, sourceName);
		break;
	case UI_ITEM_BASS:
		PRINTF("[UI] menu %s: %d\r\n", itemNames[item], (int)state->value[AUDIO_P_BASS]);
		break;
	case UI_ITEM_TREBLE:
		PRINTF("[UI] menu %s: %d\r\n", itemNames[item], (int)state->value[AUDIO_P_TREBLE]);
		break;
	case UI_ITEM_BALANCE:
		PRINTF("[UI] menu %s: %d\r\n", itemNames[item], (int)state->value[AUDIO_P_BALANCE]);
		break;
	default:
		break;
	}
}

#else  /* !WC_DEBUG_UI: silent placeholders */

void UIVIEW_Waiting(bool linkUp, bool configured)
{
	DISPLAY_Waiting(linkUp, configured);
}

void UIVIEW_Off(void)
{
	DISPLAY_Off();
}

void UIVIEW_Rest(const audio_state_t *state, const audio_limits_t *limits, const char *sourceName)
{
	(void)state;
	(void)limits;
	(void)sourceName;
	DISPLAY_Rest(state, limits, sourceName);
}

void UIVIEW_Menu(ui_item_t item, const audio_state_t *state, const audio_limits_t *limits, const char *sourceName)
{
	DISPLAY_Menu(item, state, limits, sourceName);
}

#endif /* WC_DEBUG_UI */
