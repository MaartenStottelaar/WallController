/*
 * RS485 bootloader voor WallController (LPC5504, FLEXCOMM1).
 *
 * Frame (beide richtingen):  ADDR | CMD | LEN(u16 LE) | DATA[LEN] | CRC16-Modbus(u16 LE over ADDR..DATA)
 * Antwoord:                  ADDR | CMD|0x80 | LEN | STATUS | data... | CRC16
 *
 * Commando's:
 *   0x01 PING    -                              -> proto, blver(u16), appValid, appBase(u32), appMax(u32), page(u16)
 *   0x02 START   size(u32)                      -> wist meta-page + app-gebied
 *   0x03 WRITE   offset(u32) data[1..256]       -> opeenvolgend schrijven
 *   0x04 FINISH  size(u32) crc32(u32)           -> programmeert laatste page, verifieert CRC32, schrijft meta
 *   0x05 BOOT    -                              -> start de applicatie (indien geldig)
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "board.h"
#include "clock_config.h"
#include "fsl_device_registers.h"
#include "pin_mux.h"
#include "bl_addr.h"

#include "bl_config.h"
#include "bl_crc.h"
#include "bl_flash.h"
#include "bl_rs485.h"

typedef enum
{
    CMD_PING   = 0x01,
    CMD_START  = 0x02,
    CMD_WRITE  = 0x03,
    CMD_FINISH = 0x04,
    CMD_BOOT   = 0x05,
} bl_cmd_t;

typedef enum
{
    ST_OK        = 0,
    ST_BAD_CMD   = 1,
    ST_BAD_PARAM = 2,
    ST_SEQUENCE  = 3,
    ST_FLASH     = 4,
    ST_CRC       = 5,
    ST_NO_APP    = 6,
    ST_STATE     = 7,
} bl_status_t;

typedef enum
{
    RX_NONE,
    RX_BAD,
    RX_OK,
} rx_result_t;

typedef struct
{
    uint32_t magic;
    uint32_t size;
    uint32_t crc32;
    uint32_t reserved;
} app_meta_t;

typedef struct
{
    uint8_t  addr;
    uint8_t  cmd;
    uint16_t len;
    uint8_t  data[BL_MAX_PAYLOAD];
} frame_t;

/* Update-status */
static bool     s_started;
static uint32_t s_imageSize;
static uint32_t s_received;
static uint8_t  s_page[BL_FLASH_PAGE_SIZE];
static uint32_t s_pageFill;
static uint32_t s_pageAddr;

static frame_t s_rx;
static uint8_t s_tx[4 + 1 + 16 + 2];

/* ------------------------------------------------------------------------- */

static uint32_t Rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void Wr32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static rx_result_t Frame_Receive(frame_t *f, uint32_t firstByteTimeoutMs)
{
    uint8_t  hdr[4];
    uint8_t  crcBytes[2];
    uint16_t crc;

    if (!Rs485_GetByte(&hdr[0], firstByteTimeoutMs))
    {
        return RX_NONE;
    }
    for (uint32_t i = 1; i < 4u; i++)
    {
        if (!Rs485_GetByte(&hdr[i], BL_INTERBYTE_TIMEOUT_MS))
        {
            return RX_BAD;
        }
    }
    f->addr = hdr[0];
    f->cmd  = hdr[1];
    f->len  = (uint16_t)(hdr[2] | (hdr[3] << 8));
    if (f->len > BL_MAX_PAYLOAD)
    {
        return RX_BAD;
    }
    for (uint32_t i = 0; i < f->len; i++)
    {
        if (!Rs485_GetByte(&f->data[i], BL_INTERBYTE_TIMEOUT_MS))
        {
            return RX_BAD;
        }
    }
    if (!Rs485_GetByte(&crcBytes[0], BL_INTERBYTE_TIMEOUT_MS) || !Rs485_GetByte(&crcBytes[1], BL_INTERBYTE_TIMEOUT_MS))
    {
        return RX_BAD;
    }

    /* CRC over header + data */
    {
        uint8_t tmp[4 + BL_MAX_PAYLOAD];
        memcpy(tmp, hdr, 4);
        memcpy(&tmp[4], f->data, f->len);
        crc = Bl_Crc16(tmp, 4u + f->len);
    }
    if (crc != (uint16_t)(crcBytes[0] | (crcBytes[1] << 8)))
    {
        return RX_BAD;
    }
    return RX_OK;
}

static void Reply(uint8_t cmd, bl_status_t status, const uint8_t *data, uint16_t dataLen)
{
    uint16_t len = (uint16_t)(1u + dataLen);
    uint16_t crc;
    uint32_t n = 0;

    s_tx[n++] = BlAddr_Get();
    s_tx[n++] = (uint8_t)(cmd | 0x80u);
    s_tx[n++] = (uint8_t)len;
    s_tx[n++] = (uint8_t)(len >> 8);
    s_tx[n++] = (uint8_t)status;
    if (dataLen)
    {
        memcpy(&s_tx[n], data, dataLen);
        n += dataLen;
    }
    crc       = Bl_Crc16(s_tx, n);
    s_tx[n++] = (uint8_t)crc;
    s_tx[n++] = (uint8_t)(crc >> 8);
    Rs485_Send(s_tx, n);
}

