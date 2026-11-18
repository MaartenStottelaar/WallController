//*****************************************************
//  Name            : nodeaddr.c
//  Application     : WallController
//  Description     : bus address from the DIP switch, see nodeaddr.h
//*****************************************************

#include "nodeaddr.h"
#include "proto.h"
#include "fsl_gpio.h"
#include "pin_mux.h"

static uint8_t s_addr = WC_NODE_ADDRESS;	// fallback until NODEADDR_Init has run

static uint32_t DipOn(uint32_t port, uint32_t pin)
{
	return (GPIO_PinRead(GPIO, port, pin) == 0u) ? 1u : 0u;	// low active
}

void NODEADDR_Init(void)
{
	uint32_t v = 0;

	v |= DipOn(BOARD_INITPINS_DIP1_PORT, BOARD_INITPINS_DIP1_PIN) << 0;
	v |= DipOn(BOARD_INITPINS_DIP2_PORT, BOARD_INITPINS_DIP2_PIN) << 1;
	v |= DipOn(BOARD_INITPINS_DIP3_PORT, BOARD_INITPINS_DIP3_PIN) << 2;
	s_addr = (uint8_t)(v + 1u);
}

uint8_t NODEADDR_Get(void)
{
	return s_addr;
}
