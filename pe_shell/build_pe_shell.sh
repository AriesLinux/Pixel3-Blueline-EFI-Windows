#!/usr/bin/env bash
# Cross-compile PixelDesktop.exe, TouchFM.exe, TouchKB.exe to native ARM64 Windows GUI binaries
# using Clang + lld-link on Linux/WSL (zero Visual Studio or Windows SDK needed!)
set -e
SRC="$(cd "$(dirname "$0")" && pwd)"
SDK="${ARM64_SDK_DIR:-$HOME/pixel3-uefi/arm64_sdk}"
OUT="$SRC/bin"
mkdir -p "$OUT"

CFLAGS="--target=aarch64-pc-windows-msvc -Os -Wall -Wextra -Wno-unused-parameter -fno-builtin -mno-stack-arg-probe"
LIBS="$SDK/libs/kernel32.lib $SDK/libs/user32.lib $SDK/libs/gdi32.lib $SDK/libs/shell32.lib $SDK/libs/msimg32.lib $SDK/libs/msvcrt.lib"

clang $CFLAGS -c "$SRC/crt_min.c" -o "$OUT/crt_min.obj"
clang --target=aarch64-pc-windows-msvc -c "$SRC/chkstk.S" -o "$OUT/chkstk.obj"

for app in TouchKB PixelDesktop TouchFM; do
  clang $CFLAGS -c "$SRC/${app}.c" -o "$OUT/${app}.obj"
  lld-link /MACHINE:ARM64 /SUBSYSTEM:WINDOWS /NODEFAULTLIB /ENTRY:WinMainCRTStartup \
    /OPT:REF /OPT:ICF \
    "$OUT/${app}.obj" "$OUT/crt_min.obj" "$OUT/chkstk.obj" $LIBS \
    /OUT:"$OUT/${app}.exe"
done
rm -f "$OUT"/*.obj
ls -lh "$OUT"/*.exe
