#include "bl_crc.h"

uint16_t Bl_Crc16(const uint8_t *data, uint32_t len)
{
    uint16_t crc = 0xFFFFu;
    while (len--)
    {
        crc ^= *data++;
        for (uint8_t i = 0; i < 8u; i++)
        {
            crc = (crc & 1u) ? (uint16_t)((crc >> 1) ^ 0xA001u) : (uint16_t)(crc >> 1);
        }
    }
    return crc;
}

static const uint32_t s_crc32Nibble[16] = {
    0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
    0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu};

uint32_t Bl_Crc32Update(uint32_t crc, const uint8_t *data, uint32_t len)
{
    crc = ~crc;
    while (len--)
    {
        crc ^= *data++;
        crc = (crc >> 4) ^ s_crc32Nibble[crc & 0x0Fu];
        crc = (crc >> 4) ^ s_crc32Nibble[crc & 0x0Fu];
    }
    return ~crc;
}
