#!/usr/bin/env python3
"""Ping de WallController-bootloader en toon de status.

Gebruik:  py rs485_ping.py COM5 [--addr 1] [--baud 115200] [--wait 10]

De bootloader luistert na een reset maar 500 ms (als er een geldige app is). Het script blijft
daarom tot --wait seconden pingen: reset het apparaat terwijl het script draait.
Vereist: py -m pip install pyserial
"""
import argparse
import struct
import sys
import time

import serial


def crc16(data: bytes) -> int:
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc


def ping(s: serial.Serial, addr: int):
    frame = bytes([addr, 0x01]) + struct.pack("<H", 0)
    frame += struct.pack("<H", crc16(frame))
    s.reset_input_buffer()
    s.write(frame)
    hdr = s.read(4)
    if len(hdr) != 4:
        return None
    n = struct.unpack("<H", hdr[2:4])[0]
    rest = s.read(n + 2)
    if len(rest) != n + 2:
        return None
    if crc16(hdr + rest[:-2]) != struct.unpack("<H", rest[-2:])[0]:
        raise IOError("antwoord ontvangen, maar CRC klopt niet (baudrate/ruis?)")
    if hdr[0] != addr or hdr[1] != 0x81:
        raise IOError("antwoord van ander adres of op ander commando")
    if rest[0] != 0:
        raise IOError(f"bootloader meldt status {rest[0]}")
    return rest[1:-2]


def main():
    ap = argparse.ArgumentParser(description="Ping de WallController-bootloader via RS485.")
    ap.add_argument("port", help="seriële poort van de RS485-adapter, bijv. COM5")
    ap.add_argument("--addr", type=int, default=1, help="nodeadres, 0-254 (standaard: %(default)s)")
    ap.add_argument("--baud", type=int, default=115200, help="baudrate, 8N1 (standaard: %(default)s)")
    ap.add_argument("--wait", type=float, default=10.0,
                    help="maximaal zoveel seconden blijven pingen (standaard: %(default)s)")
    a = ap.parse_args()

    if not 0 <= a.addr <= 254:
        sys.exit("fout: --addr moet tussen 0 en 254 liggen")
    if a.baud <= 0 or a.wait <= 0:
        sys.exit("fout: --baud en --wait moeten groter dan 0 zijn")
    try:
        s = serial.Serial(a.port, a.baud, timeout=0.05)
    except serial.SerialException as e:
        sys.exit(f"fout: kan poort {a.port} niet openen: {e}")

    print(f"pingen op {a.port}, adres {a.addr}, {a.baud} baud ... (reset het apparaat nu)")
    end = time.time() + a.wait
    tries = 0
    while time.time() < end:
        tries += 1
        info = ping(s, a.addr)
        if info is not None:
            proto, ver, valid, base, maxsz, page = struct.unpack("<BHBIIH", info)
            print(f"OK na {tries} pogingen")
            print(f"  protocol     : {proto}")
            print(f"  bootloader   : v{ver >> 8}.{ver & 0xFF}")
            print(f"  app geldig   : {'ja' if valid else 'nee'}")
            print(f"  app-adres    : 0x{base:05X}, max {maxsz} bytes")
            print(f"  flash-page   : {page} bytes")
            return
        time.sleep(0.02)
    sys.exit(f"geen antwoord na {a.wait:g} s ({tries} pogingen): controleer poort, adres, baudrate, "
             "A/B-bedrading en of het apparaat in de bootloader zit")


if __name__ == "__main__":
    try:
        main()
    except (IOError, serial.SerialException) as e:
        sys.exit(f"fout: {e}")
