#ifndef BL_CONFIG_H
#define BL_CONFIG_H

#include <stdint.h>

/* ---- RS485 (FLEXCOMM1: RXD_RS485 = PIO0_13, TXD_RS485 = PIO0_14, DE_RE = PIO0_20 GPIO) ---- */
#define BL_NODE_ADDRESS         0x01u   /* adres van dit apparaat op de bus */
#define BL_BROADCAST_ADDRESS    0xFFu   /* wordt verwerkt, maar nooit beantwoord */
#define BL_BAUDRATE             115200u /* 8N1; pas aan naar de baudrate van de applicatie */

#define BL_USART                USART1
#define BL_FLEXCOMM_INDEX       1U
#define BL_FLEXCOMM_CLK_ATTACH  kFRO12M_to_FLEXCOMM1
#define BL_FLEXCOMM_RESET       kFC1_RST_SHIFT_RSTn

/* ---- Flash-indeling (LPC5504: 128 KB, page 512 B) ---- */
#define BL_FLASH_PAGE_SIZE      512u
#define BL_FLASH_END            0x00020000u
#define BL_BOOT_SIZE            0x00004000u                       /* 16 KB bootloader */
#define APP_BASE                BL_BOOT_SIZE                      /* 0x4000 */
#define APP_META_ADDR           (BL_FLASH_END - BL_FLASH_PAGE_SIZE) /* 0x1FE00, laatste page */
#define APP_MAX_SIZE            (APP_META_ADDR - APP_BASE)        /* 0x1BE00 = 114176 B */
#define APP_META_MAGIC          0x41505031u                       /* 'APP1' */

#define RAM_BASE                0x20000000u
#define RAM_END                 0x20010000u

/* ---- Verzoek vanuit de applicatie om in de bootloader te blijven ---- */
/* Laatste 16 bytes van SRAMX (0x04000000..0x04003FFF); blijft behouden na software-reset. */
#define BL_REQUEST_ADDR         0x04003FF0u
#define BL_REQUEST_MAGIC        0xB007B007u

/* ---- Timing ---- */
#define BL_STARTUP_WINDOW_MS    500u    /* wachttijd na reset op een commando voordat de app start */
#define BL_INTERBYTE_TIMEOUT_MS 20u

/* ---- Protocol ---- */
#define BL_PROTO_VERSION        1u
#define BL_VERSION              0x0100u
#define BL_MAX_WRITE_DATA       256u
#define BL_MAX_PAYLOAD          (4u + BL_MAX_WRITE_DATA)

#endif
