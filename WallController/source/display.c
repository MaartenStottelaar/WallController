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

// Notes Font list: https://github.com/olikraus/u8g2/wiki/fntlist12

						   
//*****************************************************
//*  INCLUDE FILES
//*****************************************************

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include "u8g2.h"
#include <stdint.h>
#include <string.h>
#include "i2cx.h"
#include "SoftTimer.h"
#include "fsl_debug_console.h"
#include "Alba_Flow_logo_1.h"
//#include "parameters.h"
#include "version.h"
#include "hwver.h"
//#include "watchdog.h"
#include "use.h"
#include "fsl_gpio.h"
#include "pin_mux.h"
#include "audio.h"
#include "ui.h"
#include "logo_house.h"


//*****************************************************
//*  DEFINED DATA
//*****************************************************

//*****************************************************
//*  Typedef
//*****************************************************


//*****************************************************
//*  Variables
//*****************************************************



//*****************************************************
//*  Function Prototyping
//*****************************************************



//*****************************************************
//*  Function area
//*****************************************************

//*****************************************************
// Local functions
//*****************************************************

// my I2C address for the display
#define OLED_I2C_ADDR  (0x3C)
#define X_OFFSET 			0
#define DISPLAY_WIDTH		102
#define DISPLAY_HEIGHT		64

uint8_t altLogo[1024]= {0};

static char displayBuf[65];


static uint8_t u8x8_byte_hw_i2c(u8x8_t *u8x8,
                                uint8_t msg,
                                uint8_t arg_int,
                                void *arg_ptr)
{
	static uint8_t buffer[32];
	    static uint8_t buf_idx;
	    uint8_t *data;

    switch (msg)
    {
        case U8X8_MSG_BYTE_INIT:
            I2CX_Init(I2C3);
            break;

        case U8X8_MSG_BYTE_SEND:
        	data = (uint8_t *)arg_ptr;
        	        while (arg_int--)
        	            buffer[buf_idx++] = *data++;
            break;

        case U8X8_MSG_BYTE_START_TRANSFER:
        	 buf_idx = 0;
        	        //buffer[buf_idx++] = (u8x8->display_info->chip_enable_level ? 0x40 : 0x00);
        	        // 0x00 = commando, 0x40 = data
        	        break;
        case U8X8_MSG_BYTE_END_TRANSFER:

#ifdef DISPLAY_DEBUG
        	status_t result;
			result= I2CX_Write(I2C3, OLED_I2C_ADDR, buffer, buf_idx);
			if (result != 0)
			{
				PRINTF("I2C error display %u\r\n", result);
			} else {
				PRINTF("I2C ok!\r\n");
			}
#else
        	I2CX_Write(I2C3, OLED_I2C_ADDR, buffer, buf_idx);
#endif
        	            break;
        default:
            return 0;
    }
    return 1;
}

static uint8_t u8x8_gpio_and_delay(u8x8_t *u8x8,
                                   uint8_t msg,
                                   uint8_t arg_int,
                                   void *arg_ptr)
{
    switch (msg)
    {
        case U8X8_MSG_DELAY_MILLI:
        	SFTTMR_WAIT(arg_int);
            break;
        case U8X8_MSG_GPIO_AND_DELAY_INIT:
        case U8X8_MSG_GPIO_RESET:
        default:
            break;
    }
    return 1;
}

// -----------------------------------------------------

u8g2_t u8g2;


//*****************************************************
// \brief Draws a 'bar'
//
// \param
//
// \return
//*****************************************************

void DrawBar(uint8_t x, uint8_t y, uint8_t height, uint8_t length, uint8_t value)
{
	u8g2_DrawFrame(&u8g2, x, y, length, height);
	// calculate percentage of fill
	uint8_t fill= value * length / 100;
	if (fill < 2) {
		fill= 2;
	}
    u8g2_SetDrawColor(&u8g2, 2);
	u8g2_DrawBox(&u8g2, x+1, y+1, fill-2, height-2);
}


//*****************************************************
// \brief Does setup of the OLED
//
// \param
//
// \return
//*****************************************************

void DISPLAY_Init(void)
{

	GPIO_PinWrite(BOARD_INITPINS_DISP_CS_GPIO, BOARD_INITPINS_DISP_CS_PORT, BOARD_INITPINS_DISP_CS_PIN, 1);
	GPIO_PinWrite(BOARD_INITPINS_DISP_RES_GPIO, BOARD_INITPINS_DISP_RES_PORT, BOARD_INITPINS_DISP_RES_PIN, 0);
	SFTTMR_WAIT(500);
	GPIO_PinWrite(BOARD_INITPINS_DISP_RES_GPIO, BOARD_INITPINS_DISP_RES_PORT, BOARD_INITPINS_DISP_RES_PIN, 1);
	// Choose correct driver for this display
	// OLEDS102-6 is an SSD1306 with 102 of 128 columns used
	u8g2_Setup_ssd1306_i2c_102x64_ea_oleds102_f(&u8g2, U8G2_R0, u8x8_byte_hw_i2c, u8x8_gpio_and_delay);
	// u8x8 expects the 8-bit address (7-bit << 1)
	u8x8_SetI2CAddress(&u8g2.u8x8, OLED_I2C_ADDR << 1);

	u8g2_InitDisplay(&u8g2);			// sends the init sequence
	u8g2_SetPowerSave(&u8g2, 0);		// display on
	u8g2_ClearDisplay(&u8g2);


	SFTTMR_WAIT(200);

}



