//*****************************************************
//  Copyright		: Dare!!
//					  Woerden
//
//  Name			: Softtimer
//  Application		: 
//  Description		: timer array
//
//  Author			: M. Stottelaar
//
//  Date			: 28-12-2015 (Initial program)
//  Modified		: 
//*****************************************************



#ifndef SFTTMR_H
#define SFTTMR_H

#include "stdint.h"
#include "stdbool.h"
/*-------------------------------------------------------------------------*/
/* global defines                                                          */
/*-------------------------------------------------------------------------*/


// number of ticks per 1 mseconds 
#define SYSTICK             1

// number of ticks for t mseconds
#define SFTTMR_CALC(t)	      (t * SYSTICK)


// define the software timer ID's	 

#define TMR_GPP		            	0	    // general purpose wait
#define TMR_CONTROL_1SEC			1
#define TMR_MNU_STATUS				2
#define TMR_CALIBRATE				3
#define TMR_FILTER_WARNING			4
#define TMR_KID_SCANNER				5
#define NOF_SWTIMERS             	6   	// number of software timers


#define SFTTMR_TMRLOAD_1MS	        	SFTTMR_CALC(1)     	// 1 Milliseconds
#define SFTTMR_TMRLOAD_5MS	        	SFTTMR_CALC(5)     	// 5 Milliseconds
#define SFTTMR_TMRLOAD_10MS	        	SFTTMR_CALC(10)     // 10 Milliseconds
#define SFTTMR_TMRLOAD_20MS	        	SFTTMR_CALC(20)     // 20 Milliseconds
#define SFTTMR_TMRLOAD_30MS	        	SFTTMR_CALC(30)     // 30 Milliseconds
#define SFTTMR_TMRLOAD_40MS	        	SFTTMR_CALC(40)     // 40 Milliseconds
#define SFTTMR_TMRLOAD_50MS	        	SFTTMR_CALC(50)     // 50 Milliseconds
#define SFTTMR_TMRLOAD_100MS            SFTTMR_CALC(100)    // 100 Milliseconds
#define SFTTMR_TMRLOAD_200MS            SFTTMR_CALC(200)    // 200 Milliseconds
#define SFTTMR_TMRLOAD_500MS            SFTTMR_CALC(500)    // 500 Milliseconds
#define SFTTMR_TMRLOAD_1S               SFTTMR_CALC(1000)   // 1 second
#define SFTTMR_TMRLOAD_2S               SFTTMR_CALC(2000)   // 2 seconds
#define SFTTMR_TMRLOAD_5S               SFTTMR_CALC(5000)   // 5 seconds
#define SFTTMR_TMRLOAD_10S              SFTTMR_CALC(10000)  // 10 seconds
#define SFTTMR_TMRLOAD_30S              SFTTMR_CALC(30000)  // 30 seconds
#define SFTTMR_TMRLOAD_60S              SFTTMR_CALC(60000)  // 60 seconds

/*-------------------------------------------------------------------------*/
/* export global variables (interface)                                     */
/*-------------------------------------------------------------------------*/

/*-------------------------------------------------------------------------*/
/* export global routines                                                  */
/*-------------------------------------------------------------------------*/

extern void SFTTMR_Service(void);
extern void SFTTMR_Init(void);
extern void SFTTMR_Start(uint8_t timerID, uint32_t reloadValue);
extern void SFTTMR_Stop(uint8_t timerID);
extern void SFTTMR_Clear(uint8_t timerID);
//extern void TimerProcess(void);
extern bool SFTTMR_Expired(uint8_t timerID);
extern bool SFTTMR_ExpiredPeriodically(uint8_t timerID,uint32_t reloadValue);
// shortcut for simple wait
#define SFTTMR_WAIT(x)	SFTTMR_Start(TMR_GPP, x); while (!SFTTMR_Expired(TMR_GPP)); SFTTMR_Stop(TMR_GPP)

#endif /* SOFTTIMER_H */

/* ----  End Of File  -----------------------------------------------------*/