/* ------------------------------------------------------------------------- */

static bool App_IsValid(void)
{
    const app_meta_t *meta = (const app_meta_t *)APP_META_ADDR;
    uint32_t          sp, rv, crc;

    /* Niet lezen uit gewist flash (kan een bus-fout geven): eerst via ROM controleren. */
    if (BlFlash_IsErased(APP_META_ADDR, BL_FLASH_PAGE_SIZE))
    {
        return false;
    }
    if (meta->magic != APP_META_MAGIC || meta->size < 8u || meta->size > APP_MAX_SIZE)
    {
        return false;
    }
    sp = *(const uint32_t *)APP_BASE;
    rv = *(const uint32_t *)(APP_BASE + 4u);
    if (sp <= RAM_BASE || sp > RAM_END || (rv & 1u) == 0u || rv < APP_BASE || rv >= (APP_BASE + meta->size))
    {
        return false;
    }
    crc = Bl_Crc32Update(0, (const uint8_t *)APP_BASE, meta->size);
    return crc == meta->crc32;
}

static void __attribute__((noreturn)) Jump_To_App(void)
{
    const uint32_t sp = *(const uint32_t *)APP_BASE;
    const uint32_t pc = *(const uint32_t *)(APP_BASE + 4u);

    __disable_irq();
    Rs485_Deinit();
    for (uint32_t i = 0; i < (sizeof(NVIC->ICER) / sizeof(NVIC->ICER[0])); i++)
    {
        NVIC->ICER[i] = 0xFFFFFFFFu;
        NVIC->ICPR[i] = 0xFFFFFFFFu;
    }
    SCB->VTOR = APP_BASE;
    __DSB();
    __ISB();
    __set_MSP(sp);
    ((void (*)(void))pc)();
    for (;;)
    {
    }
}

/* ------------------------------------------------------------------------- */

static bl_status_t FlushPage(void)
{
    if (s_pageFill == 0u)
    {
        return ST_OK;
    }
    memset(&s_page[s_pageFill], 0xFF, BL_FLASH_PAGE_SIZE - s_pageFill);
    if (!BlFlash_Program(s_pageAddr, s_page, BL_FLASH_PAGE_SIZE))
    {
        return ST_FLASH;
    }
    s_pageAddr += BL_FLASH_PAGE_SIZE;
    s_pageFill = 0;
    return ST_OK;
}

