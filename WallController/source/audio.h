//*****************************************************
//  Name            : audio.h
//  Application     : WallController
//  Description     : model of the audio state of this zone.
//
//  The RPi owns the real state. This module holds
//    - the last state and the limits received from the RPi,
//    - the user's pending changes (not yet processed by the RPi), used to show the result
//      immediately (optimistic display) and to build the batch that is sent to the RPi.
//  No hardware access: UI and communication both run in the main loop.
//*****************************************************

#ifndef AUDIO_H
#define AUDIO_H

#include <stdint.h>
#include <stdbool.h>
#include "proto.h"

typedef enum
{
	AUDIO_P_VOLUME = 0,
	AUDIO_P_BASS,
	AUDIO_P_TREBLE,
	AUDIO_P_BALANCE,
	AUDIO_P_SOURCE,			// cyclic, no range
	AUDIO_P_COUNT
} audio_param_t;

#define AUDIO_NUM_RANGED	4u	// parameters with a min/max range (everything before AUDIO_P_SOURCE)

typedef struct
{
	int16_t min;
	int16_t max;
} audio_range_t;

typedef struct
{
	uint8_t		nSources;		// 1 .. WC_MAX_SOURCES
	uint8_t		restTimeoutS;	// 0 = default (5 s)
	audio_range_t range[AUDIO_NUM_RANGED];
} audio_limits_t;

typedef struct
{
	bool		power;
	bool		mute;
	uint8_t		source;
	int16_t		value[AUDIO_NUM_RANGED];	// indexed by AUDIO_P_VOLUME .. AUDIO_P_BALANCE
} audio_state_t;

// pending changes, also the content of the batch sent to the RPi
typedef struct
{
	int8_t		delta[AUDIO_P_COUNT];
	uint8_t		powerCmd;		// 0 none, 1 off, 2 on
	uint8_t		muteCmd;		// 0 none, 1 unmute, 2 mute
} audio_batch_t;

void AUDIO_Init(void);

// ---- from the RPi ----------------------------------------------------------------------------
void AUDIO_SetConfig(const audio_limits_t *limits, const audio_state_t *state);	// also drops pending input
void AUDIO_SetState(const audio_state_t *state);
void AUDIO_BatchAck(uint8_t ack);					// RPi has processed batch 'ack'
void AUDIO_SetName(uint8_t index, const char *name, uint8_t len);
void AUDIO_SetNamesVersion(uint8_t version);

// ---- to the RPi ------------------------------------------------------------------------------
// Returns true when a batch is in flight (it stays the same until acknowledged).
bool AUDIO_TakeBatch(audio_batch_t *batch, uint8_t *seq);

// ---- from the user interface -----------------------------------------------------------------
void AUDIO_Adjust(audio_param_t param, int32_t steps);	// ignored until configured
void AUDIO_SetPower(bool on);
void AUDIO_SetMute(bool mute);

// ---- queries ---------------------------------------------------------------------------------
void AUDIO_GetShown(audio_state_t *state);			// RPi state + pending changes, clamped to the limits
const audio_limits_t *AUDIO_Limits(void);
const char *AUDIO_Name(uint8_t source);				// "" when unknown
uint8_t AUDIO_NamesVersion(void);
bool AUDIO_IsConfigured(void);

void AUDIO_SetLink(bool up);						// set by the communication layer
bool AUDIO_LinkUp(void);

// true once after anything changed that the display should show
bool AUDIO_TakeChanged(void);

#endif /* AUDIO_H */
