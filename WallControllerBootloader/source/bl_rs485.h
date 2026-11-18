#ifndef BL_RS485_H
#define BL_RS485_H

#include <stdbool.h>
#include <stdint.h>

void     Rs485_Init(void);
void     Rs485_Deinit(void);                       /* zet DE_RE laag en reset FLEXCOMM1 voor de app */
uint32_t Rs485_Millis(void);                       /* ms-teller (wordt in wachtlussen bijgewerkt) */
bool     Rs485_GetByte(uint8_t *byte, uint32_t timeoutMs);
void     Rs485_Send(const uint8_t *data, uint32_t len); /* stuurt DE_RE hoog tijdens zenden */

#endif
