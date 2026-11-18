//*****************************************************
//  Name            : rs485.h
//  Application     : WallController
//  Description     : RS485 on FLEXCOMM1 (USART1): RXD = PIO0_13, TXD = PIO0_14, DE/RE = PIO0_20 (GPIO).
//                    Receiving is interrupt driven into a ring buffer (the main loop can be busy
//                    with the display for tens of ms), sending is blocking.
//                    Pins are set up by BOARD_InitBootPins (pin_mux.c).
//*****************************************************

#ifndef RS485_H
#define RS485_H

#include <stdint.h>
#include <stdbool.h>

void RS485_Init(void);

// call from SysTick_Handler (1 ms)
void RS485_Tick1ms(void);

// non blocking: next received byte
bool RS485_GetByte(uint8_t *byte);

// ms since the last received byte (saturates)
uint32_t RS485_IdleMs(void);

// blocking; drives DE/RE and releases the bus after the last stop bit
void RS485_Send(const uint8_t *data, uint32_t len);

// diagnostics: UART errors (framing / noise / overrun: wrong baud rate, polarity, noise)
uint32_t RS485_RxErrors(void);

// diagnostics: bytes lost because the ring buffer was full (main loop too slow)
uint32_t RS485_RxOverflow(void);

#endif /* RS485_H */
