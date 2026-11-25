//*****************************************************
//  Name            : rs485.c
//  Application     : WallController
//  Description     : RS485 driver, see rs485.h
//*****************************************************

#include "rs485.h"
#include "proto.h"

#include "board.h"
#include "pin_mux.h"
#include "fsl_clock.h"
#include "fsl_common.h"
#include "fsl_flexcomm.h"
#include "fsl_gpio.h"
#include "fsl_usart.h"

#define RS485_USART			USART1
#define RS485_FLEXCOMM_IDX	1U
#define RS485_IRQ			FLEXCOMM1_IRQn
#define RS485_RING_SIZE		512u		// power of 2, > the largest frame
#define RS485_TURNAROUND_MS	3u			// 1 ms ticks after the last received byte: at least 2 ms

#define RS485_ERR_FLAGS		(kUSART_RxError | kUSART_FramingErrorFlag | kUSART_NoiseErrorFlag | kUSART_ParityErrorFlag)

static volatile uint8_t		s_ring[RS485_RING_SIZE];
static volatile uint16_t	s_head;			// written by the ISR
static volatile uint16_t	s_tail;			// written by the main loop
static volatile uint32_t	s_idleMs;
static volatile uint32_t	s_errors;
static volatile uint32_t	s_overflow;

static inline void DeRe(bool transmit)
{
	GPIO_PinWrite(BOARD_INITPINS_DE_RE_GPIO, BOARD_INITPINS_DE_RE_PORT, BOARD_INITPINS_DE_RE_PIN, transmit ? 1U : 0U);
}

// FLEXCOMM interrupt (via the SDK's FLEXCOMM1_DriverIRQHandler dispatcher)
static void RS485_IrqHandler(void *base, void *handle)
{
	(void)handle;
	USART_Type *u = (USART_Type *)base;

	for (;;)
	{
		const uint32_t flags = USART_GetStatusFlags(u);

		if (flags & RS485_ERR_FLAGS)
		{
			USART_ClearStatusFlags(u, RS485_ERR_FLAGS);
			s_errors++;
		}
		if (!(flags & kUSART_RxFifoNotEmptyFlag))
		{
			break;
		}
		{
			const uint8_t b = USART_ReadByte(u);
			const uint16_t next = (uint16_t)((s_head + 1u) & (RS485_RING_SIZE - 1u));

			s_idleMs = 0;
			if (next != s_tail)
			{
				s_ring[s_head] = b;
				s_head = next;
			}
			else
			{
				s_overflow++;
			}
		}
	}
	__DSB();
}

void RS485_Init(void)
{
	usart_config_t cfg;

	s_head = s_tail = 0;
	s_idleMs = 0;
	s_errors = 0;
	s_overflow = 0;
	DeRe(false);

	CLOCK_AttachClk(kFRO12M_to_FLEXCOMM1);
	USART_GetDefaultConfig(&cfg);
	cfg.baudRate_Bps = WC_BAUDRATE;		// 8N1
	cfg.enableTx = true;
	cfg.enableRx = true;
	(void)USART_Init(RS485_USART, &cfg, CLOCK_GetFlexCommClkFreq(RS485_FLEXCOMM_IDX));

	FLEXCOMM_SetIRQHandler(RS485_USART, RS485_IrqHandler, NULL);
	USART_EnableInterrupts(RS485_USART, kUSART_RxLevelInterruptEnable | kUSART_RxErrorInterruptEnable);
	NVIC_ClearPendingIRQ(RS485_IRQ);
	EnableIRQ(RS485_IRQ);
}

void RS485_Tick1ms(void)
{
	if (s_idleMs < 0xFFFFFFFFu)
	{
		s_idleMs++;
	}
}

bool RS485_GetByte(uint8_t *byte)
{
	if (s_tail == s_head)
	{
		return false;
	}
	*byte = s_ring[s_tail];
	s_tail = (uint16_t)((s_tail + 1u) & (RS485_RING_SIZE - 1u));
	return true;
}

uint32_t RS485_IdleMs(void)
{
	return s_idleMs;
}

uint32_t RS485_RxErrors(void)
{
	return s_errors;
}

uint32_t RS485_RxOverflow(void)
{
	return s_overflow;
}

void RS485_Send(const uint8_t *data, uint32_t len)
{
	// turnaround time: give the master time to release the bus before we drive it
	while (s_idleMs < RS485_TURNAROUND_MS)
	{
	}
	DeRe(true);
	for (uint32_t i = 0; i < len; i++)
	{
		while (!(USART_GetStatusFlags(RS485_USART) & kUSART_TxFifoNotFullFlag))
		{
		}
		USART_WriteByte(RS485_USART, data[i]);
	}
	// wait for the last stop bit before releasing the bus
	while (!(USART_GetStatusFlags(RS485_USART) & kUSART_TxIdleFlag))
	{
	}
	DeRe(false);

	// drop anything that arrived while sending (echo of a transceiver that is not blanked)
	DisableIRQ(RS485_IRQ);
	s_tail = s_head;
	s_idleMs = 0;
	EnableIRQ(RS485_IRQ);
}
