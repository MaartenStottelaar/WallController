# WallController RS485-bootloader (LPC5504)

RS485 op FLEXCOMM1: `RXD_RS485` = PIO0_13, `TXD_RS485` = PIO0_14, `DE_RE` = PIO0_20 (GPIO, software gestuurd: hoog tijdens zenden).
Pinconfiguratie komt uit `board/pin_mux.c` (gekopieerd uit WallController, `BOARD_InitBootPins`).

## Flash-indeling (128 KB, page 512 B)

| Adres            | Inhoud                                   |
|------------------|------------------------------------------|
| 0x00000-0x03FFF  | Bootloader (16 KB, wordt nooit gewist)   |
| 0x04000-0x1FDFF  | Applicatie (max 0x1BE00 = 114176 B)      |
| 0x1FE00-0x1FFFF  | Meta-page: magic, grootte, CRC32 van app |

De bootloader start de app alleen als de meta-page geldig is en de CRC32 over de app klopt.
Bij het starten van een update wordt de meta-page als eerste gewist, dus een onderbroken update
laat nooit een "geldige" halve app achter; de bootloader blijft dan bereikbaar.

RAM-flag voor "blijf in bootloader": laatste 16 bytes van SRAMX (0x04003FF0), waarde 0xB007B007.

## Opstartgedrag

1. Meta + CRC geldig en geen RAM-flag: 500 ms luisteren. Komt er een geldig frame voor dit adres, dan blijft de bootloader actief; anders start de app.
2. Geen geldige app, of RAM-flag gezet: blijft in de bootloader.

## Protocol (8N1, 115200 baud, instelbaar in `bl_config.h`)

Frame: `ADDR | CMD | LEN(u16 LE) | DATA | CRC16-Modbus (u16 LE, over ADDR..DATA)`.
Antwoord: `ADDR | CMD|0x80 | LEN | STATUS | data | CRC16`. Alle getallen little-endian.

| CMD  | Naam   | Data                    | Doel                                              |
|------|--------|-------------------------|---------------------------------------------------|
| 0x01 | PING   | -                       | versie, app geldig, app-base/max, page-grootte    |
| 0x02 | START  | size u32                | wist meta + app-gebied                            |
| 0x03 | WRITE  | offset u32 + 1..256 B   | opeenvolgend schrijven (offset moet kloppen)      |
| 0x04 | FINISH | size u32, crc32 u32     | laatste page, CRC32-verificatie, schrijft meta    |
| 0x05 | BOOT   | -                       | start de app                                      |

Status: 0 OK, 1 onbekend cmd, 2 parameter, 3 volgorde, 4 flash, 5 CRC, 6 geen app, 7 verkeerde staat.
Adres: `BL_NODE_ADDRESS` (standaard 0x01). 0xFF is broadcast; alleen BOOT wordt uitgevoerd, nooit beantwoord.

Host: `python tools/rs485_update.py COM5 app.bin --addr 1` (pyserial; adapter met automatische richting).

## Project in MCUXpresso instellen

1. Importeer de map als project (Import existing project). `.mex`, `board/`, `drivers/` (incl. `fsl_iap`) zijn aanwezig.
2. Project > Properties > C/C++ Build > MCU settings: stel **PROGRAM_FLASH** in op **16 KB** (0x0, 0x4000). RAM ongewijzigd.
   Doe dit altijd: dan geeft de linker een fout als de bootloader groter wordt dan 16 KB. Past hij niet, dan
   wist START de eigen code (vanaf 0x4000) en crasht de bootloader tijdens het updaten.
   Compileer met -Os (Debug-configuratie staat daarop ingesteld). Controleer `arm-none-eabi-size` (text < 0x4000).
3. De bronnen staan in `source/` (`main.c`, `bl_*.c`).

## Aanpassingen in de WallController-applicatie

