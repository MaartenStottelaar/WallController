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



//*****************************************************
//*  INCLUDE FILES
//*****************************************************
#include <stdbool.h>
#include "SoftTimer.h"

/* define software timer */
typedef struct Q
{
  bool			enable;     /* set if enabled */
  bool			expired;    /* set when the timer expired (set in ISR, cleared in main program) */
  uint32_t		loadvalue;  /* value to load the timer */
  uint32_t		value;      /* timer value */
} T_TIMERS;


/*-------------------------------------------------------------------------*/
/* local variable definitions (static)                                     */
/*-------------------------------------------------------------------------*/
static T_TIMERS SwTimers[NOF_SWTIMERS];

/*-------------------------------------------------------------------------*/
/* local routines (prototyping) (static)                                   */
/*-------------------------------------------------------------------------*/

/*-------------------------------------------------------------------------*/
/*                         start of code                                   */
/*-------------------------------------------------------------------------*/

/*************************************************************************/
/*!
 * \brief SFTTMR_Service, service timers (normally called from ISR)
 *
 * \param None
 *
 * \return None
 *************************************************************************/
void SFTTMR_Service(void)
{
	uint8_t		TimerCounter;

	/* check software timers */
	for (TimerCounter = 0; TimerCounter < NOF_SWTIMERS; TimerCounter++)
	{
		if ( SwTimers[TimerCounter].enable ) 
		{
			SwTimers[TimerCounter].value--;         /* decrement software timer */
			if (SwTimers[TimerCounter].value == 0)   /* Expired? */
			{
				SwTimers[TimerCounter].expired = true;  /* set flag */
				SwTimers[TimerCounter].value = SwTimers[TimerCounter].loadvalue;  /* reload timer */
			}
		}
	}
}

/*************************************************************************/
/*!
 * \brief SFTTMR_Init, init soft timers
 *
 * \param None
 *
 * \return None
 *************************************************************************/
void SFTTMR_Init( void )
{
  uint8_t i;

  for (i = 0; i < NOF_SWTIMERS; i++)
	{
    SwTimers[i].enable = false;  /* disable timer */
    SwTimers[i].expired = false;   /* timer has not expired */
    /* note: no need to clear the rest of the variables in the structure */
  }
}

/*************************************************************************/
/*!
 * \brief SFTTMR_Start, start a soft timer
 *
 * \param None
 *
 * \return None
 *************************************************************************/
void SFTTMR_Start(uint8_t timerID, uint32_t reloadvalue)
{
  SwTimers[timerID].value = reloadvalue;
  SwTimers[timerID].loadvalue = reloadvalue;
  SwTimers[timerID].enable = true; /* enable the timer */
  SwTimers[timerID].expired = false; /* not expired yet */
}

/*************************************************************************/
/*!
 * \brief SFTTMR_Stop, stop a soft timer
 *
 * \param None
 *
 * \return None
 *************************************************************************/
void SFTTMR_Stop(uint8_t timerID)
{
  SwTimers[timerID].expired = false;  /* clear flag */
  SwTimers[timerID].enable = false; /* stop the timer */
}

/*************************************************************************/
/*!
 * \brief SFTTMR_Expired, check if a soft timer has expired
 *
 * \param None
 *
 * \return true | false; true if expired
 *************************************************************************/
bool SFTTMR_Expired(uint8_t timerID)
{

  if ( (SwTimers[timerID].expired) &&  (SwTimers[timerID].enable))
  {
    return true;
  }
  return false;
}

/*************************************************************************/
/*!
 * \brief SFTTMR_ExpiredPeriodically, check if a soft timer has expired,
 *						and restart if expired
 *
 * \param None
 *
 * \return true | false; true if expired
 *************************************************************************/
bool SFTTMR_ExpiredPeriodically(uint8_t timerID,uint32_t reloadvalue)
{
	bool timerExpired = false;
	
	if (!SwTimers[timerID].enable) /* timer not started yet */
	{
		SFTTMR_Start(timerID, reloadvalue);
		return false; /* timer just started, not expired yet */
	}
	
	timerExpired = SFTTMR_Expired(timerID);
	
	if (timerExpired)
	{
		/* restart the timer for the next period */
		SFTTMR_Start(timerID, reloadvalue);
	}
	
	return timerExpired;
}

/*************************************************************************/
/*!
 * \brief SFTTMR_Clear, clear a soft timer
 *
 * \param None
 *
 * \return None
 *************************************************************************/
void SFTTMR_Clear(uint8_t timerID)
{
 SwTimers[timerID].expired = false;  /* clear flag */
}


/* ----  End Of File  -----------------------------------------------------*/

