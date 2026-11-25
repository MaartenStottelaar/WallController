#include "bl_rs485.h"
#include "bl_config.h"

#include "fsl_clock.h"
#include "fsl_gpio.h"
#include "fsl_reset.h"
#include "fsl_usart.h"
#include "pin_mux.h"

static volatile uint32_t s_ms;

static inline void DeRe(bool transmit)
{
    GPIO_PinWrite(BOARD_INITPINS_DE_RE_GPIO, BOARD_INITPINS_DE_RE_PORT, BOARD_INITPINS_DE_RE_PIN,
                  transmit ? 1U : 0U);
}

/* SysTick wordt alleen gepolld (geen interrupt): COUNTFLAG wordt gewist bij lezen. */
static inline void Tick(void)
{
    if (SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk)
    {
        s_ms++;
    }
}

uint32_t Rs485_Millis(void)
{
    Tick();
    return s_ms;
}

void Rs485_Init(void)
{
    usart_config_t cfg;

    SysTick->CTRL = 0;
    SysTick->LOAD = (SystemCoreClock / 1000u) - 1u;
    SysTick->VAL  = 0;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;

    DeRe(false); /* ontvangen */

    CLOCK_AttachClk(BL_FLEXCOMM_CLK_ATTACH);
    USART_GetDefaultConfig(&cfg);
    cfg.baudRate_Bps = BL_BAUDRATE;
    cfg.enableTx     = true;
    cfg.enableRx     = true;
    (void)USART_Init(BL_USART, &cfg, CLOCK_GetFlexCommClkFreq(BL_FLEXCOMM_INDEX));
}

void Rs485_Deinit(void)
{
    DeRe(false);
    SysTick->CTRL = 0;
    RESET_PeripheralReset(BL_FLEXCOMM_RESET);
}

bool Rs485_GetByte(uint8_t *byte, uint32_t timeoutMs)
{
    const uint32_t start = Rs485_Millis();

    for (;;)
    {
        const uint32_t flags = USART_GetStatusFlags(BL_USART);

        if (flags & (kUSART_RxError | kUSART_FramingErrorFlag | kUSART_NoiseErrorFlag | kUSART_ParityErrorFlag))
        {
            USART_ClearStatusFlags(BL_USART, kUSART_RxError | kUSART_FramingErrorFlag | kUSART_NoiseErrorFlag |
                                                 kUSART_ParityErrorFlag);
        }
        if (flags & kUSART_RxFifoNotEmptyFlag)
        {
            *byte = USART_ReadByte(BL_USART);
            return true;
        }
        if ((Rs485_Millis() - start) >= timeoutMs)
        {
            return false;
        }
    }
}

void Rs485_Send(const uint8_t *data, uint32_t len)
{
    /* Omschakeltijd: de master moet de bus loslaten voordat wij gaan sturen (minimaal 2 ms). */
    const uint32_t turnStart = Rs485_Millis();
    while ((Rs485_Millis() - turnStart) < 3u)
    {
    }
    DeRe(true);
    for (uint32_t i = 0; i < len; i++)
    {
        while (!(USART_GetStatusFlags(BL_USART) & kUSART_TxFifoNotFullFlag))
        {
        }
        USART_WriteByte(BL_USART, data[i]);
    }
    /* Wacht tot het laatste stopbit eruit is voordat de driver wordt losgelaten. */
    while (!(USART_GetStatusFlags(BL_USART) & kUSART_TxIdleFlag))
    {
    }
    DeRe(false);

    /* Eventuele echo/rommel weggooien. */
    while (USART_GetStatusFlags(BL_USART) & kUSART_RxFifoNotEmptyFlag)
    {
        (void)USART_ReadByte(BL_USART);
    }
}
