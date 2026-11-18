#!/usr/bin/env python3
"""Benchtest-tool voor de WallController: speelt de RPi-master na over een USB-RS485-adapter.

Gebruik:  python wc_bench.py COM5 [--addr 1] [--baud 115200]

Doet:  IDENTIFY, daarna EXCHANGE-poll (elke --period s). Vraagt de MCU om SET_CONFIG / namen,
       past de batches (encoder/IR) toe op een eigen state, en bevestigt ze in de volgende poll.
Toetsenbord (Enter na elk commando), simuleert Home Assistant / de RPi:
       power on|off      vol N | bass N | treble N | bal N | src N      mute on|off      quit
Opties voor fouten testen:
       --lose-every N    gooit elk N-de antwoord weg (retransmit/idempotentie-test)
       --enter-bl        stuurt ENTER_BOOTLOADER en stopt
Vereist: pip install pyserial. De adapter moet zelf de richting schakelen (auto-direction).
"""
import argparse
import struct
import sys
import threading
import time
import zlib

import serial

PROTO = 1
CMD_IDENTIFY, CMD_EXCHANGE, CMD_SET_NAME, CMD_SET_CONFIG, CMD_ENTER_BL = 0x10, 0x11, 0x12, 0x13, 0x1F
STATUS = {0: "ok", 1: "onbekend commando", 2: "ongeldige parameter", 7: "verkeerde staat"}
PARAMS = ["volume", "bass", "treble", "balance"]


def crc16(data: bytes) -> int:
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc


def encode(addr: int, cmd: int, data: bytes = b"") -> bytes:
    f = bytes([addr, cmd]) + struct.pack("<H", len(data)) + data
    return f + struct.pack("<H", crc16(f))


class Node:
    def __init__(self, port, addr, baud):
        self.addr = addr
        self.s = serial.Serial(port, baud, timeout=0.2)
        self.lost = 0
        self.echo = False
        self.slow = 0
        self.lose_every = 0
        self.count = 0

    def xfer(self, cmd, data=b""):
        """Returns (status, payload). Raises TimeoutError / IOError on transport problems."""
        frame = encode(self.addr, cmd, data)
        self.s.reset_input_buffer()
        if self.slow:                         # experiment: frame in small pieces with short pauses
            for i in range(0, len(frame), self.slow):
                self.s.write(frame[i:i + self.slow])
                self.s.flush()
                time.sleep(0.002)
        else:
            self.s.write(frame)
            self.s.flush()
        if self.echo:                         # adapter loops our own bytes back: skip them
            e = self.s.read(len(frame))
            if e != frame:
                raise IOError("echo van de adapter niet zoals verwacht: %s" % e.hex())
        hdr = self.s.read(4)
        if len(hdr) != 4:
            raise TimeoutError("geen antwoord (ontvangen: %s)" % (hdr.hex() or "niets"))
        if hdr == frame[:4]:
            raise IOError("de adapter echoot je eigen frame terug: start met --echo")
        n = struct.unpack("<H", hdr[2:4])[0]
        rest = self.s.read(n + 2)
        if len(rest) != n + 2:
            raise TimeoutError("onvolledig antwoord (ontvangen: %s)" % (hdr + rest).hex())
        if crc16(hdr + rest[:-2]) != struct.unpack("<H", rest[-2:])[0]:
            raise IOError("CRC-fout in antwoord: %s" % (hdr + rest).hex())
        if hdr[0] != self.addr or hdr[1] != (cmd | 0x80):
            raise IOError("onverwacht antwoord: %s" % (hdr + rest).hex())
        self.count += 1
        if self.lose_every and self.count % self.lose_every == 0:
            self.lost += 1
            raise TimeoutError("(antwoord bewust weggegooid)")
        return rest[0], rest[1:-2]


class Master:
    """The RPi side: owns the state, applies batches, builds requests."""

    def __init__(self, node, a):
        self.node = node
        self.n_sources = a.sources
        self.rest_s = a.rest
        default_names = ["Radio", "Spotify", "Line", "Optisch"]      # max 12 tekens per naam
        self.names = [(default_names[i] if i < len(default_names) else "Input %d" % (i + 1))
                      for i in range(a.sources)]
        # version follows the content: changed names are sent again even if the MCU was not reset
        self.names_ver = (zlib.crc32(",".join(self.names).encode()) % 255) + 1
        self.lim = {"volume": (a.vol_min, a.vol_max), "bass": (-10, 10), "treble": (-10, 10), "balance": (-10, 10)}
        self.power, self.mute, self.source = True, False, 0
        self.val = {"volume": 20, "bass": 0, "treble": 0, "balance": 0}
        self.last_seq = 0
        self.lock = threading.Lock()

    # ---- state block ---------------------------------------------------------------------
    def state_block(self):
        flags = (1 if self.power else 0) | (2 if self.mute else 0)
        return struct.pack("<BBhhhh", flags, self.source, *[self.val[p] for p in PARAMS])

    def config(self):
        d = bytes([PROTO, self.n_sources, self.rest_s])
        for p in PARAMS:
            d += struct.pack("<hh", *self.lim[p])
        return d + self.state_block() + bytes([self.names_ver])

    # ---- applying what the wall controller did --------------------------------------------
    def apply(self, seq, payload):
        pc, mc, src, vol, bass, treble, bal = struct.unpack("<BBbbbbb", payload)
        with self.lock:
            if pc:
                self.power = (pc == 2)
            if mc:
                self.mute = (mc == 2)
            self.source = (self.source + src) % self.n_sources
            for p, dlt in zip(PARAMS, (vol, bass, treble, bal)):
                lo, hi = self.lim[p]
                self.val[p] = max(lo, min(hi, self.val[p] + dlt))
        print("  batch %3d: power=%s mute=%s src%+d vol%+d bass%+d treble%+d bal%+d -> %s"
              % (seq, {0: "-", 1: "off", 2: "on"}[pc], {0: "-", 1: "unmute", 2: "mute"}[mc],
                 src, vol, bass, treble, bal, self.describe()))

    def describe(self):
        return "power=%s mute=%s src=%d(%s) vol=%d bass=%d treble=%d bal=%d" % (
            "on" if self.power else "off", "yes" if self.mute else "no", self.source,
            self.names[self.source], self.val["volume"], self.val["bass"], self.val["treble"], self.val["balance"])

    # ---- one poll ---------------------------------------------------------------------------
    def poll(self):
        with self.lock:
            req = bytes([self.last_seq]) + self.state_block() + bytes([self.names_ver])
        st, d = self.node.xfer(CMD_EXCHANGE, req)
        if st != 0 or len(d) != 9:
            raise IOError("EXCHANGE: status %s, %d bytes" % (STATUS.get(st, st), len(d)))
        flags, seq = d[0], d[1]
        if flags & 0x02:                      # need config
            print("MCU vraagt SET_CONFIG")
            st, _ = self.node.xfer(CMD_SET_CONFIG, self.config())
            print("  SET_CONFIG ->", STATUS.get(st, st))
            self.last_seq = 0                 # the MCU numbers from scratch again
            return
        if flags & 0x04:                      # need names
            print("MCU vraagt namen")
            for i, name in enumerate(self.names):
                st, _ = self.node.xfer(CMD_SET_NAME, bytes([self.names_ver, i]) + name.encode()[:12].ljust(12, b" "))
                print("  naam %d '%s' -> %s" % (i, name, STATUS.get(st, st)))
            return
        if flags & 0x01:
            if seq == self.last_seq:
                print("  (herhaalde batch %d genegeerd)" % seq)
            else:
                self.apply(seq, d[2:])
                self.last_seq = seq


