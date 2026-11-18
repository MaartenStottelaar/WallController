//*****************************************************
//  Name            : comms.c
//  Application     : WallController
//  Description     : RS485 application protocol, see comms.h / proto.h
//*****************************************************

#include <string.h>
#include "comms.h"
#include "proto.h"
#include "audio.h"
#include "rs485.h"
#include "bootreq.h"
#include "nodeaddr.h"
#include "version.h"
#include "use.h"				// WC_DEBUG_RX: print every received burst of bytes on the debug console

#ifdef WC_DEBUG_RX
#include "fsl_debug_console.h"
#endif

#define TX_BUF_SIZE		48u

typedef enum
{
	RX_SYNC = 0,	// after an error / at start: wait for a silent bus
	RX_ADDR,
	RX_CMD,
	RX_LEN0,
	RX_LEN1,
	RX_DATA,
	RX_CRC0,
	RX_CRC1
} rx_state_t;

static rx_state_t			s_state;
static uint8_t				s_addr;
static uint8_t				s_cmd;
static uint16_t				s_len;
static uint16_t				s_got;
static uint16_t				s_crc;
static uint8_t				s_crcLo;
static uint8_t				s_data[WC_MAX_PAYLOAD];
static uint8_t				s_tx[TX_BUF_SIZE];
static volatile uint32_t	s_sinceValidMs;		// ms since the last valid EXCHANGE / SET_CONFIG

#ifdef WC_DEBUG_RX
#define BURST_MAX		40u
static uint8_t				s_burst[BURST_MAX];
static uint32_t				s_burstLen;
#endif

volatile comms_stats_t		g_commsStats;
volatile uint8_t			g_commsRaw[COMMS_RAW_SIZE];
volatile uint32_t			g_commsRawCount;

//*****************************************************
// Local functions
//*****************************************************

// CRC-16/MODBUS (poly 0xA001 reflected, init 0xFFFF), identical to the bootloader and the RPi
static uint16_t Crc16Update(uint16_t crc, uint8_t b)
{
	crc ^= b;
	for (uint32_t i = 0; i < 8u; i++)
	{
		crc = (crc & 1u) ? (uint16_t)((crc >> 1) ^ 0xA001u) : (uint16_t)(crc >> 1);
	}
	return crc;
}

static void Reply(uint8_t cmd, uint8_t status, const uint8_t *data, uint16_t dataLen)
{
	const uint16_t len = (uint16_t)(1u + dataLen);
	uint16_t crc = 0xFFFFu;
	uint32_t n = 0;

	if ((5u + dataLen + 2u) > TX_BUF_SIZE)
	{
		return;							// cannot happen with the defined replies
	}
	s_tx[n++] = NODEADDR_Get();
	s_tx[n++] = (uint8_t)(cmd | WC_REPLY_FLAG);
	s_tx[n++] = (uint8_t)len;
	s_tx[n++] = (uint8_t)(len >> 8);
	s_tx[n++] = status;
	if (dataLen != 0u)
	{
		memcpy(&s_tx[n], data, dataLen);
		n += dataLen;
	}
	for (uint32_t i = 0; i < n; i++)
	{
		crc = Crc16Update(crc, s_tx[i]);
	}
	s_tx[n++] = (uint8_t)crc;
	s_tx[n++] = (uint8_t)(crc >> 8);
	RS485_Send(s_tx, n);
	g_commsStats.replies++;
}

static void ParseState(const uint8_t *p, audio_state_t *s)
{
	s->power = (p[0] & WC_STATE_F_POWER) != 0u;
	s->mute = (p[0] & WC_STATE_F_MUTE) != 0u;
	s->source = p[1];
	for (uint32_t i = 0; i < AUDIO_NUM_RANGED; i++)
	{
		s->value[i] = (int16_t)WC_Get16(&p[2u + (2u * i)]);
	}
}

static void LinkAlive(void)
{
	s_sinceValidMs = 0;
	AUDIO_SetLink(true);
}

