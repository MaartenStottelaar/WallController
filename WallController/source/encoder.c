/**
 * @file encoder.c
 * @brief Interrupt based rotary encoder + push button (LPC5504, PINT).
 */
#include "encoder.h"
#include "board.h"
#include "pin_mux.h"
#include "fsl_gpio.h"
#include "fsl_pint.h"

#define ENC_EVT_QUEUE_SIZE   8u   /* must be power of 2 */

/* Quadrature state table, index = (prevAB << 2) | newAB.
 * +1 = one step CW, -1 = one step CCW, 0 = no change / invalid (bounce). */
static const int8_t s_qemTable[16] =
{
     0, -1, +1,  0,
    +1,  0,  0, -1,
    -1,  0,  0, +1,
     0, +1, -1,  0
};

static volatile int32_t  s_steps;          /* raw quadrature steps */
static volatile uint8_t  s_prevAB;

static volatile uint8_t  s_evtQ[ENC_EVT_QUEUE_SIZE];
static volatile uint8_t  s_evtHead;
static volatile uint8_t  s_evtTail;

static volatile bool     s_btnPressed;     /* debounced state */
static volatile bool     s_btnRawChanged;  /* set by ISR      */
static uint16_t          s_btnDebCnt;
static uint32_t          s_btnHoldCnt;
static bool              s_btnLongFired;

static inline uint8_t ReadAB(void)
{
    uint8_t a = (uint8_t)GPIO_PinRead(GPIO, BOARD_INITPINS_RSA_PORT, BOARD_INITPINS_RSA_PIN);
    uint8_t b = (uint8_t)GPIO_PinRead(GPIO, BOARD_INITPINS_RSB_PORT, BOARD_INITPINS_RSB_PIN);
    return (uint8_t)((a << 1) | b);
}

static inline bool ReadButtonRaw(void)
{
    /* active low */
    return GPIO_PinRead(GPIO, BOARD_INITPINS_RSS_PORT, BOARD_INITPINS_RSS_PIN) == 0u;
}

static void PushEvent(ENC_EVENT_T e)
{
    uint8_t next = (uint8_t)((s_evtHead + 1u) & (ENC_EVT_QUEUE_SIZE - 1u));
    if (next != s_evtTail)   /* drop when full */
    {
        s_evtQ[s_evtHead] = (uint8_t)e;
        s_evtHead = next;
    }
}

/* PINT callbacks ------------------------------------------------------------*/

static void ENC_AB_Callback(pint_pin_int_t pintr, uint32_t pmatch_status)
{
    (void)pintr;
    (void)pmatch_status;

    uint8_t ab = ReadAB();
    s_steps += s_qemTable[(s_prevAB << 2) | ab];
    s_prevAB = ab;
}

static void ENC_Btn_Callback(pint_pin_int_t pintr, uint32_t pmatch_status)
{
    (void)pintr;
    (void)pmatch_status;

    /* just flag it; debounce is done in ENC_Tick1ms */
    s_btnRawChanged = true;
}

/* Public API ----------------------------------------------------------------*/

void ENC_Init(void)
{
    s_steps  = 0;
    s_prevAB = ReadAB();
    s_evtHead = s_evtTail = 0;
    s_btnPressed = ReadButtonRaw();

    PINT_Init(PINT);

    /* PINT0 = SWB (PIO1_21), PINT1 = SWA (PIO1_5), PINT2 = button (PIO0_8) */
    PINT_PinInterruptConfig(PINT, kPINT_PinInt0, kPINT_PinIntEnableBothEdges, ENC_AB_Callback);
    PINT_PinInterruptConfig(PINT, kPINT_PinInt1, kPINT_PinIntEnableBothEdges, ENC_AB_Callback);
    PINT_PinInterruptConfig(PINT, kPINT_PinInt2, kPINT_PinIntEnableBothEdges, ENC_Btn_Callback);

    PINT_EnableCallback(PINT);   /* enables the NVIC lines for PIN_INT0..2 */
}

void ENC_Tick1ms(void)
{
    /* Button debounce: a raw edge (re)starts the debounce timer,
     * state is accepted once the level is stable for ENC_BTN_DEBOUNCE_MS. */
    if (s_btnRawChanged)
    {
        s_btnRawChanged = false;
        s_btnDebCnt = ENC_BTN_DEBOUNCE_MS;
    }
    else if (s_btnDebCnt > 0u)
    {
        if (--s_btnDebCnt == 0u)
        {
            bool raw = ReadButtonRaw();
            if (raw != s_btnPressed)
            {
                s_btnPressed = raw;
                if (raw)
                {
                    s_btnHoldCnt   = 0;
                    s_btnLongFired = false;
                    PushEvent(ENC_EVT_PRESS);
                }
                else
                {
                    PushEvent(ENC_EVT_RELEASE);
                    if (!s_btnLongFired)
                    {
                        PushEvent(ENC_EVT_SHORT_CLICK);
                    }
                }
            }
        }
    }

    if (s_btnPressed && !s_btnLongFired)
    {
        if (++s_btnHoldCnt >= ENC_BTN_LONG_MS)
        {
            s_btnLongFired = true;
            PushEvent(ENC_EVT_LONG_PRESS);
        }
    }
}

int32_t ENC_GetDelta(void)
{
    int32_t delta;

    /* take whole detents, keep the remainder for next time */
    __disable_irq();
    delta = s_steps / ENC_STEPS_PER_DETENT;
    s_steps -= delta * ENC_STEPS_PER_DETENT;
    __enable_irq();

#if ENC_INVERT_DIRECTION
    delta = -delta;
#endif
    return delta;
}

ENC_EVENT_T ENC_GetEvent(void)
{
    ENC_EVENT_T e = ENC_EVT_NONE;

    __disable_irq();
    if (s_evtTail != s_evtHead)
    {
        e = (ENC_EVENT_T)s_evtQ[s_evtTail];
        s_evtTail = (uint8_t)((s_evtTail + 1u) & (ENC_EVT_QUEUE_SIZE - 1u));
    }
    __enable_irq();

    return e;
}

bool ENC_ButtonIsPressed(void)
{
    return s_btnPressed;
}