1. MCU settings: **PROGRAM_FLASH** begint op **0x4000**, lengte **0x1BE00**. Dan staat de vectortabel op 0x4000.
2. Als `SCB->VTOR` in de app wordt gezet, gebruik het app-beginadres (0x4000).
3. Post-build: `arm-none-eabi-objcopy -O binary WallController.axf app.bin`.
4. Update via de app starten: schrijf `0xB007B007` naar `0x04003FF0` en doe `NVIC_SystemReset()`. Gebruik die 16 bytes van SRAMX niet voor iets anders.
5. Baudrate/pariteit van de app en `bl_config.h` moeten gelijk zijn.

## Let op / nog te verifiëren op hardware

- Nog niet op hardware getest; de bronnen zijn alleen syntax-gecontroleerd met arm-none-eabi-gcc 11.9.0 (geen volledige link).
- De huidige app moet in 114176 bytes passen (nog niet gecontroleerd).
- In-place update: er is geen ruimte voor een tweede image. Valt de bus tijdens de update uit, dan moet de update opnieuw worden gestart (de bootloader blijft bereikbaar).
- Gewist flash wordt niet direct gelezen (`FLASH_VerifyErase` via ROM) om bus-fouten te voorkomen; controleer dit gedrag op de LPC5504.
- De bootloader zelf wordt via de bus niet geüpdatet.

## Update uitvoeren

Python via de `py`-launcher (of het volledige pad met `&` ervoor in PowerShell; `python` kan naar de Microsoft Store verwijzen):

```
py .\tools\rs485_ping.py COM3
py .\tools\rs485_update.py COM3 wallcontroller.bin
```

Opties (alleen nodig bij afwijkende waarden): `--addr 1`, `--baud 115200`, `--chunk 256`, `--no-boot`, bij ping ook `--wait 10`.
Zonder komma's, na `poort bestand`. `--help` toont alle opties.

Na een reset luistert de bootloader maar 500 ms (bij een geldige app). Start het script eerst en reset daarna het apparaat;
het script blijft ongeveer 15 s pingen. Geen fysieke reset nodig als de app de vlag zet (zie hieronder).

## App laat de bootloader starten

De applicatie zet de vlag; de bootloader leest en wist hem alleen:

```c
#define BL_REQUEST_ADDR   0x04003FF0u
#define BL_REQUEST_MAGIC  0xB007B007u

void EnterBootloader(void)   /* eerst het antwoord over RS485 versturen en laten uitzenden */
{
    *(volatile uint32_t *)BL_REQUEST_ADDR = BL_REQUEST_MAGIC;
    NVIC_SystemReset();
}
```

Nog niet in de WallController-app opgenomen. Controleer dat de app SRAMX kan beschrijven (RAM-klok) en gebruik een
commandocode die niet botst met het eigen RS485-protocol van de app (de bootloader-PING is `ADDR 01 00 00 CRC16`,
wat op een Modbus-"Read Coils" lijkt).

## Wat blijft behouden

- App-flash wordt pas gewist bij het commando START. Alleen in de bootloader komen of pingen laat de app intact.
- Na een mislukte update na START is de oude app weg; de bootloader blijft bereikbaar, doe de update opnieuw.
- Het RAM van de app blijft bij een reset niet bewaard. De vlag is een eenmalig signaal, de bootloader wist hem bij het opstarten.
- Met de vlag blijft de bootloader zonder tijdslimiet actief; een gewone reset (zonder vlag) start de app weer.

## Problemen die zijn opgetreden

- **Bootloader crasht tijdens WRITE, PING/START werken wel:** de bootloader was groter dan 16 KB (19844 bytes, Debug -O0).
  START wiste vanaf 0x4000 zijn eigen code (o.a. `__aeabi_uldivmod`). Oplossing: -Os, PROGRAM_FLASH = 16 KB in
  MCU settings, `arm-none-eabi-size` controleren (text < 0x4000), bootloader opnieuw flashen.
- **`--chunk 16`** was alleen een test; laat hem weg (standaard 256 bytes, sneller).
- **"Python is niet gevonden":** `python` verwees naar de Store-snelkoppeling; gebruik `py`.
