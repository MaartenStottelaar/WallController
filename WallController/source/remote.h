//*****************************************************
//  Name            : remote.h
//  Application     : WallController
//  Description     : maps NEC remote control codes (address 247) to keys
//*****************************************************

#ifndef REMOTE_H
#define REMOTE_H

#include <stdint.h>
#include <stdbool.h>
#include "ir.h"

#define REMOTE_ADDRESS		247u

typedef enum
{
	RK_NONE = 0,
	RK_POWER,
	RK_MUTE,
	RK_SRC_UP,
	RK_SRC_DOWN,
	RK_TREBLE_UP,
	RK_TREBLE_DOWN,
	RK_BASS_UP,
	RK_BASS_DOWN,
	RK_VOL_UP,
	RK_VOL_DOWN,
	RK_BAL_LEFT,
	RK_BAL_RIGHT
} remote_key_t;

// true and *key set when the frame is from our remote and the code is known
bool REMOTE_Decode(const IR_FRAME_T *frame, remote_key_t *key);

// keys that keep acting while the button is held (NEC repeat codes)
bool REMOTE_KeyAllowsRepeat(remote_key_t key);

#endif /* REMOTE_H */
