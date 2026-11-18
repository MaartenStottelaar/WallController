//*****************************************************
//  Name            : comms.h
//  Application     : WallController
//  Description     : RS485 application protocol (see proto.h): frame receiver, command handler and
//                    link supervision. The RPi polls with EXCHANGE; this module answers.
//                    Needs RS485_Init() and AUDIO_Init() first.
//*****************************************************

#ifndef COMMS_H
#define COMMS_H

#include <stdint.h>

// diagnostics: add g_commsStats to the debugger's Expressions view
typedef struct
{
	uint32_t	bytes;			// bytes taken from the ring buffer
	uint32_t	syncDiscard;	// bytes thrown away while waiting for a silent bus
	uint32_t	crcErr;			// complete frames with a wrong CRC
	uint32_t	lenErr;			// LEN field larger than the maximum
	uint32_t	framesOk;		// frames with a good CRC
	uint32_t	otherAddr;		// ... of which not for this node
	uint32_t	replies;		// replies sent
	uint32_t	lastCmd;		// command byte of the last good frame for this node
	uint32_t	uartErr;		// UART framing/noise/overrun errors (wrong baud rate or polarity, noise)
	uint32_t	overflow;		// ring buffer overflows
} comms_stats_t;

extern volatile comms_stats_t g_commsStats;

// the last 64 raw bytes received: g_commsRaw[(g_commsRawCount - 1) % 64] is the newest
#define COMMS_RAW_SIZE	64u
extern volatile uint8_t		g_commsRaw[COMMS_RAW_SIZE];
extern volatile uint32_t	g_commsRawCount;

void COMMS_Init(void);

// call from SysTick_Handler (1 ms)
void COMMS_Tick1ms(void);

// call often from the main loop: handles received bytes, answers requests, supervises the link
void COMMS_Process(void);

#endif /* COMMS_H */