//*****************************************************
// \brief Displays the standard splash or alternative
//
// \param
//
// \return
//*****************************************************

void DISPLAY_Splash(void)
{
	u8g2_ClearBuffer(&u8g2);
	u8g2_ClearBuffer(&u8g2);
	u8g2_SetDrawColor(&u8g2, 1);
	u8g2_DrawXBMP(&u8g2, (DISPLAY_WIDTH - LOGO_HOUSE_WIDTH) / 2,
                     (DISPLAY_HEIGHT - LOGO_HOUSE_HEIGHT) / 2,
                     LOGO_HOUSE_WIDTH, LOGO_HOUSE_HEIGHT, logo_house);
	u8g2_SendBuffer(&u8g2);
    for (int i= 0; i < 3; i++) {
        SFTTMR_WAIT(1000);
    #ifndef DEBUG
    		WDT_Feed();
    #endif
    }
	u8g2_ClearBuffer(&u8g2);
	u8g2_SendBuffer(&u8g2);
	u8g2_SetDrawColor(&u8g2, 1); // 0 = background, 1 = foreground
}


//*****************************************************
// \brief
//
// \param
//
// \return
//*****************************************************


void DISPLAY_Clear(void)
{
    u8g2_ClearBuffer(&u8g2);
	u8g2_SendBuffer(&u8g2);

}



//*****************************************************
// \brief Draws a horizontal slider: a track with a block at the current position.
//        Works for volume (0..40), bass/treble/balance (-10..10): when the range contains 0
//        a small centre mark is drawn.
//
// \param x, y    top left corner
// \param w, h    total width and height in pixels (block height = h, track in the middle)
// \param min,max range of the value
// \param value   current value (clamped to the range)
//*****************************************************

void DISPLAY_Slider(int x, int y, int w, int h, int min, int max, int value)
{
	const int knobW = 5;
	int ymid = y + h / 2;

	if ((w < knobW + 2) || (h < 3))
	{
		return;
	}
	u8g2_SetDrawColor(&u8g2, 1);

	// track + end stops
	u8g2_DrawHLine(&u8g2, x, ymid, w);
	u8g2_DrawVLine(&u8g2, x, y + h / 4, h - 2 * (h / 4));
	u8g2_DrawVLine(&u8g2, x + w - 1, y + h / 4, h - 2 * (h / 4));

	// centre mark (only when 0 lies inside the range, e.g. bass/treble/balance)
	if ((min < 0) && (max > 0))
	{
		int travel = w - knobW;
		int cx = x + knobW / 2 + (int)(((int32_t)(0 - min) * travel) / (max - min));
		u8g2_DrawVLine(&u8g2, cx, y, h);
	}

	// block
	if (max > min)
	{
		int travel = w - knobW;
		int kx;

		if (value < min) value = min;
		if (value > max) value = max;
		kx = x + (int)(((int32_t)(value - min) * travel) / (max - min));
		u8g2_DrawBox(&u8g2, kx, y, knobW, h);
	}
}

void DISPLAY_Waiting(bool linkUp, bool configured)
{
	u8g2_ClearBuffer(&u8g2);
	u8g2_SetFont(&u8g2, u8g2_font_6x10_tr);
	int w;
	if (linkUp) {
		w = u8g2_GetStrWidth(&u8g2, "Link is up");
		u8g2_DrawStr(&u8g2, (DISPLAY_WIDTH - w) / 2, 36, "Link is up");
	} else {
		w = u8g2_GetStrWidth(&u8g2, "Link is down");
		u8g2_DrawStr(&u8g2, (DISPLAY_WIDTH - w) / 2, 36, "Link is down");

	}
	if (configured) {
		w = u8g2_GetStrWidth(&u8g2, "Config is OK");
		u8g2_DrawStr(&u8g2, (DISPLAY_WIDTH - w) / 2, 52, "Config is OK");
	} else {
		w = u8g2_GetStrWidth(&u8g2, "Config is NOK");
		u8g2_DrawStr(&u8g2, (DISPLAY_WIDTH - w) / 2, 52, "Config is NOK");

	}
	u8g2_DrawFrame(&u8g2, X_OFFSET + 0, 0, 102, 64);
	u8g2_SendBuffer(&u8g2);
}