static void HandleExchange(const uint8_t *d, uint16_t len)
{
	uint8_t reply[WC_EXCHANGE_REPLY_LEN];
	audio_batch_t batch;
	uint8_t seq = 0;
	uint8_t flags = 0;

	if (len != WC_EXCHANGE_REQ_LEN)
	{
		Reply(WC_CMD_EXCHANGE, WC_ST_BAD_PARAM, 0, 0);
		return;
	}

	if (AUDIO_IsConfigured())
	{
		audio_state_t st;

		// the acknowledge first: the state in this request already includes that batch
		AUDIO_BatchAck(d[0]);
		ParseState(&d[1], &st);
		AUDIO_SetState(&st);

		if ((d[1u + WC_STATE_LEN] != 0u) && (d[1u + WC_STATE_LEN] != AUDIO_NamesVersion()))
		{
			flags |= WC_XF_NEED_NAMES;
		}
	}
	else
	{
		flags |= WC_XF_NEED_CONFIG;
	}

	memset(&batch, 0, sizeof(batch));
	if (AUDIO_IsConfigured() && AUDIO_TakeBatch(&batch, &seq))
	{
		flags |= WC_XF_BATCH;
	}

	reply[0] = flags;
	reply[1] = seq;
	reply[2] = batch.powerCmd;
	reply[3] = batch.muteCmd;
	reply[4] = (uint8_t)batch.delta[AUDIO_P_SOURCE];
	reply[5] = (uint8_t)batch.delta[AUDIO_P_VOLUME];
	reply[6] = (uint8_t)batch.delta[AUDIO_P_BASS];
	reply[7] = (uint8_t)batch.delta[AUDIO_P_TREBLE];
	reply[8] = (uint8_t)batch.delta[AUDIO_P_BALANCE];

	LinkAlive();
	Reply(WC_CMD_EXCHANGE, WC_ST_OK, reply, sizeof(reply));
}

static void HandleSetConfig(const uint8_t *d, uint16_t len)
{
	audio_limits_t lim;
	audio_state_t st;

	if ((len != WC_CONFIG_LEN) || (d[0] != WC_PROTO_VERSION) || (d[1] < 1u) || (d[1] > WC_MAX_SOURCES))
	{
		Reply(WC_CMD_SET_CONFIG, WC_ST_BAD_PARAM, 0, 0);
		return;
	}
	lim.nSources = d[1];
	lim.restTimeoutS = d[2];
	for (uint32_t i = 0; i < AUDIO_NUM_RANGED; i++)
	{
		lim.range[i].min = (int16_t)WC_Get16(&d[3u + (4u * i)]);
		lim.range[i].max = (int16_t)WC_Get16(&d[5u + (4u * i)]);
		if (lim.range[i].min > lim.range[i].max)
		{
			Reply(WC_CMD_SET_CONFIG, WC_ST_BAD_PARAM, 0, 0);
			return;
		}
	}
	ParseState(&d[19], &st);

	AUDIO_SetConfig(&lim, &st);
	// names are re-sent by the RPi after a configuration: forget the old version
	AUDIO_SetNamesVersion(0);
	LinkAlive();
	Reply(WC_CMD_SET_CONFIG, WC_ST_OK, 0, 0);
}

static void HandleSetName(const uint8_t *d, uint16_t len)
{
	if (!AUDIO_IsConfigured())
	{
		Reply(WC_CMD_SET_NAME, WC_ST_STATE, 0, 0);	// SET_CONFIG first
		return;
	}
	if ((len != WC_SET_NAME_LEN) || (d[1] >= WC_MAX_SOURCES))
	{
		Reply(WC_CMD_SET_NAME, WC_ST_BAD_PARAM, 0, 0);
		return;
	}
	AUDIO_SetName(d[1], (const char *)&d[2], (uint8_t)WC_NAME_LEN);
	// names arrive in order: after the last source the set is complete
	if ((uint32_t)d[1] + 1u >= AUDIO_Limits()->nSources)
	{
		AUDIO_SetNamesVersion(d[0]);
	}
	Reply(WC_CMD_SET_NAME, WC_ST_OK, 0, 0);
}

static void HandleIdentify(void)
{
	const uint8_t d[WC_IDENTIFY_REPLY_LEN] =
	{
		(uint8_t)WC_PROTO_VERSION, (uint8_t)SW_VER_2, (uint8_t)SW_VER_1, (uint8_t)SW_VER_0, (uint8_t)SW_VARIANT
	};

	Reply(WC_CMD_IDENTIFY, WC_ST_OK, d, sizeof(d));
}

static void HandleFrame(uint8_t addr, uint8_t cmd, const uint8_t *data, uint16_t len)
{
	if (addr != NODEADDR_Get())
	{
		g_commsStats.otherAddr++;
		return;							// other node, or broadcast (never answered)
	}
	g_commsStats.lastCmd = cmd;

	switch (cmd)
	{
	case WC_CMD_EXCHANGE:
		HandleExchange(data, len);
		break;
	case WC_CMD_SET_CONFIG:
		HandleSetConfig(data, len);
		break;
	case WC_CMD_SET_NAME:
		HandleSetName(data, len);
		break;
	case WC_CMD_IDENTIFY:
		HandleIdentify();
		break;
	case WC_CMD_ENTER_BOOTLOADER:
		Reply(cmd, WC_ST_OK, 0, 0);		// answer first, then reset into the bootloader
		BOOTREQ_RebootToBootloader();
		break;
	default:								// includes the bootloader commands 0x01..0x05
		Reply(cmd, WC_ST_BAD_CMD, 0, 0);
		break;
	}
}

