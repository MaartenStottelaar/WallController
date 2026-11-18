//*****************************************************
//  Name            : proto.h
//  Application     : WallController
//  Description     : RS485 application protocol (shared with the RPi side, Go: internal/wcproto)
//
//  Frame (both directions), identical to the bootloader:
//      ADDR | CMD | LEN(u16 LE) | DATA[LEN] | CRC16-Modbus(u16 LE over ADDR..DATA)
//  Reply:
//      ADDR | CMD|0x80 | LEN | STATUS | data... | CRC16
//  All multi byte values are little endian. 8N1, 115200 baud.
//
//  The RPi is the only master, the wall controller only ever answers.
//  Commands 0x01..0x05 belong to the bootloader (the application answers WC_ST_BAD_CMD),
//  application commands start at 0x10.
//*****************************************************

#ifndef WC_PROTO_H
#define WC_PROTO_H

#include <stdint.h>

#define WC_PROTO_VERSION        1u

#ifndef WC_NODE_ADDRESS
#define WC_NODE_ADDRESS         0x01u   // one wall controller per RPi port: the port is the identity
#endif
#define WC_BROADCAST_ADDRESS    0xFFu   // never answered
#define WC_REPLY_FLAG           0x80u
#define WC_MAX_PAYLOAD          260u    // same limit as the bootloader (4 + 256)
#define WC_BAUDRATE             115200u

#define WC_MAX_SOURCES          8u
#define WC_NAME_LEN             12u     // characters per source name (not terminated on the wire)

// ---- commands -------------------------------------------------------------------------------
#define WC_CMD_BL_PING          0x01u   // bootloader only
#define WC_CMD_BL_START         0x02u   // bootloader only
#define WC_CMD_BL_WRITE         0x03u   // bootloader only
#define WC_CMD_BL_FINISH        0x04u   // bootloader only
#define WC_CMD_BL_BOOT          0x05u   // bootloader only

#define WC_CMD_IDENTIFY         0x10u
#define WC_CMD_EXCHANGE         0x11u
#define WC_CMD_SET_NAME         0x12u
#define WC_CMD_SET_CONFIG       0x13u
#define WC_CMD_ENTER_BOOTLOADER 0x1Fu

// ---- status codes (same numbers as the bootloader) -------------------------------------------
#define WC_ST_OK                0u
#define WC_ST_BAD_CMD           1u
#define WC_ST_BAD_PARAM         2u
#define WC_ST_STATE             7u

// ---- IDENTIFY: request empty -----------------------------------------------------------------
// reply data (5): proto u8 | sw major u8 | sw minor u8 | sw rev u8 | variant u8
#define WC_IDENTIFY_REPLY_LEN   5u

// ---- state block (10 bytes), used in EXCHANGE and SET_CONFIG ---------------------------------
//  0      flags: bit0 = power on, bit1 = muted
//  1      source index (0 .. nSources-1)
//  2..3   volume  i16
//  4..5   bass    i16
//  6..7   treble  i16
//  8..9   balance i16   (negative = left, positive = right)
// All values are in "steps": one step is what one encoder detent / one remote key press changes.
// The RPi maps steps to dB.
#define WC_STATE_LEN            10u
#define WC_STATE_F_POWER        0x01u
#define WC_STATE_F_MUTE         0x02u

// ---- EXCHANGE (the poll, 0x11) ---------------------------------------------------------------
// request data (12):
//  0      ack_seq u8     batch number the RPi has processed (0 = none yet)
//  1..10  state block    state AFTER applying the batch that is acknowledged in ack_seq
//  11     names_ver u8   version of the source names the RPi holds (0 = none)
#define WC_EXCHANGE_REQ_LEN     12u
// reply data (9):
//  0      flags: bit0 = batch present, bit1 = need SET_CONFIG, bit2 = need SET_NAME (all names)
//  1      seq u8         number of the batch (1..255, never 0); resent until acknowledged
//  2      power cmd u8   0 = none, 1 = switch off, 2 = switch on   (absolute, last one wins)
//  3      mute  cmd u8   0 = none, 1 = unmute,     2 = mute
//  4      source delta i8 (cyclic, in steps)
//  5      volume delta i8
//  6      bass   delta i8
//  7      treble delta i8
//  8      balance delta i8
// A batch is "inflight" until the RPi acknowledges its seq. The RPi must apply a batch only when
// seq differs from the last seq it applied, and acknowledges it in the next request.
#define WC_EXCHANGE_REPLY_LEN   9u
#define WC_XF_BATCH             0x01u
#define WC_XF_NEED_CONFIG       0x02u
#define WC_XF_NEED_NAMES        0x04u

// ---- SET_CONFIG (0x13): sent by the RPi after power-up of the wall controller ----------------
// request data (30):
//  0      config version u8 (= WC_PROTO_VERSION)
//  1      nSources u8   (1 .. WC_MAX_SOURCES)
//  2      rest timeout in seconds u8 (menu falls back to the rest screen; 0 = default 5)
//  3..18  limits: volume, bass, treble, balance, each { min i16, max i16 }
//  19..28 initial state block
//  29     names_ver u8   informational, ignored: the wall controller forgets its names and asks for
//                        them again with WC_XF_NEED_NAMES
// reply: status only (WC_ST_BAD_PARAM when the version, nSources or a range is invalid). The wall controller resets its pending input and clears NEED_CONFIG.
#define WC_CONFIG_LEN           30u

// ---- SET_NAME (0x12): send names in order idx 0 .. nSources-1 (after SET_CONFIG) ---------------
// request data (14): ver u8 | idx u8 | name[12] (space/NUL padded)
// After idx == nSources-1 the wall controller holds names version "ver".
#define WC_SET_NAME_LEN         14u

// ---- ENTER_BOOTLOADER (0x1F): request empty, reply status only, then the node resets -----------

// ---- timing --------------------------------------------------------------------------------
#define WC_RX_INTERBYTE_MS      20u     // a partly received frame is dropped after this silence
#define WC_RX_SYNC_GAP_MS       5u      // after an error: ignore bytes until the bus was silent this long
#define WC_LINK_TIMEOUT_MS      1500u   // no valid EXCHANGE for this long = link down (>= 2x a poll round)

// ---- little endian helpers -----------------------------------------------------------------
static inline uint16_t WC_Get16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static inline void     WC_Put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

#endif /* WC_PROTO_H */
