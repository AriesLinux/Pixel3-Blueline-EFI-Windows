#!/usr/bin/env bash
# Inject TouchKB.exe, PixelDesktop.exe, TouchFM.exe, startnet.cmd (and optional CJK font) into boot.wim
set -e
WIM="${1:?Usage: $0 /path/to/boot.wim [/path/to/msyh.ttc]}"
FONT="${2:-}"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BIN_DIR="$SCRIPT_DIR/../pe_shell/bin"

COMMANDS=$(cat <<CMDS
add $BIN_DIR/TouchKB.exe /Windows/System32/TouchKB.exe
add $BIN_DIR/PixelDesktop.exe /Windows/System32/PixelDesktop.exe
add $BIN_DIR/TouchFM.exe /Windows/System32/TouchFM.exe
add $SCRIPT_DIR/startnet.cmd /Windows/System32/startnet.cmd
CMDS
)

if [ -n "$FONT" ] && [ -f "$FONT" ]; then
  COMMANDS="$COMMANDS
add $FONT /Windows/Fonts/msyh.ttc"
fi

echo "$COMMANDS" | wimlib-imagex update "$WIM" 1
ls -lh "$WIM"
sha256sum "$WIM"
