//*****************************************************
//  Name            : remote.c
//  Application     : WallController
//  Description     : maps NEC remote control codes to keys, see remote.h
//*****************************************************

#include "remote.h"

typedef struct
{
	uint8_t			command;
	remote_key_t	key;
} REMOTE_MAP_T;

// Pairs are (+ , -) as given: source 10/25, treble 3/1, bass 0/4, volume 26/14.
// Balance: 22 = L (towards left, negative), 24 = R (towards right, positive).
static const REMOTE_MAP_T remoteMap[] =
{
	{ 16, RK_POWER },
	{  5, RK_MUTE },
	{ 10, RK_SRC_UP },
	{ 25, RK_SRC_DOWN },
	{  3, RK_TREBLE_UP },
	{  1, RK_TREBLE_DOWN },
	{  0, RK_BASS_UP },
	{  4, RK_BASS_DOWN },
	{ 26, RK_VOL_UP },
	{ 14, RK_VOL_DOWN },
	{ 22, RK_BAL_LEFT },
	{ 24, RK_BAL_RIGHT },
};

bool REMOTE_Decode(const IR_FRAME_T *frame, remote_key_t *key)
{
	if (frame->address != REMOTE_ADDRESS)
	{
		return false;
	}
	for (uint32_t i = 0; i < (sizeof(remoteMap) / sizeof(remoteMap[0])); i++)
	{
		if (remoteMap[i].command == frame->command)
		{
			*key = remoteMap[i].key;
			return true;
		}
	}
	return false;
}

bool REMOTE_KeyAllowsRepeat(remote_key_t key)
{
	switch (key)
	{
	case RK_VOL_UP:
	case RK_VOL_DOWN:
	case RK_BASS_UP:
	case RK_BASS_DOWN:
	case RK_TREBLE_UP:
	case RK_TREBLE_DOWN:
	case RK_BAL_LEFT:
	case RK_BAL_RIGHT:
		return true;
	default:
		return false;	// power, mute and source act once per press
	}
}
