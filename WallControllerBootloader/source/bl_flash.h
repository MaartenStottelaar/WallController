#ifndef BL_FLASH_H
#define BL_FLASH_H

#include <stdbool.h>
#include <stdint.h>

bool BlFlash_Init(void);

/* addr en len moeten page-uitgelijnd (512 B) zijn; het bootloadergebied is geblokkeerd. */
bool BlFlash_Erase(uint32_t addr, uint32_t len);
bool BlFlash_Program(uint32_t addr, const uint8_t *data, uint32_t len);

/* true als het gebied volledig gewist is (veilig: leest niet direct uit gewist flash). */
bool BlFlash_IsErased(uint32_t addr, uint32_t len);

#endif
