/*
 * Copyright 2016-2026 NXP
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/**
 * @file    WallController.c
 * @brief   Application entry point.
 */
#include <stdio.h>
#include "board.h"
#include "peripherals.h"
#include "pin_mux.h"
#include "clock_config.h"
#include "LPC5504.h"
#include "fsl_debug_console.h"
#include "display.h"
#include "i2cx.h"
#include "SoftTimer.h"
#include "ir.h"
#include "encoder.h"
#include "audio.h"
#include "ui.h"
#include "rs485.h"
#include "comms.h"
#include "nodeaddr.h"
#include "opto.h"
#include "use.h"


/* TODO: insert other include files here. */
// File must be programmed at address 0x4000 to use with bootloader
// file must be programmed with PY tool to set correct meta data

//*****************************************************
// \brief handles the system tick
//
// \param
//
// \return
//*****************************************************


volatile uint32_t g_msTick;

void SysTick_Handler(void)
{
	g_msTick++;
	SFTTMR_Service();
	ENC_Tick1ms();
	UI_Tick1ms();
	RS485_Tick1ms();
	COMMS_Tick1ms();
	OPTO_Tick1ms();
}
/* TODO: insert other definitions and declarations here. */

/*
 * @brief   Application entry point.
 */
int main(void) {

    /* Init board hardware. */
    BOARD_InitBootPins();
    BOARD_InitBootClocks();
    BOARD_InitBootPeripherals();
#ifndef BOARD_INIT_DEBUG_CONSOLE_PERIPHERAL
    /* Init FSL debug console. */
    BOARD_InitDebugConsole();
#endif

	SystemCoreClockUpdate();
	OPTO_Init();				// before the SysTick starts: it samples the opto input
	SysTick_Config(SystemCoreClock / 1000);
#ifdef WC_DEBUG_TICK
	PRINTF("SystemCoreClock=%u Hz, SysTick LOAD=%u\r\n", (unsigned)SystemCoreClock, (unsigned)SysTick->LOAD);
#endif

    DISPLAY_Init();

    DISPLAY_Splash();

    PRINTF("Hello World\r\n");

    IR_Init();
    ENC_Init();

    AUDIO_Init();
    UI_Init();
    NODEADDR_Init();			// bus address from the DIP switch, before the first frame
    COMMS_Init();
    RS485_Init();

    IR_FRAME_T irFrame;

    while(1) {
        /* RS485: answer the RPi first, it is the most time critical */
        COMMS_Process();

        if (IR_Get(&irFrame))
        {
#ifdef WC_DEBUG_INPUT
            PRINTF("IR addr=0x%04X cmd=0x%02X%s\r\n", irFrame.address, irFrame.command,
                   irFrame.repeat ? " (repeat)" : "");
#endif
            UI_OnIr(&irFrame);
        }

        int32_t encDelta = ENC_GetDelta();
        if (encDelta != 0)
        {
#ifdef WC_DEBUG_INPUT
            PRINTF("ENC delta=%ld\r\n", (long)encDelta);
#endif
            UI_OnEncoderDelta(encDelta);
        }

        ENC_EVENT_T encEvt;
        while ((encEvt = ENC_GetEvent()) != ENC_EVT_NONE)
        {
#ifdef WC_DEBUG_INPUT
            PRINTF("ENC button event=%d\r\n", (int)encEvt);
#endif
            UI_OnEncoderEvent(encEvt);
        }

        COMMS_Process();
        OPTO_Process();	/* on/off from the optocoupler: only a change switches the zone */
        UI_Process();	/* menu timeout + display (the display blocks for tens of ms) */

#ifdef WC_DEBUG_TICK
        {
            static uint32_t lastTick;
            if ((g_msTick - lastTick) >= 1000u)
            {
                lastTick += 1000u;
                PRINTF("[TICK] %u s\r\n", (unsigned)(lastTick / 1000u));
            }
        }
#endif
    }
    return 0 ;
}
