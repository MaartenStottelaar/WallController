//*****************************************************
//  Name            : opto.c
//  Application     : WallController
//  Description     : optocoupler on/off input, see opto.h
//*****************************************************

#include "opto.h"
#include "audio.h"

#include "fsl_common.h"
#include "fsl_gpio.h"
#include "pin_mux.h"

// no change is reported before the first state is certain: hold time + debounce time + margin
#define OPTO_SETTLE_MS		(OPTO_HOLD_MS + OPTO_DEBOUNCE_MS + 50u)

volatile uint32_t g_optoChanges;

static volatile uint32_t	s_sinceActive;		// ms since the pin was last seen active
static volatile bool		s_stable;			// accepted state
static volatile uint32_t	s_diffMs;			// how long the raw state differs from the accepted one
static volatile uint32_t	s_settleMs;
static volatile bool		s_pending;			// a change waits to be passed on
static volatile bool		s_pendingOn;		// ... and this is the state to switch to

static inline void Sample(void)
{
	const uint32_t level = GPIO_PinRead(BOARD_INITPINS_HWVER0_GPIO, BOARD_INITPINS_HWVER0_PORT,
	                                    BOARD_INITPINS_HWVER0_PIN) ? 1u : 0u;

	if (level == OPTO_ACTIVE_LEVEL)
	{
		s_sinceActive = 0;
	}
}

void OPTO_Init(void)
{
	// the pin is an input with pull-up (pin_mux)
	s_sinceActive = OPTO_HOLD_MS;		// off until the pin shows activity
	s_stable = false;
	s_diffMs = 0;
	s_settleMs = 0;
	s_pending = false;
	g_optoChanges = 0;
}

void OPTO_Tick1ms(void)
{
	bool raw;

	Sample();
	if (s_sinceActive < 0xFFFFFFFFu)
	{
		s_sinceActive++;
	}
	raw = (s_sinceActive < OPTO_HOLD_MS);

	if (s_settleMs < OPTO_SETTLE_MS)
	{
		// start-up: take over the state as it is, without reporting a change
		s_settleMs++;
		s_stable = raw;
		s_diffMs = 0;
		return;
	}

	if (raw == s_stable)
	{
		s_diffMs = 0;
	}
	else if (++s_diffMs >= OPTO_DEBOUNCE_MS)
	{
		s_stable = raw;
		s_diffMs = 0;
		s_pendingOn = raw;			// the last change wins
		s_pending = true;
		g_optoChanges++;
	}
}

void OPTO_Process(void)
{
	bool on;

	Sample();						// the display blocks this loop for tens of ms: keep the last pulse
	if (!s_pending || !AUDIO_IsConfigured())
	{
		return;						// not configured yet: the change is kept and passed on later
	}
	__disable_irq();
	on = s_pendingOn;
	s_pending = false;
	__enable_irq();

	AUDIO_SetPower(on);
}

bool OPTO_IsOn(void)
{
	return s_stable;
}
