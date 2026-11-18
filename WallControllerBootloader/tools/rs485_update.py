#!/usr/bin/env python3
"""Host-tool voor de WallController RS485-bootloader.

Gebruik:  python rs485_update.py COM5 app.bin [--addr 1] [--baud 115200]

app.bin = ruwe binary van de applicatie, gelinkt op 0x4000 (zie README.md).
Vereist: pip install pyserial. De RS485-adapter moet zelf de richting schakelen (auto-direction).
"""
import argparse
import struct
import sys
import time
import zlib

import serial


def crc16(data: bytes) -> int:
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc


class Bootloader:
    def __init__(self, port, addr, baud):
        self.addr = addr
        self.s = serial.Serial(port, baud, timeout=2)

    def xfer(self, cmd, data=b"", timeout=None):
        frame = bytes([self.addr, cmd]) + struct.pack("<H", len(data)) + data
        frame += struct.pack("<H", crc16(frame))
        self.s.reset_input_buffer()
        self.s.write(frame)
        if timeout:
            self.s.timeout = timeout
        hdr = self.s.read(4)
        if len(hdr) != 4:
            names = {1: "PING", 2: "START (wissen)", 3: "WRITE", 4: "FINISH", 5: "BOOT"}
            raise TimeoutError(f"geen antwoord op commando {names.get(cmd, hex(cmd))}")
        n = struct.unpack("<H", hdr[2:4])[0]
        rest = self.s.read(n + 2)
        if len(rest) != n + 2:
            raise TimeoutError("onvolledig antwoord")
        if crc16(hdr + rest[:-2]) != struct.unpack("<H", rest[-2:])[0]:
            raise IOError("CRC-fout in antwoord")
        if hdr[0] != self.addr or hdr[1] != (cmd | 0x80):
            raise IOError("onverwacht antwoord")
        status, payload = rest[0], rest[1:-2]
        if status != 0:
            names = {1: "onbekend commando", 2: "ongeldige parameter", 3: "verkeerde volgorde/offset",
                     4: "flash-fout", 5: "CRC32 komt niet overeen", 6: "geen geldige app", 7: "verkeerde staat"}
            raise IOError(f"bootloader weigert commando 0x{cmd:02X}: {names.get(status, 'status %d' % status)}")
        return payload


def main():
    ap = argparse.ArgumentParser(description="Firmware-update van de WallController via de RS485-bootloader.")
    ap.add_argument("port", help="seriële poort van de RS485-adapter, bijv. COM5")
    ap.add_argument("image", help="ruwe applicatie-binary (.bin), gelinkt op 0x4000")
    ap.add_argument("--addr", type=int, default=1,
                    help="nodeadres van het apparaat, 0-254 (standaard: %(default)s)")
    ap.add_argument("--baud", type=int, default=115200,
                    help="baudrate in bit/s, 8N1 (standaard: %(default)s)")
    ap.add_argument("--chunk", type=int, default=256,
                    help="bytes per WRITE-commando, 1-256 (standaard: %(default)s)")
    ap.add_argument("--no-boot", action="store_true",
                    help="na het flashen de applicatie niet starten")
    a = ap.parse_args()

    if not 0 <= a.addr <= 254:
        sys.exit("fout: --addr moet tussen 0 en 254 liggen (255 is broadcast en wordt niet beantwoord)")
    if a.baud <= 0:
        sys.exit("fout: --baud moet groter dan 0 zijn")
    if not 1 <= a.chunk <= 256:
        sys.exit("fout: --chunk moet tussen 1 en 256 liggen")
    try:
        with open(a.image, "rb") as fh:
            img = fh.read()
    except OSError as e:
        sys.exit(f"fout: kan image niet lezen: {e}")
    if len(img) < 8:
        sys.exit("fout: image is leeg of te klein (minimaal 8 bytes)")
    if img[:4] == b"\x7fELF":
        sys.exit("fout: dit is een .axf/ELF-bestand; geef de ruwe .bin (objcopy -O binary)")
    try:
        bl = Bootloader(a.port, a.addr, a.baud)
    except serial.SerialException as e:
        sys.exit(f"fout: kan poort {a.port} niet openen: {e}")

    # Direct na reset luistert de bootloader maar 500 ms: blijf pingen tot hij antwoordt.
    info = None
    bl.s.timeout = 0.03
    for _ in range(300):
        try:
            info = bl.xfer(0x01)
            break
        except (TimeoutError, IOError):
            time.sleep(0.02)
    if info is None:
        sys.exit("bootloader reageert niet (reset het apparaat tijdens het pingen)")
    bl.s.timeout = 2
    proto, ver, valid, base, maxsz, page = struct.unpack("<BHBIIH", info)
    print(f"bootloader v{ver >> 8}.{ver & 0xFF}, app geldig={bool(valid)}, max {maxsz} bytes")
    if len(img) > maxsz:
        sys.exit("image te groot")

    print("flash wissen ...", flush=True)
    bl.xfer(0x02, struct.pack("<I", len(img)), timeout=10)
    for off in range(0, len(img), a.chunk):
        bl.xfer(0x03, struct.pack("<I", off) + img[off:off + a.chunk])
        print(f"\r{min(off + a.chunk, len(img))}/{len(img)}", end="", flush=True)
    print()
    bl.xfer(0x04, struct.pack("<II", len(img), zlib.crc32(img) & 0xFFFFFFFF), timeout=5)
    print("image geverifieerd en opgeslagen")
    if not a.no_boot:
        bl.xfer(0x05)
        print("applicatie gestart")


if __name__ == "__main__":
    try:
        main()
    except (TimeoutError, IOError, serial.SerialException) as e:
        sys.exit(f"\nfout: {e}")
