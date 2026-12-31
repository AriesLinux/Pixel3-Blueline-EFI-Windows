#!/usr/bin/env python3
import os, struct, subprocess, tempfile
from pathlib import Path

WORK_DIR = Path(os.environ.get("WORK_DIR", str(Path.home() / "pixel3-uefi")))

orig_sys = WORK_DIR / "woa_drivers/FingerTipS-Mi8/stfts521.sys"
dst_dir  = WORK_DIR / "touch_drivers_stage/09_touch"
dst_sys  = dst_dir / "stfts521.sys"
dst_inf  = dst_dir / "stfts521.inf"
dst_cat  = dst_dir / "wudf.cat"

data = bytearray(orig_sys.read_bytes())

# Section mapping: .text VMA 0x140001000 -> file off 0x400 (delta = 0x140000c00)
#                  .data VMA 0x140005000 -> file off 0x3800 (delta = 0x140001800)
def text_off(va): return va - 0x140000c00
def data_off(va): return va - 0x140001800

def assemble(asm_lines):
    with tempfile.TemporaryDirectory() as td:
        s_file = Path(td) / "p.s"
        o_file = Path(td) / "p.o"
        b_file = Path(td) / "p.bin"
        s_file.write_text("\n".join(asm_lines) + "\n")
        subprocess.run(["aarch64-linux-gnu-as", "-o", str(o_file), str(s_file)], check=True)
        subprocess.run(["aarch64-linux-gnu-objcopy", "-O", "binary", "-j", ".text", str(o_file), str(b_file)], check=True)
        return b_file.read_bytes()

def patch_insns(va, expected_hex_list, asm_lines):
    off = text_off(va)
    expected = b"".join(struct.pack("<I", x) for x in expected_hex_list)
    actual = bytes(data[off:off+len(expected)])
    assert actual == expected, f"Mismatch at {hex(va)}: got {actual.hex()} != expected {expected.hex()}"
    patched = assemble(asm_lines)
    assert len(patched) == len(expected), f"Size mismatch at {hex(va)}: {len(patched)} != {len(expected)}"
    data[off:off+len(patched)] = patched
    print(f"Patched {hex(va)} ({len(patched)//4} insns): {patched.hex()}")

# 1. SpbDeviceOpen: NOP out Mi8-specific commands (0xA4 lockdown, 0xA2 gesture, 0xA0 0x01 LP off, 0xC0 single/double)
#    Keep: 0xA0 0x00 0x00 (active scan off), 0xA0 0x00 0x01 (active scan on), 0x86 drain FIFO, WdfInterruptEnable
patch_insns(0x140001a68, [0x94000410], ["nop"])  # skip cmd_lockdown
patch_insns(0x140001a8c, [0x94000407], ["nop"])  # skip cmd_gesture
patch_insns(0x140001aa4, [0x94000401], ["nop"])  # skip low power scan off
patch_insns(0x140001ab4, [0x940003fd], ["nop"])  # skip cmd_single_double

# 2. OnInterruptIsr: mask eventbuf[7] with 0x1F (Pixel 3 FTM5 puts minor high bits in bit 6..7!)
#    Before:
#      1400028e8: cbz  w19, +0x20 (0x140002908)
#      1400028ec: cmp  w19, #0
#      1400028f0: csel w19, w19, wzr, gt
#      1400028f4: csdb
#    After:
#      1400028e8: and  w19, w19, #0x1f
#      1400028ec: cbz  w19, +0x1c (0x140002908)
#      1400028f0: nop
#      1400028f4: nop
patch_insns(
    0x1400028e8,
    [0x34000113, 0x7100027f, 0x1a9fc273, 0xd503229f],
    [
        "and w19, w19, #0x1f",
        "cbz w19, .+0x1c",
        "nop",
        "nop",
    ],
)

# 3. OnInterruptIsr: match event[0] >> 4 (mask & 0xF0) because Pixel 3 FTM5 puts major high bits in bit 2..3!
#    Before (1400029b0..1400029cc, 8 insns):
#      29b0: sub w8, w11, #0x13
#      29b4: tst w8, w9
#      29b8: b.eq 0x1400029cc
#      29bc: cmp w11, #0x33
#      29c0: b.ne 0x1400029d8
#      29c4: mov w8, #0x6
#      29c8: b   0x1400029d0
#      29cc: mov w8, #0x7
#    After (8 insns):
#      29b0: and w8, w11, #0xf0
#      29b4: sub w8, w8, #0x10
#      29b8: cmp w8, #0x20
#      29bc: b.hi .+0x1c (0x1400029d8)
#      29c0: mov w9, #0x6
#      29c4: mov w11, #0x7
#      29c8: csel w8, w9, w11, eq
#      29cc: nop
patch_insns(
    0x1400029b0,
    [0x51004d68, 0x6a09011f, 0x540000a0, 0x7100cd7f, 0x540000c1, 0x528000c8, 0x14000002, 0x528000e8],
    [
        "and w8, w11, #0xf0",
        "sub w8, w8, #0x10",
        "cmp w8, #0x20",
        "b.hi .+0x1c",
        "mov w9, #0x6",
        "mov w11, #0x7",
        "csel w8, w9, w11, eq",
        "nop",
    ],
)