void DISPLAY_Off(void)
{
	u8g2_ClearBuffer(&u8g2);
	u8g2_SetFont(&u8g2, u8g2_font_6x10_tr);
	int w = u8g2_GetStrWidth(&u8g2, "Taking a Break");
	u8g2_DrawStr(&u8g2, (DISPLAY_WIDTH - w) / 2, 30, "Taking a Break");
	//w = u8g2_GetStrWidth(&u8g2, "(Press to start)");
	//u8g2_DrawStr(&u8g2, (DISPLAY_WIDTH - w) / 2, 44, "(Press to start)");
	u8g2_SendBuffer(&u8g2);
}

void DISPLAY_Rest(const audio_state_t *state, const audio_limits_t * limits, const char * sourceName)
{
	u8g2_ClearBuffer(&u8g2);
	u8g2_SetFont(&u8g2, u8g2_font_ncenB10_tr);
	int w = u8g2_GetStrWidth(&u8g2, "MZ8 Audio");
	u8g2_DrawStr(&u8g2, (DISPLAY_WIDTH - w) / 2, 18, "MZ8 Audio");

	u8g2_SetFont(&u8g2, u8g2_font_6x10_tr);
	w = u8g2_GetStrWidth(&u8g2, sourceName);
	u8g2_DrawStr(&u8g2, (DISPLAY_WIDTH - w) / 2, 32, sourceName);
	if (state->mute) {
		int w = u8g2_GetStrWidth(&u8g2, "MUTE");
	    u8g2_DrawStr(&u8g2, (DISPLAY_WIDTH - w) / 2, 48, "MUTE");
	} else {
	    snprintf((char *)displayBuf, sizeof(displayBuf), "Volume %d", state->value[AUDIO_P_VOLUME]);
		w = u8g2_GetStrWidth(&u8g2, displayBuf);
	    u8g2_DrawStr(&u8g2, (DISPLAY_WIDTH - w) / 2, 48, (char *)displayBuf);
	    DISPLAY_Slider(X_OFFSET + 6, 54, DISPLAY_WIDTH - 12, 8,
	                   limits->range[AUDIO_P_VOLUME].min, limits->range[AUDIO_P_VOLUME].max,
	                   state->value[AUDIO_P_VOLUME]);	}
	u8g2_DrawFrame(&u8g2, X_OFFSET + 0, 0, 102, 64);
	u8g2_SendBuffer(&u8g2);

}

void DISPLAY_Menu(ui_item_t item, const audio_state_t *state, const audio_limits_t * limits, const char * sourceName)
{
	u8g2_ClearBuffer(&u8g2);
	u8g2_SetFont(&u8g2, u8g2_font_6x10_tr);
	//u8g2_DrawStr(&u8g2, X_OFFSET + 3, 34, UI_ItemName(item));
	int w;
	switch (item)
	{
	case UI_ITEM_SOURCE:
		snprintf(displayBuf, sizeof(displayBuf), "%s", sourceName);
		w = u8g2_GetStrWidth(&u8g2, displayBuf);
		break;
	case UI_ITEM_BASS:
		snprintf(displayBuf, sizeof(displayBuf), "Bass %d", state->value[AUDIO_P_BASS]);
		w = u8g2_GetStrWidth(&u8g2, displayBuf);
		break;
	case UI_ITEM_TREBLE:
		snprintf(displayBuf, sizeof(displayBuf), "Treble %d", state->value[AUDIO_P_TREBLE]);
		w = u8g2_GetStrWidth(&u8g2, displayBuf);
		break;
	case UI_ITEM_BALANCE:
		snprintf(displayBuf, sizeof(displayBuf), "Balance %d", state->value[AUDIO_P_BALANCE]);
		w = u8g2_GetStrWidth(&u8g2, displayBuf);
		break;
	default:
		break;
	}
	u8g2_DrawStr(&u8g2, (DISPLAY_WIDTH - w) / 2, 38, displayBuf);
	if (item != UI_ITEM_SOURCE)
	{
		audio_param_t p = (item == UI_ITEM_BASS) ? AUDIO_P_BASS :
						  (item == UI_ITEM_TREBLE) ? AUDIO_P_TREBLE : AUDIO_P_BALANCE;
		DISPLAY_Slider(X_OFFSET + 6, 44, DISPLAY_WIDTH - 12, 10,
					   limits->range[p].min, limits->range[p].max, state->value[p]);
	}
	u8g2_DrawFrame(&u8g2, X_OFFSET + 0, 0, 102, 64);
	u8g2_SendBuffer(&u8g2);


}
//*****************************************************
// \brief
//
// \param
//
// \return
//*****************************************************


//*****************************************************
// Global functions
//*****************************************************

//*****************************************************
// \brief
//
// \param
//
// \return
//*****************************************************


		
