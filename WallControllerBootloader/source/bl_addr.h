#ifndef BL_ADDR_H
#define BL_ADDR_H

#include <stdint.h>

/* Busadres uit de DIP-switch (laag actief): DIP1 = PIO0_25 (bit 0), DIP2 = PIO0_22 (bit 1),
 * DIP3 = PIO0_21 (bit 2); waarde 0..7 geeft adres 1..8. Zelfde regel als in de applicatie
 * (nodeaddr.c), zodat de RPi bootloader en applicatie op hetzelfde adres vindt.
 * De pinnen staan door BOARD_InitBootPins als ingang met pull-up. */
void    BlAddr_Init(void);   /* na BOARD_InitBootPins */
uint8_t BlAddr_Get(void);

#endif
