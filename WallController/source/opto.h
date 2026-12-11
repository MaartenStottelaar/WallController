//*****************************************************
//  Name            : opto.h
//  Application     : WallController
//  Description     : on/off input from an optocoupler (HWVER0, PIO0_9).
//
//  The wall controller follows the opto: a change from off to on switches the zone on, a
//  change from on to off switches it off, as if the user pressed the power key. Only the
//  CHANGES are used: the level itself is never imposed, so the zone can always be switched
//  by the remote, the encoder or MQTT, whatever the opto says.
//
//  The opto may be driven by a 100 Hz source (rectified mains). Then the pin is not a clean
//  level: it follows the 100 Hz, with dark gaps around the zero crossings. The input is
//  therefore read as "on" when it was active at least once in the last OPTO_HOLD_MS (the
//  gaps are shorter than that) and a new state must last OPTO_DEBOUNCE_MS before it counts.
//  The pin is sampled every ms (SysTick) and on every pass of the main loop, so a short
//  pulse is not lost while the display blocks the main loop.
//
//  The state at power-up is the reference, not a change: a wall controller that starts
//  while the opto is on does not switch the zone on by itself.
//*****************************************************

#ifndef OPTO_H
#define OPTO_H

#include <stdint.h>
#include <stdbool.h>

// pin level while the opto conducts: 0 = the opto pulls the (pulled-up) pin low
#ifndef OPTO_ACTIVE_LEVEL
#define OPTO_ACTIVE_LEVEL	0u
#endif
// the input counts as on while it was active this recently (more than the dark gap of 100 Hz)
#ifndef OPTO_HOLD_MS
#define OPTO_HOLD_MS		50u
#endif
// a new state must last this long before it is accepted
#ifndef OPTO_DEBOUNCE_MS
#define OPTO_DEBOUNCE_MS	100u
#endif

void OPTO_Init(void);			// after BOARD_InitBootPins
void OPTO_Tick1ms(void);		// from the SysTick handler
void OPTO_Process(void);		// from the main loop: passes a change on to the audio model
bool OPTO_IsOn(void);			// accepted state (for the debugger and the display)

extern volatile uint32_t g_optoChanges;	// number of accepted changes since the start

#endif /* OPTO_H */
