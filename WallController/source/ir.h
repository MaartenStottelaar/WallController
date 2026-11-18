//*****************************************************
//  Copyright		: Micros and More
//					  Middachtenstraat 34, 7131BC Lichtenvoorde
//
//  Name			: ir.h
//  Application		: WallController
//  Description		: NEC infrared remote decoder (CTIMER0, capture 0, PIO0_4)
//
//  Author			: M. Stottelaar
//
//  Date			: 10-11-2026
//  Modified		:
//*****************************************************

#ifndef IR_H
#define IR_H

#include <stdint.h>
#include <stdbool.h>

//*****************************************************
//*  DEFINED DATA
//*****************************************************

typedef struct
{
	uint32_t	raw;		// complete 32 bit frame as received (first bit received = bit 0)
	uint16_t	address;	// address (8 bit for standard NEC, 16 bit for extended NEC)
	uint8_t		command;	// command
	bool		repeat;		// true: key is held down (repeat code, address/command are those of the last frame)
} IR_FRAME_T;

//*****************************************************
//*  Global functions
//*****************************************************

// Initializes CTIMER0 + capture interrupt. Pin mux / input mux must already be set (pin_mux.c).
void IR_Init(void);

// Non blocking. Returns true and fills *frame if a new frame / repeat code is available.
bool IR_Get(IR_FRAME_T *frame);

#endif
