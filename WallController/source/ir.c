//*****************************************************
//  Copyright		: Micros and More
//					  Middachtenstraat 34, 7131BC Lichtenvoorde
//
//  Name			: ir.c
//  Application		: WallController
//  Description		: NEC infrared remote decoder
//
//  Author			: M. Stottelaar
//
//  Date			: 10-11-2026
//  Modified		:
//
//  Notes			: - IR receiver (TSOP style, active low output) on PIO0_4 = CT_INP12
//					    -> CTIMER0 capture 0 (set up in pin_mux.c).
//					  - Only FALLING edges are captured, so the decoder measures the
//					    time between the starts of two consecutive bursts. This is
//					    independent of the duty cycle / pulse stretching of the receiver.
//
//					  NEC timing (start to start of burst):
//					    leader : 9 ms burst + 4.5 ms space  = 13.5 ms
//					    repeat : 9 ms burst + 2.25 ms space = 11.25 ms
//					    bit 0  : 562 us + 562 us            = 1.125 ms
//					    bit 1  : 562 us + 1687 us           = 2.25 ms
//					  Frame = address, ~address, command, ~command; LSB first.
//					  Frame = 1 leader + 32 bits + 1 stop burst, so 34 falling edges.
//*****************************************************

//*****************************************************
//*  INCLUDE FILES
//*****************************************************
#include <stddef.h>
#include "board.h"
#include "fsl_clock.h"
#include "LPC5504.h"
#include "ir.h"

//*****************************************************
//*  DEFINED DATA
//*****************************************************

#define IR_TIMER				CTIMER0
#define IR_TIMER_IRQ			CTIMER0_IRQn
#define IR_TICKS_PER_US			1U					// timer runs at 1 MHz

#define US(x)					((uint32_t)(x) * IR_TICKS_PER_US)

#define IR_T_IDLE				US(20000)			// longer gap than this = new frame starts
#define IR_T_LEADER_MIN			US(12500)
#define IR_T_LEADER_MAX			US(14500)
#define IR_T_REPEAT_MIN			US(10000)
#define IR_T_REPEAT_MAX			US(12400)
#define IR_T_BIT0_MIN			US(900)
#define IR_T_BIT0_MAX			US(1400)
#define IR_T_BIT1_MIN			US(1900)
#define IR_T_BIT1_MAX			US(2600)

#define IR_FIFO_SIZE			4U					// must be a power of 2

typedef enum
{
	IR_ST_IDLE = 0,		// waiting for the first edge of a frame
	IR_ST_LEADER,		// first edge seen, next edge tells leader / repeat
	IR_ST_DATA			// receiving the 32 bits
} IR_STATE_T;

//*****************************************************
//*  Variables
//*****************************************************

static volatile IR_STATE_T	irState;
static uint32_t				irLastCapture;
static uint32_t				irShift;
static uint8_t				irBitCount;
static uint32_t				irLastRaw;			// last valid frame (for repeat codes)
static bool					irLastRawValid;

static volatile IR_FRAME_T	irFifo[IR_FIFO_SIZE];
static volatile uint8_t		irHead;				// written by ISR
static volatile uint8_t		irTail;				// written by main

//*****************************************************
// Local functions
//*****************************************************

/*************************************************************************/
/*!
 * \brief put a frame in the fifo (called from ISR). Drops the frame if full.
 *************************************************************************/
static void IR_Push(uint32_t raw, bool repeat)
{
	uint8_t next = (uint8_t)((irHead + 1U) & (IR_FIFO_SIZE - 1U));

	if (next == irTail)
	{
		return; // full, drop
	}

	// NEC: byte0 = addr, byte1 = ~addr (or addr high for extended NEC), byte2 = cmd, byte3 = ~cmd
	uint8_t a0 = (uint8_t)(raw);
	uint8_t a1 = (uint8_t)(raw >> 8);
	uint8_t c0 = (uint8_t)(raw >> 16);

	irFifo[irHead].raw     = raw;
	irFifo[irHead].address = ((uint8_t)(a0 ^ a1) == 0xFFU) ? a0 : (uint16_t)(a0 | (a1 << 8));
	irFifo[irHead].command = c0;
	irFifo[irHead].repeat  = repeat;
	irHead = next;
}

/*************************************************************************/
/*!
 * \brief handle one captured falling edge (called from ISR)
 *************************************************************************/
