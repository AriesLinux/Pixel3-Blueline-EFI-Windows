#!/usr/bin/env python3
"""Read-only parser for Qualcomm SDM845 devcfg QUPv3 / GPII TrustZone access control tables.

Usage:
    python3 decode_devcfg.py /path/to/devcfg_b.bin
"""
import struct
import sys
from pathlib import Path

if len(sys.argv) < 2:
    print(f"Usage: {sys.argv[0]} /path/to/devcfg.bin")
    sys.exit(1)

devcfg = Path(sys.argv[1]).read_bytes()

def dump_qup_table(name, f_start, f_size_off):
    cnt = struct.unpack_from("<I", devcfg, f_size_off)[0]
    print(f"\n--- {name} (file_off=0x{f_start:05x}, count={cnt}) ---")
    PROTOS = {0: "NONE", 1: "SPI", 2: "UART", 3: "I2C", 4: "I3C"}
    MODES = {0: "FIFO", 1: "CPU_DMA", 2: "GSI"}
    VMS = {1: "TZ", 3: "AP/HLOS", 6: "ADSP/SLPI", 0xF: "SSC"}
    for i in range(cnt):
        periph, proto, mode, owner, flags = struct.unpack_from("<5I", devcfg, f_start + i * 20)
        b_fifo, b_load, b_excl = flags & 0xFF, (flags >> 8) & 0xFF, (flags >> 16) & 0xFF
        qup, se = periph // 8, periph % 8
        print(
            f"  [{i:2d}] periph={periph:2d} (QUP{qup}_SE{se}) "
            f"proto={proto}({PROTOS.get(proto, '?')}) "
            f"mode={mode}({MODES.get(mode, '?')}) "
            f"owner={owner}({VMS.get(owner, '?')}) "
            f"bAllowFifo={b_fifo} bLoad={b_load} bModExcl={b_excl}"
        )

dump_qup_table("Pixel 3 blueline QUPv3 Table A", 0x9778, 0x987c)
