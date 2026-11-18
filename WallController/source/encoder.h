/**
 * @file encoder.h
 * @brief Interrupt based rotary encoder + push button (LPC5504, PINT).
 *
 *  SWA = PIO1_5  -> PINT1
 *  SWB = PIO1_21 -> PINT0
 *  SW  = PIO0_8  -> PINT2   (active low)
 *
 *  The INPUTMUX routing is done by BOARD_InitPins (pin_mux.c).
 */
#ifndef ENCODER_H_
#define ENCODER_H_

#include <stdint.h>
#include <stdbool.h>

/* Number of quadrature transitions per mechanical detent (most encoders: 4, some: 2 or 1) */
#ifndef ENC_STEPS_PER_DETENT
#define ENC_STEPS_PER_DETENT   4
#endif

/* 1 = reverse the turning direction (clockwise gives a negative delta), 0 = as wired */
#ifndef ENC_INVERT_DIRECTION
#define ENC_INVERT_DIRECTION   1
#endif

/* Button debounce time in ms (uses ENC_Tick1ms) */
#ifndef ENC_BTN_DEBOUNCE_MS
#define ENC_BTN_DEBOUNCE_MS    20
#endif

/* Long press threshold in ms */
#ifndef ENC_BTN_LONG_MS
#define ENC_BTN_LONG_MS        800
#endif

typedef enum
{
    ENC_EVT_NONE = 0,
    ENC_EVT_PRESS,        /* button pressed (debounced)                    */
    ENC_EVT_RELEASE,      /* button released                               */
    ENC_EVT_SHORT_CLICK,  /* released before ENC_BTN_LONG_MS               */
    ENC_EVT_LONG_PRESS    /* held for ENC_BTN_LONG_MS (fires once, while held) */
} ENC_EVENT_T;

void        ENC_Init(void);

/** Call from SysTick_Handler (every 1 ms) - handles button debounce / long press. */
void        ENC_Tick1ms(void);

/** Returns detents turned since last call (+ = clockwise, - = counter clockwise;
 *  reversed when ENC_INVERT_DIRECTION is 1). */
int32_t     ENC_GetDelta(void);

/** Returns next button event (ENC_EVT_NONE when queue is empty). */
ENC_EVENT_T ENC_GetEvent(void);

/** Current debounced button state (true = pressed). */
bool        ENC_ButtonIsPressed(void);

#endif /* ENCODER_H_ */