static void IR_Edge(uint32_t now)
{
	uint32_t dt = now - irLastCapture;	// unsigned: wrap-around safe
	irLastCapture = now;

	// long silence (or first edge after reset): this edge is the start of a new frame
	if ((irState == IR_ST_IDLE) || (dt > IR_T_IDLE))
	{
		irState = IR_ST_LEADER;
		return;
	}

	switch (irState)
	{
	case IR_ST_LEADER:
		if ((dt >= IR_T_LEADER_MIN) && (dt <= IR_T_LEADER_MAX))
		{
			irShift = 0;
			irBitCount = 0;
			irState = IR_ST_DATA;
		}
		else if ((dt >= IR_T_REPEAT_MIN) && (dt <= IR_T_REPEAT_MAX))
		{
			if (irLastRawValid)
			{
				IR_Push(irLastRaw, true);
			}
			irState = IR_ST_IDLE;
		}
		else
		{
			irState = IR_ST_IDLE;	// noise
		}
		break;

	case IR_ST_DATA:
	{
		uint32_t bit;

		if ((dt >= IR_T_BIT0_MIN) && (dt <= IR_T_BIT0_MAX))
		{
			bit = 0;
		}
		else if ((dt >= IR_T_BIT1_MIN) && (dt <= IR_T_BIT1_MAX))
		{
			bit = 1;
		}
		else
		{
			irState = IR_ST_IDLE;	// timing error, drop frame
			break;
		}

		irShift |= (bit << irBitCount);		// LSB first
		irBitCount++;

		if (irBitCount >= 32U)
		{
			// check command / inverted command
			if ((uint8_t)((irShift >> 16) ^ (irShift >> 24)) == 0xFFU)
			{
				irLastRaw = irShift;
				irLastRawValid = true;
				IR_Push(irShift, false);
			}
			irState = IR_ST_IDLE;
		}
		break;
	}

	default:
		irState = IR_ST_IDLE;
		break;
	}
}

//*****************************************************
// Interrupt
//*****************************************************

void CTIMER0_IRQHandler(void)
{
	if (IR_TIMER->IR & CTIMER_IR_CR0INT_MASK)
	{
		IR_TIMER->IR = CTIMER_IR_CR0INT_MASK;	// clear flag (write 1)
		IR_Edge(IR_TIMER->CR[0]);
	}
	else
	{
		IR_TIMER->IR = 0xFFU;					// clear unexpected flags
	}
	__DSB();
}

//*****************************************************
// Global functions
//*****************************************************

/*************************************************************************/
/*!
 * \brief Initializes CTIMER0: 1 MHz free running timer, capture 0 on falling edge
 *************************************************************************/
void IR_Init(void)
{
	irState = IR_ST_IDLE;
	irLastRawValid = false;
	irHead = 0;
	irTail = 0;

	CLOCK_AttachClk(kMAIN_CLK_to_CTIMER0);
	CLOCK_EnableClock(kCLOCK_Timer0);

	IR_TIMER->TCR = 0;										// stop + release reset
	IR_TIMER->CTCR = 0;										// timer mode
	IR_TIMER->PR = (SystemCoreClock / (1000000U / IR_TICKS_PER_US)) - 1U;	// 1 MHz tick
	IR_TIMER->MCR = 0;
	IR_TIMER->IR = 0xFFU;
	IR_TIMER->CCR = CTIMER_CCR_CAP0FE_MASK | CTIMER_CCR_CAP0I_MASK;	// capture on falling edge + interrupt
	IR_TIMER->TCR = CTIMER_TCR_CEN_MASK;					// start

	NVIC_ClearPendingIRQ(IR_TIMER_IRQ);
	NVIC_EnableIRQ(IR_TIMER_IRQ);
}

/*************************************************************************/
/*!
 * \brief Gets a received frame (non blocking)
 *
 * \param frame, filled when a frame is available
 *
 * \return true if a frame was available
 *************************************************************************/
bool IR_Get(IR_FRAME_T *frame)
{
	if (irTail == irHead)
	{
		return false;
	}

	frame->raw     = irFifo[irTail].raw;
	frame->address = irFifo[irTail].address;
	frame->command = irFifo[irTail].command;
	frame->repeat  = irFifo[irTail].repeat;

	irTail = (uint8_t)((irTail + 1U) & (IR_FIFO_SIZE - 1U));	// single reader / single writer: no lock needed
	return true;
}
