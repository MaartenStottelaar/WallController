//*****************************************************
//  Name            : nodeaddr.h
//  Application     : WallController
//  Description     : bus address of this wall controller from the DIP switch.
//
//  DIP1..DIP3 (PIO0_25, PIO0_22, PIO0_21) are low-active: switch ON = 1.
//  DIP1 = bit 0, DIP2 = bit 1, DIP3 = bit 2   ->   value 0..7   ->   address 1..8
//  The pins are set up as inputs with pull-up by BOARD_InitPins (pin_mux.c).
//*****************************************************

#ifndef NODEADDR_H
#define NODEADDR_H

#include <stdint.h>

void NODEADDR_Init(void);			// reads the DIP switch once (call after BOARD_InitPins)
uint8_t NODEADDR_Get(void);			// bus address 1..8

#endif /* NODEADDR_H */
