#!/usr/bin/env bash
# Extract real ARM64 system DLLs from your Windows 10 19041 ARM64 WinPE boot.wim
# and generate matching ARM64 import libraries (.lib) via llvm-dlltool.
set -e
WIM="${1:?Usage: $0 /path/to/boot.wim}"
SDK="${ARM64_SDK_DIR:-$HOME/pixel3-uefi/arm64_sdk}"
mkdir -p "$SDK/dlls" "$SDK/defs" "$SDK/libs"

wimlib-imagex extract "$WIM" 1 \
  /Windows/System32/kernel32.dll \
  /Windows/System32/user32.dll \
  /Windows/System32/gdi32.dll \
  /Windows/System32/shell32.dll \
  /Windows/System32/advapi32.dll \
  /Windows/System32/msimg32.dll \
  /Windows/System32/shlwapi.dll \
  /Windows/System32/msvcrt.dll \
  --dest-dir="$SDK/dlls" --no-acls --no-attributes

python3 - "$SDK" <<'PY'
import sys, struct, subprocess
from pathlib import Path

sdk = Path(sys.argv[1])
dlls = ["kernel32.dll", "user32.dll", "gdi32.dll", "shell32.dll", "advapi32.dll", "msimg32.dll", "shlwapi.dll", "msvcrt.dll"]

def get_exports(pe_path):
    data = pe_path.read_bytes()
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    assert data[pe:pe+4] == b"PE\0\0"
    assert struct.unpack_from("<H", data, pe + 4)[0] == 0xAA64
    nsec = struct.unpack_from("<H", data, pe + 6)[0]
    opt_sz = struct.unpack_from("<H", data, pe + 20)[0]
    opt = pe + 24
    exp_rva, _ = struct.unpack_from("<II", data, opt + 112)
    secs = [struct.unpack_from("<IIII", data, opt + opt_sz + i * 40 + 8) for i in range(nsec)]
    def r2o(rva):
        for vs, va, rs, rp in secs:
            if va <= rva < va + max(vs, rs): return rp + (rva - va)
        return None
    eo = r2o(exp_rva)
    num_names = struct.unpack_from("<I", data, eo + 24)[0]
    names_rva = struct.unpack_from("<I", data, eo + 32)[0]
    no = r2o(names_rva)
    names = []
    for i in range(num_names):
        nr = struct.unpack_from("<I", data, no + i * 4)[0]
        off = r2o(nr)
        nm = data[off:data.find(b"\0", off)].decode("ascii", errors="ignore")
        if nm and nm.isidentifier(): names.append(nm)
    return names

for d in dlls:
    p = sdk / "dlls" / d
    names = get_exports(p)
    def_path = sdk / "defs" / (p.stem + ".def")
    lib_path = sdk / "libs" / (p.stem + ".lib")
    def_path.write_text(f"LIBRARY {d}\nEXPORTS\n" + "\n".join(names) + "\n")
    subprocess.run(["llvm-dlltool", "-m", "arm64", "-d", str(def_path), "-l", str(lib_path)], check=True)
    print(f"  {d}: {len(names)} exports -> {lib_path.name}")
PY