static void Handle(const frame_t *f)
{
    switch (f->cmd)
    {
        case CMD_PING:
        {
            uint8_t d[1 + 2 + 1 + 4 + 4 + 2];
            d[0] = BL_PROTO_VERSION;
            d[1] = (uint8_t)BL_VERSION;
            d[2] = (uint8_t)(BL_VERSION >> 8);
            d[3] = App_IsValid() ? 1u : 0u;
            Wr32(&d[4], APP_BASE);
            Wr32(&d[8], APP_MAX_SIZE);
            d[12] = (uint8_t)BL_FLASH_PAGE_SIZE;
            d[13] = (uint8_t)(BL_FLASH_PAGE_SIZE >> 8);
            Reply(f->cmd, ST_OK, d, sizeof(d));
            break;
        }

        case CMD_START:
        {
            uint32_t size, eraseLen;
            if (f->len != 4u)
            {
                Reply(f->cmd, ST_BAD_PARAM, 0, 0);
                break;
            }
            size = Rd32(f->data);
            if (size < 8u || size > APP_MAX_SIZE)
            {
                Reply(f->cmd, ST_BAD_PARAM, 0, 0);
                break;
            }
            s_started = false;
            eraseLen  = (size + BL_FLASH_PAGE_SIZE - 1u) & ~(BL_FLASH_PAGE_SIZE - 1u);
            /* Meta eerst wissen: een onderbroken update laat nooit een 'geldige' app achter. */
            if (!BlFlash_Erase(APP_META_ADDR, BL_FLASH_PAGE_SIZE) || !BlFlash_Erase(APP_BASE, eraseLen))
            {
                Reply(f->cmd, ST_FLASH, 0, 0);
                break;
            }
            s_imageSize = size;
            s_received  = 0;
            s_pageFill  = 0;
            s_pageAddr  = APP_BASE;
            s_started   = true;
            Reply(f->cmd, ST_OK, 0, 0);
            break;
        }

        case CMD_WRITE:
        {
            uint32_t offset, n, take;
            const uint8_t *p;
            if (!s_started)
            {
                Reply(f->cmd, ST_STATE, 0, 0);
                break;
            }
            if (f->len < 5u)
            {
                Reply(f->cmd, ST_BAD_PARAM, 0, 0);
                break;
            }
            offset = Rd32(f->data);
            n      = (uint32_t)f->len - 4u;
            p      = &f->data[4];
            if (offset == (s_received - n) && n <= s_received && s_received != 0u)
            {
                /* Herhaald pakket (antwoord kwijt): al verwerkt, gewoon bevestigen. */
                Reply(f->cmd, ST_OK, 0, 0);
                break;
            }
            if (offset != s_received || n > (s_imageSize - s_received))
            {
                Reply(f->cmd, ST_SEQUENCE, 0, 0);
                break;
            }
            while (n)
            {
                take = BL_FLASH_PAGE_SIZE - s_pageFill;
                if (take > n)
                {
                    take = n;
                }
                memcpy(&s_page[s_pageFill], p, take);
                s_pageFill += take;
                p += take;
                n -= take;
                s_received += take;
                if (s_pageFill == BL_FLASH_PAGE_SIZE && FlushPage() != ST_OK)
                {
                    s_started = false;
                    Reply(f->cmd, ST_FLASH, 0, 0);
                    return;
                }
            }
            Reply(f->cmd, ST_OK, 0, 0);
            break;
        }

        case CMD_FINISH:
        {
            uint32_t   size, crc;
            app_meta_t meta;
            uint8_t   *page = s_page; /* paginabuffer is na FlushPage() vrij; bespaart stack */

            if (!s_started)
            {
                Reply(f->cmd, ST_STATE, 0, 0);
                break;
            }
            if (f->len != 8u)
            {
                Reply(f->cmd, ST_BAD_PARAM, 0, 0);
                break;
            }
            size = Rd32(f->data);
            crc  = Rd32(&f->data[4]);
            if (size != s_imageSize || s_received != s_imageSize)
            {
                Reply(f->cmd, ST_SEQUENCE, 0, 0);
                break;
            }
            if (FlushPage() != ST_OK)
            {
                s_started = false;
                Reply(f->cmd, ST_FLASH, 0, 0);
                break;
            }
            if (Bl_Crc32Update(0, (const uint8_t *)APP_BASE, size) != crc)
            {
                s_started = false;
                Reply(f->cmd, ST_CRC, 0, 0);
                break;
            }
            meta.magic    = APP_META_MAGIC;
            meta.size     = size;
            meta.crc32    = crc;
            meta.reserved = 0xFFFFFFFFu;
            memset(page, 0xFF, BL_FLASH_PAGE_SIZE);
            memcpy(page, &meta, sizeof(meta));
            s_started = false;
            if (!BlFlash_Program(APP_META_ADDR, page, BL_FLASH_PAGE_SIZE))
            {
                Reply(f->cmd, ST_FLASH, 0, 0);
                break;
            }
            Reply(f->cmd, ST_OK, 0, 0);
            break;
        }

        case CMD_BOOT:
            if (!App_IsValid())
            {
                Reply(f->cmd, ST_NO_APP, 0, 0);
                break;
            }
            Reply(f->cmd, ST_OK, 0, 0);
            Jump_To_App();
            break;

        default:
            Reply(f->cmd, ST_BAD_CMD, 0, 0);
            break;
    }
}

static void Process(const frame_t *f)
{
    if (f->addr == BlAddr_Get())
    {
        Handle(f);
    }
    else if (f->addr == BL_BROADCAST_ADDRESS)
    {
        /* Broadcast: uitvoeren zonder te antwoorden (alleen Reply onderdrukken door adres te maskeren). */
        /* Alleen BOOT en PING zijn zinvol; PING zou botsen op de bus, dus negeren. */
        if (f->cmd == CMD_BOOT && App_IsValid())
        {
            Jump_To_App();
        }
    }
}

int main(void)
{
    volatile uint32_t *req = (volatile uint32_t *)BL_REQUEST_ADDR;
    bool stay = (*req == BL_REQUEST_MAGIC);

    *req = 0;

    BOARD_InitBootPins();
    BlAddr_Init();                 /* busadres uit de DIP-switch */
    BOARD_InitBootClocks();
    SystemCoreClockUpdate();

    (void)BlFlash_Init();
    Rs485_Init();

    if (!stay && App_IsValid())
    {
        /* Korte luisterperiode: komt er een bootloader-commando voor ons, dan blijven we in de bootloader.
         * Andere commando's (de gewone polling van de applicatie, 0x10 en hoger) worden genegeerd:
         * de RPi blijft ook pollen terwijl wij opstarten. */
        const uint32_t start = Rs485_Millis();
        for (;;)
        {
            const uint32_t elapsed = Rs485_Millis() - start;
            rx_result_t    r;
            if (elapsed >= BL_STARTUP_WINDOW_MS)
            {
                Jump_To_App();
            }
            r = Frame_Receive(&s_rx, BL_STARTUP_WINDOW_MS - elapsed);
            if (r == RX_NONE)
            {
                Jump_To_App();
            }
            if (r == RX_OK && (s_rx.addr == BlAddr_Get()) && s_rx.cmd >= CMD_PING && s_rx.cmd <= CMD_BOOT)
            {
                Process(&s_rx);
                break; /* in bootloader blijven */
            }
        }
    }

    for (;;)
    {
        if (Frame_Receive(&s_rx, 1000u) == RX_OK)
        {
            Process(&s_rx);
        }
    }
}
