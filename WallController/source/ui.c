//*****************************************************
//  Name            : ui.c
//  Application     : WallController
//  Description     : user interface logic, see ui.h
//*****************************************************

#include "ui.h"
#include "audio.h"
#include "remote.h"
#include "ui_view.h"
#include "use.h"

#define UI_DEFAULT_REST_S	5u

// menu item -> parameter
static const audio_param_t itemParam[UI_ITEM_COUNT] =
{
	AUDIO_P_SOURCE, AUDIO_P_BASS, AUDIO_P_TREBLE, AUDIO_P_BALANCE
};

static volatile uint32_t	s_idleMs;		// ms since the last user action (incremented in SysTick)
static bool					s_inMenu;
static ui_item_t			s_item;
static ui_view_t			s_lastView;
static bool					s_dirty;

//*****************************************************
// Local functions
//*****************************************************

static void Activity(void)
{
	s_idleMs = 0;
	s_dirty = true;
}

static bool InputAllowed(void)
{
	// no link: ignore the user, do not build up stale commands
	return AUDIO_LinkUp() && AUDIO_IsConfigured();
}

static int32_t ClampSteps(int32_t v)
{
	return (v > 127) ? 127 : ((v < -127) ? -127 : v);
}

static ui_view_t CurrentView(void)
{
	audio_state_t s;

	if (!InputAllowed())
	{
		return UI_VIEW_WAIT;
	}
	AUDIO_GetShown(&s);
	if (!s.power)
	{
		return UI_VIEW_OFF;
	}
	return s_inMenu ? UI_VIEW_MENU : UI_VIEW_REST;
}

static void Redraw(ui_view_t view)
{
	audio_state_t s;

	AUDIO_GetShown(&s);
	switch (view)
	{
	case UI_VIEW_WAIT:
		UIVIEW_Waiting(AUDIO_LinkUp(), AUDIO_IsConfigured());
		break;
	case UI_VIEW_OFF:
		UIVIEW_Off();
		break;
	case UI_VIEW_REST:
		UIVIEW_Rest(&s, AUDIO_Limits(), AUDIO_Name(s.source));
		break;
	case UI_VIEW_MENU:
		UIVIEW_Menu(s_item, &s, AUDIO_Limits(), AUDIO_Name(s.source));
		break;
	default:
		break;
	}
}

//*****************************************************
// Global functions
//*****************************************************

void UI_Init(void)
{
	s_idleMs = 0;
	s_inMenu = false;
	s_item = UI_ITEM_SOURCE;
	s_lastView = UI_VIEW_WAIT;
	s_dirty = true;
}

void UI_Tick1ms(void)
{
	if (s_idleMs < 0xFFFFFFFFu)
	{
		s_idleMs++;
	}
}

const char *UI_ItemName(ui_item_t item)
{
	static const char * const names[UI_ITEM_COUNT] = { "Source", "Bass", "Treble", "Balance" };

	return ((unsigned)item < (unsigned)UI_ITEM_COUNT) ? names[item] : "";
}

ui_view_t UI_GetView(void)
{
	return CurrentView();
}

ui_item_t UI_GetItem(void)
{
	return s_item;
}

void UI_Process(void)
{
	audio_state_t s;
	const audio_limits_t *lim = AUDIO_Limits();
	const uint32_t restMs = 1000u * ((lim->restTimeoutS != 0u) ? lim->restTimeoutS : UI_DEFAULT_REST_S);
	bool changed;
	ui_view_t view;

	// leaving power-on or losing the link also leaves the menu
	AUDIO_GetShown(&s);
	if (s_inMenu && (!s.power || !InputAllowed()))
	{
		s_inMenu = false;
	}
	// rest period: back to the rest screen
	if (s_inMenu && (s_idleMs >= restMs))
	{
		s_inMenu = false;
		s_dirty = true;
	}

	changed = AUDIO_TakeChanged();
	view = CurrentView();
	if (view != s_lastView)
	{
		s_lastView = view;
		s_dirty = true;
	}
	if (changed || s_dirty)
	{
		s_dirty = false;
		Redraw(view);
	}
}

