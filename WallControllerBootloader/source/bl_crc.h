#ifndef BL_CRC_H
#define BL_CRC_H

#include <stdint.h>

/* CRC16-Modbus (init 0xFFFF, poly 0xA001 reflected). */
uint16_t Bl_Crc16(const uint8_t *data, uint32_t len);

/* Standaard CRC32 (zlib / Python zlib.crc32). Start met crc = 0. */
uint32_t Bl_Crc32Update(uint32_t crc, const uint8_t *data, uint32_t len);

#endif