def console(m):
    """Simulates commands that come from Home Assistant."""
    for line in sys.stdin:
        w = line.split()
        if not w:
            continue
        try:
            with m.lock:
                if w[0] == "quit":
                    break
                if w[0] == "power":
                    m.power = (w[1] == "on")
                elif w[0] == "mute":
                    m.mute = (w[1] == "on")
                elif w[0] == "src":
                    m.source = int(w[1]) % m.n_sources
                elif w[0] in ("vol", "volume"):
                    m.val["volume"] = int(w[1])
                elif w[0] in ("bass", "treble"):
                    m.val[w[0]] = int(w[1])
                elif w[0] in ("bal", "balance"):
                    m.val["balance"] = int(w[1])
                else:
                    print("onbekend commando")
                    continue
            print("RPi-state:", m.describe())
        except (IndexError, ValueError):
            print("fout in commando")
    import os
    os._exit(0)


def main():
    ap = argparse.ArgumentParser(description="Benchtest van de WallController-applicatie (RPi nagebootst).")
    ap.add_argument("port")
    ap.add_argument("--addr", type=int, default=1)
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--period", type=float, default=0.1, help="pauze tussen polls in s (standaard 0.1)")
    ap.add_argument("--sources", type=int, default=4)
    ap.add_argument("--rest", type=int, default=5, help="rust-timeout menu in s")
    ap.add_argument("--vol-min", type=int, default=0)
    ap.add_argument("--vol-max", type=int, default=40)
    ap.add_argument("--lose-every", type=int, default=0)
    ap.add_argument("--enter-bl", action="store_true")
    ap.add_argument("--echo", action="store_true", help="de adapter echoot verzonden bytes terug (negeer die)")
    ap.add_argument("--once", action="store_true",
                    help="stuur precies één IDENTIFY-frame, toon de verzonden en ontvangen bytes en stop")
    ap.add_argument("--slow", type=int, default=0, metavar="N",
                    help="experiment: stuur frames in stukjes van N bytes met 2 ms pauze (bijv. --slow 8)")
    a = ap.parse_args()

    node = Node(a.port, a.addr, a.baud)
    node.echo = a.echo
    node.slow = a.slow
    node.lose_every = a.lose_every
    if a.once:
        frame = encode(a.addr, CMD_IDENTIFY)
        print("verzonden:", frame.hex(" "))
        node.s.reset_input_buffer()
        node.s.write(frame)
        node.s.flush()
        time.sleep(0.3)
        got = node.s.read(node.s.in_waiting or 1)
        print("ontvangen:", got.hex(" ") if got else "niets")
        return
    if a.enter_bl:
        st, _ = node.xfer(CMD_ENTER_BL)
        print("ENTER_BOOTLOADER ->", STATUS.get(st, st))
        return

    try:
        st, d = node.xfer(CMD_IDENTIFY)
        proto, major, minor, rev, variant = struct.unpack("<5B", d)
        print("IDENTIFY: proto %d, sw %d.%d.%d, variant %d" % (proto, major, minor, rev, variant))
    except (TimeoutError, IOError) as e:
        print("IDENTIFY mislukt (%s); ga toch pollen" % e)

    m = Master(node, a)
    threading.Thread(target=console, args=(m,), daemon=True).start()
    print("pollen... (commando's: power|mute|vol|bass|treble|bal|src|quit)")
    ok = fail = 0
    t_last = time.time()
    while True:
        try:
            m.poll()
            ok += 1
        except (TimeoutError, IOError) as e:
            fail += 1
            if "bewust" not in str(e):
                print("poll mislukt:", e)
        if time.time() - t_last > 10:
            print("-- %d polls ok, %d mislukt (%d bewust)" % (ok, fail, node.lost))
            t_last = time.time()
        time.sleep(a.period)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
    except serial.SerialException as e:
        sys.exit("fout: %s" % e)