void UI_OnEncoderDelta(int32_t detents)
{
	if ((detents == 0) || !InputAllowed())
	{
		return;
	}
	if (s_inMenu)
	{
		AUDIO_Adjust(itemParam[s_item], ClampSteps(detents));
		Activity();
	}
	else
	{
		audio_state_t s;

		AUDIO_GetShown(&s);
		if (s.power)
		{
			AUDIO_Adjust(AUDIO_P_VOLUME, ClampSteps(detents));
			Activity();
		}
	}
}

void UI_OnEncoderEvent(ENC_EVENT_T event)
{
	audio_state_t s;

	if (!InputAllowed())
	{
		return;
	}
	AUDIO_GetShown(&s);

	switch (event)
	{
	case ENC_EVT_SHORT_CLICK:
		if (s_inMenu)
		{
			// next menu item, after the last one back to the rest screen
			if ((s_item + 1) >= UI_ITEM_COUNT)
			{
				s_inMenu = false;
			}
			else
			{
				s_item = (ui_item_t)(s_item + 1);
			}
		}
		else
		{
			AUDIO_SetPower(!s.power);
		}
		Activity();
		break;

	case ENC_EVT_LONG_PRESS:
		if (s_inMenu)
		{
			s_inMenu = false;			// long click again = back to the rest screen
			Activity();
		}
		else if (s.power)
		{
			s_inMenu = true;
			s_item = UI_ITEM_SOURCE;	// first item
			Activity();
		}
		break;

	default:
		break;						// PRESS / RELEASE are not used
	}
}

void UI_OnIr(const IR_FRAME_T *frame)
{
	remote_key_t key;
	audio_state_t s;

	if (!REMOTE_Decode(frame, &key) || !InputAllowed())
	{
		return;
	}
	if (frame->repeat && !REMOTE_KeyAllowsRepeat(key))
	{
		return;
	}

	AUDIO_GetShown(&s);
	Activity();

	if (key == RK_POWER)
	{
		AUDIO_SetPower(!s.power);
		s_inMenu = false;
		return;
	}
	if (!s.power)
	{
		return;						// everything else is ignored while off
	}

	switch (key)
	{
	case RK_MUTE:
		AUDIO_SetMute(!s.mute);
		s_inMenu = false;
		break;
	case RK_SRC_UP:
		AUDIO_Adjust(AUDIO_P_SOURCE, +1);
		s_inMenu = false;
		break;
	case RK_SRC_DOWN:
		AUDIO_Adjust(AUDIO_P_SOURCE, -1);
		s_inMenu = false;
		break;
	case RK_VOL_UP:
		AUDIO_Adjust(AUDIO_P_VOLUME, +1);
		s_inMenu = false;
		break;
	case RK_VOL_DOWN:
		AUDIO_Adjust(AUDIO_P_VOLUME, -1);
		s_inMenu = false;
		break;
	case RK_BASS_UP:
		AUDIO_Adjust(AUDIO_P_BASS, +1);
		s_inMenu = true;
		s_item = UI_ITEM_BASS;
		break;
	case RK_BASS_DOWN:
		AUDIO_Adjust(AUDIO_P_BASS, -1);
		s_inMenu = true;
		s_item = UI_ITEM_BASS;
		break;
	case RK_TREBLE_UP:
		AUDIO_Adjust(AUDIO_P_TREBLE, +1);
		s_inMenu = true;
		s_item = UI_ITEM_TREBLE;
		break;
	case RK_TREBLE_DOWN:
		AUDIO_Adjust(AUDIO_P_TREBLE, -1);
		s_inMenu = true;
		s_item = UI_ITEM_TREBLE;
		break;
	case RK_BAL_LEFT:
		AUDIO_Adjust(AUDIO_P_BALANCE, -1);
		s_inMenu = true;
		s_item = UI_ITEM_BALANCE;
		break;
	case RK_BAL_RIGHT:
		AUDIO_Adjust(AUDIO_P_BALANCE, +1);
		s_inMenu = true;
		s_item = UI_ITEM_BALANCE;
		break;
	default:
		break;
	}
}
