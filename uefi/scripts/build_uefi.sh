#!/usr/bin/env bash
# Build Pixel 3 (blueline) UEFI with fixed memory map, QGP0/I2C3/TSC1 ACPI, and APPS_SMMU CB28/CB29 bypass
# Prerequisites (Ubuntu/WSL): gcc-aarch64-linux-gnu acpica-tools abootimg python3 uuid-dev build-essential
set -e

EDK2_PIXEL3_DIR="${EDK2_PIXEL3_DIR:-$HOME/pixel3-uefi/edk2-pixel3}"
OUT_IMG="${OUT_IMG:-$PWD/boot-blueline.img}"

cd "$EDK2_PIXEL3_DIR"

echo "=== 1. Compiling DSDT_gpi_touch_v3.asl -> DSDT_clean_touch.aml ==="
iasl -p Pixel3Pkg/AcpiTables/touch/DSDT_clean_touch Pixel3Pkg/AcpiTables/touch/DSDT_gpi_touch_v3.asl

echo "=== 2. Building EDK2 AARCH64 Firmware ==="
export PACKAGES_PATH="$PWD/../edk2:$PWD/../edk2-platforms:$PWD"
export WORKSPACE="$PWD/output"
. ../edk2/edksetup.sh
GCC5_AARCH64_PREFIX=aarch64-linux-gnu- build -s -n 0 -a AARCH64 -t GCC5 -p Pixel3Pkg/blueline.dsc

echo "=== 3. Packaging Android boot image (fastboot boot ONLY!) ==="
UEFIFD="$WORKSPACE/Build/Pixel3/DEBUG_GCC5/FV/PIXEL3PKG_UEFI.fd"
KERNEL_IMAGES="$WORKSPACE/blueline-aarch64.img"
RAMDISK="$PWD/androidboot/ramdisk"
KERNEL_CONFIG="$PWD/androidboot/android.cfg"

gzip -c < "$UEFIFD" > "$KERNEL_IMAGES"
for DTB in "$PWD"/*.dtb; do
  cat "$DTB" >> "$KERNEL_IMAGES"
done
abootimg --create "$OUT_IMG" -k "$KERNEL_IMAGES" -r "$RAMDISK" -f "$KERNEL_CONFIG"
ls -lh "$OUT_IMG"
sha256sum "$OUT_IMG"
