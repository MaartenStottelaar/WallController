//*****************************************************
//  Name            : bootreq.c
//  Application     : WallController
//  Description     : see bootreq.h
//*****************************************************

#include <stdint.h>
#include "fsl_device_registers.h"
#include "bootreq.h"

// must match bl_config.h of the bootloader
#define BL_REQUEST_ADDR		0x04003FF0u
#define BL_REQUEST_MAGIC	0xB007B007u

void BOOTREQ_RebootToBootloader(void)
{
	*(volatile uint32_t *)BL_REQUEST_ADDR = BL_REQUEST_MAGIC;
	__DSB();
	NVIC_SystemReset();
	for (;;)
	{
	}
}
