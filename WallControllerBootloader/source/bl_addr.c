#include "bl_addr.h"
#include "bl_config.h"
#include "fsl_gpio.h"

static uint8_t s_addr = BL_NODE_ADDRESS;   /* terugval tot BlAddr_Init is uitgevoerd */

static uint32_t DipOn(uint32_t pin)
{
    return (GPIO_PinRead(GPIO, 0u, pin) == 0u) ? 1u : 0u;   /* laag actief */
}

void BlAddr_Init(void)
{
    uint32_t v = (DipOn(25u) << 0) | (DipOn(22u) << 1) | (DipOn(21u) << 2);

    s_addr = (uint8_t)(v + 1u);
}

uint8_t BlAddr_Get(void)
{
    return s_addr;
}