static void RxByte(uint8_t b)
{
	g_commsStats.bytes++;
	g_commsRaw[g_commsRawCount % COMMS_RAW_SIZE] = b;
	g_commsRawCount++;
#ifdef WC_DEBUG_RX
	if (s_burstLen < BURST_MAX)
	{
		s_burst[s_burstLen] = b;
	}
	s_burstLen++;
#endif
	switch (s_state)
	{
	case RX_SYNC:
		g_commsStats.syncDiscard++;
		break;							// discard; leaves RX_SYNC in RxSupervise()

	case RX_ADDR:
		s_addr = b;
		s_crc = Crc16Update(0xFFFFu, b);
		s_state = RX_CMD;
		break;

	case RX_CMD:
		s_cmd = b;
		s_crc = Crc16Update(s_crc, b);
		s_state = RX_LEN0;
		break;

	case RX_LEN0:
		s_len = b;
		s_crc = Crc16Update(s_crc, b);
		s_state = RX_LEN1;
		break;

	case RX_LEN1:
		s_len |= (uint16_t)(b << 8);
		s_crc = Crc16Update(s_crc, b);
		if (s_len > WC_MAX_PAYLOAD)
		{
			g_commsStats.lenErr++;
			s_state = RX_SYNC;
		}
		else
		{
			s_got = 0;
			s_state = (s_len != 0u) ? RX_DATA : RX_CRC0;
		}
		break;

	case RX_DATA:
		s_data[s_got++] = b;
		s_crc = Crc16Update(s_crc, b);
		if (s_got >= s_len)
		{
			s_state = RX_CRC0;
		}
		break;

	case RX_CRC0:
		s_crcLo = b;
		s_state = RX_CRC1;
		break;

	case RX_CRC1:
		s_state = RX_ADDR;
		if (s_crc == (uint16_t)(s_crcLo | (b << 8)))
		{
			g_commsStats.framesOk++;
			HandleFrame(s_addr, s_cmd, s_data, s_len);
		}
		else
		{
			g_commsStats.crcErr++;
			s_state = RX_SYNC;			// bad CRC: wait for a silent bus before the next frame
		}
		break;

	default:
		s_state = RX_SYNC;
		break;
	}
}

// no more bytes available: timeouts of a half received frame / resynchronisation
static void RxSupervise(void)
{
	const uint32_t idle = RS485_IdleMs();

	if (s_state == RX_SYNC)
	{
		if (idle >= WC_RX_SYNC_GAP_MS)
		{
			s_state = RX_ADDR;
		}
	}
	else if ((s_state != RX_ADDR) && (idle >= WC_RX_INTERBYTE_MS))
	{
		s_state = RX_SYNC;
	}
}

//*****************************************************
// Global functions
//*****************************************************

void COMMS_Init(void)
{
	s_state = RX_SYNC;
	s_sinceValidMs = WC_LINK_TIMEOUT_MS;	// link is down until the RPi talks to us
}

void COMMS_Tick1ms(void)
{
	if (s_sinceValidMs < 0xFFFFFFFFu)
	{
		s_sinceValidMs++;
	}
}

void COMMS_Process(void)
{
	uint8_t b;

	while (RS485_GetByte(&b))
	{
		RxByte(b);
	}
	RxSupervise();
	g_commsStats.uartErr = RS485_RxErrors();
	g_commsStats.overflow = RS485_RxOverflow();

#ifdef WC_DEBUG_RX
	// a burst has ended after 10 ms of silence: show it
	if ((s_burstLen != 0u) && (RS485_IdleMs() >= 10u))
	{
		const uint32_t shown = (s_burstLen < BURST_MAX) ? s_burstLen : BURST_MAX;

		PRINTF("[RX] %u bytes (parser state %d, uartErr %u, overflow %u, crcErr %u, ok %u):", (unsigned)s_burstLen,
		       (int)s_state, (unsigned)g_commsStats.uartErr, (unsigned)g_commsStats.overflow,
		       (unsigned)g_commsStats.crcErr, (unsigned)g_commsStats.framesOk);
		for (uint32_t i = 0; i < shown; i++)
		{
			PRINTF(" %02X", (unsigned)s_burst[i]);
		}
		PRINTF("\r\n");
		s_burstLen = 0;
	}
#endif

	if (s_sinceValidMs >= WC_LINK_TIMEOUT_MS)
	{
		AUDIO_SetLink(false);
	}
}
