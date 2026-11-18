//*****************************************************
//  Copyright		: Micros and More
//					  Middachtenstraat 34, 7131BC Lichtenvoorde
//
//  Name			: display.c
//  Application		: 
//  Description		: handles the oled display
//
//  Author			: M. Stottelaar
//
//  Date			: 19-12-2021
//  Modified		: 
//*****************************************************


// Compiler

// Processor

// Notes

#ifndef DISPLAY_H
#define DISPLAY_H
						   

//*****************************************************
//*  INCLUDE FILES
//*****************************************************

#include <stdint.h>
#include <stdbool.h>
#include "audio.h"
#include "ui.h"
//*****************************************************
//*  DEFINED DATA
//*****************************************************


//*****************************************************
//*  Variables
//*****************************************************

extern uint8_t altLogo[];

//*****************************************************
//*  Function Prototyping
//*****************************************************

int DISPLAY_Test(void);
void DISPLAY_Init(void);
void DISPLAY_Splash(void);
void DISPLAY_Version(void);
void DISPLAY_Slider(int x, int y, int w, int h, int min, int max, int value);
void DISPLAY_Waiting(bool linkUp, bool configured);
void DISPLAY_Off(void);
void DISPLAY_Rest(const audio_state_t *state, const audio_limits_t * limits, const char * sourceName);
void DISPLAY_Menu(ui_item_t item, const audio_state_t *state, const audio_limits_t * limits, const char * sourceName);

#endif