# 4. SpbDeviceWriteRead: write 1-byte FIFO_CMD_READALL {0x86} instead of 3 bytes {0x86, 0x00, 0x00}
patch_insns(0x140002b58, [0x52800069], ["mov w9, #0x1"])

# 5. Update default XMax=1079, YMax=2159 in .data (0x14000507c, 0x140005088)
assert struct.unpack_from("<I", data, data_off(0x14000507c))[0] == 1080
assert struct.unpack_from("<I", data, data_off(0x140005088))[0] == 2250
struct.pack_into("<I", data, data_off(0x14000507c), 1079)
struct.pack_into("<I", data, data_off(0x140005088), 2159)

# 6. Recalculate PE CheckSum (Standard Windows MapFileAndCheckSum algorithm)
pe_off = struct.unpack_from("<I", data, 0x3C)[0]
assert data[pe_off:pe_off+4] == b"PE\x00\x00"
csum_off = pe_off + 24 + 64
struct.pack_into("<I", data, csum_off, 0)
checksum = 0
length = len(data)
# Process 16-bit words with 32-bit fold
for i in range(0, length - (length % 2), 2):
    w = struct.unpack_from("<H", data, i)[0]
    checksum += w
    checksum = (checksum & 0xFFFF) + (checksum >> 16)
if length % 2:
    checksum += data[-1]
    checksum = (checksum & 0xFFFF) + (checksum >> 16)
checksum = (checksum & 0xFFFF) + (checksum >> 16)
checksum = (checksum + length) & 0xFFFFFFFF
struct.pack_into("<I", data, csum_off, checksum)
print(f"Recalculated PE CheckSum: {hex(checksum)}")

# Also strip Authenticode security directory so Windows doesn't reject altered signature
sec_dir_off = pe_off + 24 + 112 + 4 * 8  # PE32+ DataDirectory[4] (IMAGE_DIRECTORY_ENTRY_SECURITY)
sec_va, sec_sz = struct.unpack_from("<II", data, sec_dir_off)
print(f"Original security dir: off={hex(sec_va)}, size={sec_sz}")
if sec_va and sec_sz:
    # Truncate trailing Authenticode certificate table and zero directory entry, then recompute checksum!
    if sec_va + sec_sz == len(data):
        del data[sec_va:]
        struct.pack_into("<II", data, sec_dir_off, 0, 0)
        struct.pack_into("<I", data, csum_off, 0)
        checksum = 0
        length = len(data)
        for i in range(0, length - (length % 2), 2):
            w = struct.unpack_from("<H", data, i)[0]
            checksum += w
            checksum = (checksum & 0xFFFF) + (checksum >> 16)
        if length % 2:
            checksum += data[-1]
            checksum = (checksum & 0xFFFF) + (checksum >> 16)
        checksum = (checksum & 0xFFFF) + (checksum >> 16)
        checksum = (checksum + length) & 0xFFFFFFFF
        struct.pack_into("<I", data, csum_off, checksum)
        print(f"Stripped stale Authenticode cert, new len={len(data)}, PE CheckSum={hex(checksum)}")

dst_sys.write_bytes(data)

# 7. Patch stfts521.inf: YMax=2159 and remove CatalogFile=wudf.cat
orig_inf = WORK_DIR / "woa_drivers/FingerTipS-Mi8/stfts521.inf"
inf_txt = orig_inf.read_bytes().decode("utf-16")
inf_txt = inf_txt.replace("CatalogFile=wudf.cat", ";CatalogFile=wudf.cat")
inf_txt = inf_txt.replace('"YMax",0x00010001,2247', '"YMax",0x00010001,2159')
dst_inf.write_bytes(inf_txt.encode("utf-16"))
if dst_cat.exists():
    dst_cat.unlink()
print("Updated stfts521.inf (YMax=2159, removed CatalogFile) and deleted stale wudf.cat")