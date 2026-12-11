//*****************************************************
//  Copyright		: Micros and More
//					  Middachtenstraat 34, 7131BC Lichtenvoorde
//
//  Name			: hwver.c
//  Application		:
//  Description		: hardware version
//
//  Author			: M. Stottelaar
//
//  Date			: 1-11-2025
//  Modified		:
//*****************************************************


// Compiler

// Processor

// Notes


//*****************************************************
//*  Configuration registers
//*****************************************************

						   
//*****************************************************
//*  INCLUDE FILES
//*****************************************************

#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include "fsl_gpio.h"
#include "pin_mux.h"
#include "hwver.h"
#include "fsl_common.h"

//*****************************************************
//*  DEFINED DATA
//*****************************************************


//*****************************************************
//*  Variables
//*****************************************************


//*****************************************************
//*  Function Prototyping
//*****************************************************



//*****************************************************
// Local functions
//*****************************************************

/*************************************************************************/
/*!
 * \brief
 *
 * \param none
 *
 * \return int/nothing
 *************************************************************************/


/*************************************************************************/
/*!
 * \brief
 *
 * \param none
 *
 * \return int/nothing
 *************************************************************************/

//*****************************************************
// Global functions
//*****************************************************

/*************************************************************************/
/*!
 * \brief Initializes hardware version
 *
 * \param none
 *
 * \return always true
 *************************************************************************/

bool HWVER_Init(void)
{
	// nothing to do, pins are already initialized in pinmux
	return true;
}


/*************************************************************************/
/*!
 * \brief Sets/resets the relay
 *
 * \param
 *
 * \return
 *************************************************************************/

// NOTE: HWVER0 (PIO0_9) is now the optocoupler input of opto.c, so bit 0 of this code is no
// longer a hardware version. HWVER_Get() is not used anywhere at the moment.
uint8_t HWVER_Get(void)
{
	uint8_t tmp= 0;

	if (!GPIO_PinRead(BOARD_INITPINS_HWVER0_GPIO, BOARD_INITPINS_HWVER0_PORT, BOARD_INITPINS_HWVER0_PIN)) {
		tmp+= 1;
	}
	if (!GPIO_PinRead(BOARD_INITPINS_HWVER1_GPIO, BOARD_INITPINS_HWVER1_PORT, BOARD_INITPINS_HWVER1_PIN)) {
		tmp+= 2;
	}
	return tmp;
}


