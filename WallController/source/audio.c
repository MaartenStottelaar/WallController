//*****************************************************
//  Name            : audio.c
//  Application     : WallController
//  Description     : audio state model, see audio.h
//*****************************************************

#include <string.h>
#include "audio.h"

static audio_limits_t	s_lim;
static audio_state_t	s_state;
static audio_batch_t	s_acc;			// changes made since the last batch was built
static audio_batch_t	s_infl;			// the batch in flight to the RPi
static bool				s_hasInfl;
static uint8_t			s_seq;			// number of the batch in flight (never 0)
static bool				s_configured;
static bool				s_link;
static bool				s_changed;
static char				s_names[WC_MAX_SOURCES][WC_NAME_LEN + 1u];
static uint8_t			s_namesVer;

static int32_t Clamp(int32_t v, int32_t lo, int32_t hi)
{
	return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static int32_t Wrap(int32_t v, int32_t n)
{
	v %= n;
	return (v < 0) ? (v + n) : v;
}

static bool BatchEmpty(const audio_batch_t *b)
{
	if ((b->powerCmd != 0u) || (b->muteCmd != 0u))
	{
		return false;
	}
	for (uint32_t i = 0; i < AUDIO_P_COUNT; i++)
	{
		if (b->delta[i] != 0)
		{
			return false;
		}
	}
	return true;
}

void AUDIO_Init(void)
{
	memset(&s_lim, 0, sizeof(s_lim));
	memset(&s_state, 0, sizeof(s_state));
	memset(&s_acc, 0, sizeof(s_acc));
	memset(&s_infl, 0, sizeof(s_infl));
	memset(s_names, 0, sizeof(s_names));
	s_lim.nSources = 1u;
	s_lim.restTimeoutS = 5u;
	s_hasInfl = false;
	s_seq = 0u;
	s_configured = false;
	s_link = false;
	s_namesVer = 0u;
	s_changed = true;
}

void AUDIO_SetConfig(const audio_limits_t *limits, const audio_state_t *state)
{
	s_lim = *limits;
	if (s_lim.nSources < 1u)
	{
		s_lim.nSources = 1u;
	}
	if (s_lim.nSources > WC_MAX_SOURCES)
	{
		s_lim.nSources = (uint8_t)WC_MAX_SOURCES;
	}
	memset(&s_acc, 0, sizeof(s_acc));
	memset(&s_infl, 0, sizeof(s_infl));
	s_hasInfl = false;
	s_configured = true;
	s_changed = true;
	AUDIO_SetState(state);
}

void AUDIO_SetState(const audio_state_t *state)
{
	if (!s_configured)
	{
		return;
	}
	s_state = *state;
	if (s_state.source >= s_lim.nSources)
	{
		s_state.source = 0u;
	}
	s_changed = true;
}

void AUDIO_BatchAck(uint8_t ack)
{
	if (s_hasInfl && (ack == s_seq))
	{
		memset(&s_infl, 0, sizeof(s_infl));
		s_hasInfl = false;
		s_changed = true;
	}
}

void AUDIO_SetName(uint8_t index, const char *name, uint8_t len)
{
	if (index >= WC_MAX_SOURCES)
	{
		return;
	}
	if (len > WC_NAME_LEN)
	{
		len = (uint8_t)WC_NAME_LEN;
	}
	memcpy(s_names[index], name, len);
	s_names[index][len] = '\0';
	// strip padding
	while ((len > 0u) && ((s_names[index][len - 1u] == ' ') || (s_names[index][len - 1u] == '\0')))
	{
		s_names[index][--len] = '\0';
	}
	s_changed = true;
}

void AUDIO_SetNamesVersion(uint8_t version)
{
	s_namesVer = version;
}

uint8_t AUDIO_NamesVersion(void)
{
	return s_namesVer;
}

const char *AUDIO_Name(uint8_t source)
{
	return (source < WC_MAX_SOURCES) ? s_names[source] : "";
}

bool AUDIO_TakeBatch(audio_batch_t *batch, uint8_t *seq)
{
	if (!s_hasInfl && !BatchEmpty(&s_acc))
	{
		s_infl = s_acc;
		memset(&s_acc, 0, sizeof(s_acc));
		s_hasInfl = true;
		s_seq = (s_seq >= 255u) ? 1u : (uint8_t)(s_seq + 1u);
	}
	if (!s_hasInfl)
	{
		return false;
	}
	*batch = s_infl;
	*seq = s_seq;
	return true;
}

void AUDIO_Adjust(audio_param_t param, int32_t steps)
{
	if (!s_configured || (param >= AUDIO_P_COUNT) || (steps == 0))
	{
		return;
	}

	if (param == AUDIO_P_SOURCE)
	{
		s_acc.delta[AUDIO_P_SOURCE] = (int8_t)((s_acc.delta[AUDIO_P_SOURCE] + steps) % (int32_t)s_lim.nSources);
	}
	else
	{
		// keep the pending total inside the range, so turning back immediately works
		const int32_t infl = s_hasInfl ? s_infl.delta[param] : 0;
		const int32_t lo = (int32_t)s_lim.range[param].min - s_state.value[param] - infl;
		const int32_t hi = (int32_t)s_lim.range[param].max - s_state.value[param] - infl;
		int32_t a = s_acc.delta[param] + steps;

		a = Clamp(a, lo, hi);
		a = Clamp(a, -127, 127);
		s_acc.delta[param] = (int8_t)a;
	}
	s_changed = true;
}

void AUDIO_SetPower(bool on)
{
	if (s_configured)
	{
		s_acc.powerCmd = on ? 2u : 1u;
		s_changed = true;
	}
}

void AUDIO_SetMute(bool mute)
{
	if (s_configured)
	{
		s_acc.muteCmd = mute ? 2u : 1u;
		s_changed = true;
	}
}

void AUDIO_GetShown(audio_state_t *out)
{
	*out = s_state;

	for (uint32_t p = 0; p < AUDIO_NUM_RANGED; p++)
	{
		int32_t v = (int32_t)s_state.value[p] + s_acc.delta[p] + (s_hasInfl ? s_infl.delta[p] : 0);
		out->value[p] = (int16_t)Clamp(v, s_lim.range[p].min, s_lim.range[p].max);
	}
	{
		int32_t s = (int32_t)s_state.source + s_acc.delta[AUDIO_P_SOURCE] + (s_hasInfl ? s_infl.delta[AUDIO_P_SOURCE] : 0);
		out->source = (uint8_t)Wrap(s, s_lim.nSources);
	}
	if (s_acc.powerCmd != 0u)
	{
		out->power = (s_acc.powerCmd == 2u);
	}
	else if (s_hasInfl && (s_infl.powerCmd != 0u))
	{
		out->power = (s_infl.powerCmd == 2u);
	}
	if (s_acc.muteCmd != 0u)
	{
		out->mute = (s_acc.muteCmd == 2u);
	}
	else if (s_hasInfl && (s_infl.muteCmd != 0u))
	{
		out->mute = (s_infl.muteCmd == 2u);
	}
}

const audio_limits_t *AUDIO_Limits(void)
{
	return &s_lim;
}

bool AUDIO_IsConfigured(void)
{
	return s_configured;
}

void AUDIO_SetLink(bool up)
{
	if (s_link != up)
	{
		s_link = up;
		s_changed = true;
	}
}

bool AUDIO_LinkUp(void)
{
	return s_link;
}

bool AUDIO_TakeChanged(void)
{
	const bool c = s_changed;

	s_changed = false;
	return c;
}
