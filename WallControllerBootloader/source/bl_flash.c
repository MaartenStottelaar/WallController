#include "bl_flash.h"
#include "bl_config.h"
#include "fsl_iap.h"

static flash_config_t s_flashConfig;

static bool RangeOk(uint32_t addr, uint32_t len)
{
    if ((addr % BL_FLASH_PAGE_SIZE) != 0u || (len % BL_FLASH_PAGE_SIZE) != 0u || len == 0u)
    {
        return false;
    }
    /* Bootloader zelf nooit wissen of programmeren. */
    if (addr < BL_BOOT_SIZE || addr >= BL_FLASH_END || len > (BL_FLASH_END - addr))
    {
        return false;
    }
    return true;
}

bool BlFlash_Init(void)
{
    return FLASH_Init(&s_flashConfig) == kStatus_Success;
}

bool BlFlash_Erase(uint32_t addr, uint32_t len)
{
    if (!RangeOk(addr, len))
    {
        return false;
    }
    return FLASH_Erase(&s_flashConfig, addr, len, kFLASH_ApiEraseKey) == kStatus_Success;
}

bool BlFlash_Program(uint32_t addr, const uint8_t *data, uint32_t len)
{
    if (!RangeOk(addr, len))
    {
        return false;
    }
    return FLASH_Program(&s_flashConfig, addr, data, len) == kStatus_Success;
}

bool BlFlash_IsErased(uint32_t addr, uint32_t len)
{
    return FLASH_VerifyErase(&s_flashConfig, addr, len) == kStatus_Success;
}
