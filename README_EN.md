# Pixel3-Blueline-EFI-Windows

<p align="left">
  <a href="README.md"><img src="https://img.shields.io/badge/Language-%E7%AE%80%E4%BD%93%E4%B8%AD%E6%96%87-2ea44f?style=for-the-badge" alt="简体中文" /></a>
  <a href="README_EN.md"><img src="https://img.shields.io/badge/Language-English-0078D6?style=for-the-badge" alt="English" /></a>
</p>

> Porting and building **EDK2 UEFI** for the **Google Pixel 3 (codename `blueline`, Snapdragon 845 / SDM845)** to boot **Windows 10 Build 19041 ARM64 WinPE**, bringing up the **native STMicroelectronics FTM5 touchscreen driver** over QUPv3 GSI/GPI I2C (with SDM845 `APPS_SMMU` bypass), and building a **custom zero-CRT native ARM64 portrait WinPE touch desktop, file manager, and auto-popup virtual keyboard** from scratch.

[![Device](https://img.shields.io/badge/Device-Google%20Pixel%203%20(blueline)-blue)]()
[![SoC](https://img.shields.io/badge/SoC-Qualcomm%20SDM845-orange)]()
[![OS](https://img.shields.io/badge/OS-Windows%2010%2019041%20ARM64%20WinPE-0078D6)]()
[![Touch](https://img.shields.io/badge/Touch-ST%20FTM5%20Native%20HID-brightgreen)]()

> [!CAUTION]
> **CRITICAL HARDWARE RISK WARNING — SPARE TEST DEVICES ONLY! DO NOT TRY ON A DAILY DRIVER!**
>
> 1. **NEVER execute Shutdown (`wpeutil shutdown` / `shutdown /s`) inside WinPE or Windows on Pixel 3!**
>    During real-hardware testing on 2026-12-31, after enabling `UFS0` in an experimental DSDT and verifying all 6 UFS LUNs (119 GB `Disk 0` GPT) online in `diskpart`, clicking **Shutdown (`wpeutil shutdown`)** inside WinPE (triggering `PEP0` `UFS0 D3` power-rail shutoff + UEFI `PSCI_SYSTEM_OFF`) and unplugging the USB cable caused the device to drop permanently into **`Qualcomm HS-USB QDLoader 9008 (EDL)`** mode (loops straight back to 9008 even after an S2 hard reset).
> 2. **Known Pixel 3 Hardware 9008 Risk & No Public Firehose Loader**:
>    Google Pixel 3 (`blueline`) devices from 2018 have a notorious UFS 2.1 / EDL 9008 failure pattern (even stock Android units randomly drop into 9008 after a shutdown/reboot). Furthermore, **Google has never publicly released a retail-signed Firehose programmer (`prog_firehose_ddr.elf`, `HWID 0x0008B0E100420004`)**. Once stuck in a hardware 9008 loop, pure software tools (QFIL / Sahara / `bkerler/edl`) cannot unbrick it.
> 3. **Safe Exit Golden Rule**:
>    - Never shut down from inside WinPE/Windows. Always use **Reboot** or hold **Power + Volume Down (~10 s)** to return to stock Fastboot, then choose stock **`Power off`** in the Fastboot menu!
>    - `pe_shell/PixelDesktop.c` and prebuilt `PixelDesktop.exe` in this repo have already **disabled `wpeutil shutdown`** and replaced it with a safety warning dialog. The prebuilt `uefi/prebuilt/boot-blueline.img` intentionally keeps **`UFS0` disabled** (touch-verified WinPE build).

---

## Real-Hardware Showcase

| 1. First UEFI Boot | 2. Native Touch Driver (0 Problem Devices) | 3. Custom ARM64 Portrait Touch Desktop |
| :---: | :---: | :---: |
| <img src="docs/images/01_uefi_boot.jpg" width="260" alt="Pixel 3 UEFI Boot" /> | <img src="docs/images/02_winpe_touch_ready.jpg" width="260" alt="WinPE Native Touch Ready" /> | <img src="docs/images/03_pixel3_touch_desktop.jpg" width="260" alt="Pixel 3 Touch Desktop" /> |

> Verified on real hardware: `ACPI\QCOM02F4\0 (QGP0)`, `ACPI\QCOM0220\3 (I2C3)`, `ACPI\STFT0521\1`, and `HID-compliant touch screen` are all **`Started`**, with **`No problem devices`** across the entire system. Touch taps, dragging, scrolling, and auto-popup keyboard command input all work smoothly.

---

## Key Highlights

- **Non-Destructive Boot**: Strictly uses `fastboot boot` for temporary UEFI execution — **never flashes the stock `boot` partition**, leaving stock Android partitions 1–20 intact.
- **UEFI Stability & Hardware Bypass**:
  - Rewrote `Pixel3Mem.c` with 4 strictly non-overlapping reserved memory regions + full MMIO mapping, permanently resolving the early `MEMORY_MANAGEMENT` BSOD.
  - Implemented **SDM845 `APPS_SMMU` bypass** in `Pixel3Dxe.c` (working around Qualcomm EL2 Hypervisor's `S2CR_TYPE_BYPASS` `bypass_quirk` by mapping QUP0 GPI DMA `SID 0x0016 → CB28` and QUP0 SE `SID 0x0003 → CB29` in HLOS bypass context banks), while keeping a 5-second on-screen register diagnostic dump before boot.
- **Native Touchscreen (ST FTM5 over QUPv3 GSI/GPI I2C)**:
  - Constructed `QGP0` (`GPII 5 / IRQ 281`), `I2C3` (`0x00888000`), `TSC1` (`STFT0521 @ 0x49`), and `PEP0.LPXC` power/reset/bus-mux sequences (`GPIO 136 / LDO14_A / LDO19_A / GPIO 99 / GPIO 125`) in DSDT.
  - Includes a **4-patch ARM64 binary patcher** adapting Mi 8's open-source `stfts521.sys` to Pixel 3's FTM5 protocol, plus a **2010–2099 long-validity test-signing script** immune to UEFI RTC clock skew.
- **Custom Zero-CRT Native ARM64 WinPE Touch Suite (`pe_shell/`)**:
  - `PixelDesktop.exe` (17 KB): Deep-blue gradient launcher, live clock/RAM/drive status card, 3×3 finger-friendly app tiles, persistent bottom taskbar (Home / running window switcher / close active window / keyboard toggle; shutdown safely intercepted).
  - `TouchFM.exe` (19 KB): Portrait touch file manager (quick drive tabs, touch-drag scrolling, copy/cut/paste/new/rename/delete/Notepad view/open CMD here).
  - `TouchKB.exe` (14 KB): Non-activating (`WS_EX_NOACTIVATE` + `MA_NOACTIVATE`) smart virtual keyboard that automatically pops up when focusing `cmd.exe`, Notepad, or input dialogs, featuring `Esc / Tab / Ctrl / Alt / Home / End / Arrows / ?123 symbols / F1–F8 / sticky modifiers / long-press repeat`.

---

## Step-by-Step Reproduction Guide (From Stock Android to Touch WinPE)

Follow these **8 steps** to bring an unlocked spare **Google Pixel 3 (`blueline`)** from stock Android to the exact working **Windows 10 ARM64 WinPE with native touchscreen and custom portrait desktop** shown above.

### 0. Safety Rules (Read First!)
1. **NEVER run `fastboot flash`**! Always use `fastboot boot uefi/prebuilt/boot-blueline.img` temporarily; rebooting returns directly to stock Android.
2. **NEVER modify or delete partitions 1–20 on `/dev/block/sda`**; always back up your original GPT partition table to your PC before making changes.
3. **NEVER shut down from inside WinPE/Windows (`wpeutil shutdown` / `shutdown /s`)** or unplug USB during shutdown! Always reboot to stock Fastboot and select `Power off` there.
4. Keep battery **> 50%** and use a reliable **USB-A to USB-C cable** plugged directly into a motherboard USB port.

### Prerequisites
- **Device**: Bootloader-unlocked spare **Google Pixel 3 (`blueline`)** *(shrinking `userdata` wipes user data — back up first!)*.
- **Host PC**: Windows 10/11 with WSL2 (Ubuntu). Install required WSL packages:
  ```bash
  sudo apt update
  sudo apt install -y wimtools gcc-aarch64-linux-gnu acpica-tools abootimg python3
  ```
- **External Files (download separately from official/upstream sources)**:
  1. **Android Platform Tools** (`adb` / `fastboot`) & **TWRP for Pixel 3** (`twrp-3.7.1_12-0-blueline.img`).
  2. **Microsoft Windows 10 ADK (Build 19041) + Windows PE Add-on**: copy `Media\` and `en-us\winpe.wim` from `Assessment and Deployment Kit\Windows Preinstallation Environment\arm64\`.
  3. **[edk2-porting/WOA-Drivers](https://github.com/edk2-porting/WOA-Drivers)** (`dipper` SDM845 driver set): collect the core platform drivers (**exclude `qcscm850`**, as `SCM0` is disabled in DSDT):
     - `qcspmi850`, `qcpmic850` / `qcpmicapps850` / `qcpmicgpio850`, `qcgpio850`, `qcpep850`, `qcabd850`, `qci2c850`, `qcgpi8180`.
  4. **[edk2-porting/FingerTipS-Touch](https://github.com/edk2-porting/FingerTipS-Touch)**: original Mi 8 `stfts521.sys`.

---

### Step 1: Prepare WinPE Boot Media, `startup.nsh`, and BCD Test-Signing
1. Copy ADK's `arm64\Media\` to a working directory (e.g., `C:\pixel3_winpe\media\`), and copy `arm64\en-us\winpe.wim` to `C:\pixel3_winpe\media\sources\boot.wim`.
2. Create `C:\pixel3_winpe\media\startup.nsh` so UEFI Shell automatically launches Windows Boot Manager:
   ```bat
   @echo off
   for %d in fs0 fs1 fs2 fs3 fs4 fs5
     if exist %d:\EFI\Boot\bootaa64.efi then
       %d:\EFI\Boot\bootaa64.efi
     endif
   endfor
   ```
3. From an **Elevated (Administrator) Command Prompt**, enable test-signing and disable integrity checks in the WinPE `BCD`:
   ```bat
   set BCD=C:\pixel3_winpe\media\EFI\Microsoft\Boot\BCD
   bcdedit /store "%BCD%" /set {default} testsigning on
   bcdedit /store "%BCD%" /set {default} nointegritychecks on
   bcdedit /store "%BCD%" /enum all
   ```

---

### Step 2: Inject Core SDM845 Drivers & Prevent Premature `qci2c` Start
Place the core drivers (`qcspmi850`, `qcpmic*`, `qcgpio850`, `qcpep850`, `qcabd850`, `qci2c850` — **do NOT include `qcgpi8180` or `stfts521` here**) into `C:\pixel3_winpe\base_drivers\`, then run from an **Administrator Command Prompt**:

```bat
mkdir C:\pixel3_winpe\mnt
dism /Mount-Image /ImageFile:C:\pixel3_winpe\media\sources\boot.wim /Index:1 /MountDir:C:\pixel3_winpe\mnt

REM Inject core Qualcomm SDM845 bus and power drivers
dism /Image:C:\pixel3_winpe\mnt /Add-Driver /Driver:C:\pixel3_winpe\base_drivers /Recurse /ForceUnsigned

REM [CRITICAL] Disable qci2c offline (Start=4) so it never boots prematurely in FIFO mode
REM before QGP0 (qcgpi8180) and Instance\3 parameters are loaded (prevents heap-corruption BSOD!)
reg load HKLM\PE_SYS C:\pixel3_winpe\mnt\Windows\System32\config\SYSTEM
reg add "HKLM\PE_SYS\ControlSet001\Services\qci2c" /v Start /t REG_DWORD /d 4 /f
reg unload HKLM\PE_SYS

dism /Unmount-Image /MountDir:C:\pixel3_winpe\mnt /Commit
```

---

### Step 3: Patch & Test-Sign the Pixel 3 FTM5 Touch Driver
1. In WSL, place the original Mi 8 `stfts521.sys` at `$WORK_DIR/woa_drivers/FingerTipS-Mi8/stfts521.sys` and run the 4-point ARM64 patcher:
   ```bash
   export WORK_DIR=~/pixel3-uefi
   mkdir -p "$WORK_DIR/touch_drivers_stage/09_touch"
   python3 touch_driver/patch_pixel3_touch.py
   ```
2. In Windows PowerShell, run the signing script to generate a 2010–2099 self-signed code-signing root certificate, valid ARM64 `stfts521.cat`, signed `stfts521.sys/inf`, and `pixel3_testcert.reg` (output to `touch_driver\touch_signed\`):
   ```powershell
   $env:PATCHED_STFTS_SYS = "\\wsl$\Ubuntu\home\<your-username>\pixel3-uefi\touch_drivers_stage\09_touch\stfts521.sys"
   powershell -ExecutionPolicy Bypass -File .\touch_driver\sign_stfts521.ps1
   ```

---

### Step 4: Pack GPI Driver, Signed Touch Driver & Touch Desktop into `boot.wim`
In WSL, inject `qcgpi8180.*` into `/Windows/Drivers/08_gpi/`, the signed touch files into `/Windows/Drivers/09_touch/`, and run `pack_desktop_wim.sh` to bundle the touch desktop suite (with optional CJK font `msyh.ttc`):

```bash
WIM="/mnt/c/pixel3_winpe/media/sources/boot.wim"
GPI_DIR="/path/to/qcgpi8180_dir"                 # contains qcgpi8180.inf / .sys / .cat
TOUCH_DIR="/mnt/c/.../touch_driver/touch_signed" # contains stfts521.inf / .sys / .cat / pixel3_testcert.reg

# 1. Add on-demand GPI and signed touch drivers
cat <<EOF | wimlib-imagex update "$WIM" 1
add $GPI_DIR/qcgpi8180.inf /Windows/Drivers/08_gpi/qcgpi8180.inf
add $GPI_DIR/qcgpi8180.sys /Windows/Drivers/08_gpi/qcgpi8180.sys
add $GPI_DIR/qcgpi8180.cat /Windows/Drivers/08_gpi/qcgpi8180.cat
add $TOUCH_DIR/stfts521.inf /Windows/Drivers/09_touch/stfts521.inf
add $TOUCH_DIR/stfts521.sys /Windows/Drivers/09_touch/stfts521.sys
add $TOUCH_DIR/stfts521.cat /Windows/Drivers/09_touch/stfts521.cat
add $TOUCH_DIR/pixel3_testcert.reg /Windows/Drivers/09_touch/pixel3_testcert.reg
EOF

# 2. Inject PixelDesktop / TouchFM / TouchKB / startnet.cmd (+ optional msyh.ttc for CJK labels)
bash touch_driver/pack_desktop_wim.sh "$WIM" /mnt/c/Windows/Fonts/msyh.ttc
```

---

### Step 5: Back Up GPT & Carve a 2 GB ESP (`sda22`) via Temporary TWRP
1. Reboot Pixel 3 into Fastboot (**Power + Volume Down**) and temporarily boot TWRP (**do NOT flash**):
   ```powershell
   fastboot boot twrp-3.7.1_12-0-blueline.img
   ```
2. Once TWRP is up, **back up your stock GPT table and pull it safely to your PC**:
   ```bash
   adb shell "sgdisk --backup=/tmp/pixel3_sda_gpt_backup.bin /dev/block/sda"
   adb pull /tmp/pixel3_sda_gpt_backup.bin ./pixel3_sda_gpt_backup.bin
   ```
3. Inspect your current partition table (**NOTE: 64 GB and 128 GB Pixel 3 have different total sector counts!** UFS `sda` uses **4096-byte sectors**, so 2 GiB = `524288` sectors):
   ```bash
   adb shell "sgdisk -p /dev/block/sda"
   ```
   Verify partitions 1–20 are stock partitions and partition 21 is `userdata` (on a 128 GB Pixel 3, stock `userdata` spans `2068480 .. 31209466`).
4. Unmount `/data`, shrink `userdata` by 2 GiB at the tail, and create partition **22 (`esp`, FAT32)** without touching partitions 1–20:
   ```bash
   # Example sector numbers below are for 128 GB blueline (End=31209466).
   # For 64 GB blueline, adjust 30684927/30684928 to (your_End - 524539) aligned to 8 MB!
   adb shell "umount /data 2>/dev/null || true; umount /sdcard 2>/dev/null || true"
   adb shell "sgdisk --delete=21 \
     --new=21:2068480:30684927 --typecode=21:1B81E7E6-F50D-419B-A739-2AEEF8DA3335 --change-name=21:userdata \
     --new=22:30684928:31209466 --typecode=22:EF00 --change-name=22:esp \
     /dev/block/sda"
   adb shell "blockdev --rereadpt /dev/block/sda || partprobe /dev/block/sda"
   adb shell "mke2fs -t ext4 -F /dev/block/sda21"
   adb shell "mkfs.vfat -F 32 -S 4096 -n WINPE_ESP /dev/block/sda22"
   ```

---

### Step 6: Push WinPE Media to `sda22`
```powershell
adb shell "mkdir -p /mnt/esp && mount /dev/block/sda22 /mnt/esp"
adb push C:\pixel3_winpe\media\. /mnt/esp/
adb shell "ls -lh /mnt/esp /mnt/esp/sources/boot.wim && sha256sum /mnt/esp/sources/boot.wim"
adb shell "sync && umount /mnt/esp"
```
Verify that the SHA-256 of `/mnt/esp/sources/boot.wim` matches your local `boot.wim`.

---

### Step 7: Hard-Reset to Fastboot & Temporarily Boot UEFI!
1. **Prevent Display Corruption**: Do **NOT** use `adb reboot bootloader` from TWRP (TWRP's display driver alters MDSS/DSI state and causes garbled output in SimpleFB). Instead, **hold Power + Volume Down for ~10 seconds** to perform a clean PMIC cold reset into Fastboot.
2. Keep the USB cable connected and run:
   ```powershell
   fastboot reboot bootloader
   fastboot boot uefi\prebuilt\boot-blueline.img
   ```
3. You will see the 5-second `[Pixel3 SMMU v2]` diagnostic output, followed by Windows Boot Manager loading `boot.wim`, running the 6-stage touch orchestration script, and landing straight on the **Pixel 3 Touch Desktop** in ~20–30 seconds!

---

### Step 8: Safe Exit & Non-Destructive Restore to Stock Android
- **Safe Exit**: Tap **Reboot** on the desktop (or hold **Power + Volume Down** for 10 s to enter stock Fastboot). In Fastboot, choose `Start` to boot stock Android or `Power off` to safely power down. **Never shut down from inside WinPE!**
- **Full Partition Restore**: Temporarily boot TWRP, push back your Step 5 GPT backup, and restore:
  ```bash
  adb push ./pixel3_sda_gpt_backup.bin /tmp/
  adb shell "sgdisk --load-backup=/tmp/pixel3_sda_gpt_backup.bin /dev/block/sda && mke2fs -t ext4 -F /dev/block/sda21"
  ```

### (Optional) Rebuilding UEFI & Touch Shell from Source
- **Rebuild UEFI**: Apply `uefi/patches/edk2-pixel3-blueline-touch-smmu.patch` (or copy `uefi/Pixel3Pkg/`) onto `edk2-pixel3` and run in WSL:
  ```bash
  EDK2_PIXEL3_DIR=~/pixel3-uefi/edk2-pixel3 bash uefi/scripts/build_uefi.sh
  ```
- **Rebuild Native ARM64 Touch Suite** (requires `clang`, `lld`, `llvm` in WSL):
  ```bash
  bash pe_shell/setup_arm64_sdk.sh /mnt/c/pixel3_winpe/media/sources/boot.wim
  bash pe_shell/build_pe_shell.sh
  ```

---

## Technical Deep Dive: How We Brought Up Native Touch

The full hardware-to-shell call chain verified on Pixel 3 (`blueline`):

```mermaid
flowchart TD
    UEFI["EDK2 UEFI (Pixel3Dxe.c)<br/>APPS_SMMU: SID 0x0016→CB28, SID 0x0003→CB29<br/>CBAR=0x0001A203 (VMID=3), SCTLR=0 (M=0, CFCFG=0)"]
    ACPI["DSDT_gpi_touch_v3.asl<br/>Disable SCM0 | Define QGP0(GPII=5/IRQ=281) + I2C3 + TSC1 + PEP0.LPXC"]
    PEP["PEP0.LPXC (_PS0 Power-On Sequence)<br/>GPIO136=1(AP_MASTER) → LDO14(1.8V) + LDO19(3.3V) → GPIO99 Reset"]
    QGP0["qcgpi8180.sys (QGP0)<br/>Owns 0x00804000 GSI DMA (GPII 5, IRQ 281)"]
    I2C3["qci2c850.sys (I2C3 @ 0x00888000)<br/>OP_MODE_GPI=1, GPII=5, QUPType=0 (Cold-started cleanly)"]
    TOUCH["stfts521.sys (4 ARM64 Binary Patches + Test-Signed)<br/>Adapted for Pixel 3 FTM5 (1B 0x86 read / 1080×2160) → HID Touch"]
    SHELL["Custom Zero-CRT Native ARM64 WinPE Suite<br/>PixelDesktop.exe + TouchFM.exe + TouchKB.exe"]

    UEFI --> ACPI
    ACPI --> PEP
    ACPI --> QGP0
    QGP0 --> I2C3
    PEP --> TOUCH
    I2C3 --> TOUCH
    TOUCH --> SHELL
```

### Six Major Engineering Milestones & Root-Cause Fixes

| Stage | Symptom / Failure | Root Cause Analysis | Final Fix |
| :--- | :--- | :--- | :--- |
| **1. UEFI Memory Map & BSOD** | Immediate `MEMORY_MANAGEMENT` BSOD on WinPE boot | Audited `blueline.dts` reserved regions vs UEFI HOBs; found overlapping reserved entries and faulty `SCM0` | Rewrote `Pixel3Mem.c` to 4 strictly non-overlapping reserved regions + complete MMIO map; stubbed `SCM0` (`_HID="NOPE0214", _STA=0`) |
| **2. Signing & UEFI RTC Skew** | Touch driver failed with `Problem 18 / 0xe000022f` | UEFI RTC epoch skew invalidated normal short-lived test certs; WinPE enforces valid `.cat` hashes | Wrote `sign_stfts521.ps1` using native `wintrust.dll` to build an ARM64 `.cat` signed with a **2010–2099** test root cert imported to `ROOT` & `TrustedPublisher` |
| **3. I2C FIFO Hang Investigation** | Loading touch driver in `OP_MODE_FIFO` froze indefinitely | Read-only extracted stock `devcfg` in TWRP and wrote `decode_devcfg.py` to decode TrustZone QUPv3 permissions | **Confirmed**: `QUP0_SE2 (0x888000)` is locked by TrustZone to **`mode=2 (GSI), bAllowFifo=0`** (the sole `GSI ONLY` SE on the chip) — must use `QGP0 + OP_MODE_GPI` |
| **4. Channel Ownership & Heap BSOD** | Restarting `qci2c` with `GPII=2` triggered `KERNEL_MODE_HEAP_CORRUPTION` | Decoded `devcfg` `gpii_perms` showing `GPII 2` belongs to SLPI; legal AP channels are `GPII 1,3,4,5,6,7` | Switched to legal channel **`GPII=5 (IRQ 281)`**; set offline `qci2c Start=4` so `I2C3` starts for the very first time cleanly in GPI mode after `QGP0` is ready |
| **5. SMMU Reboot & Permanent Stall** | Instant black reboot before SMMU fix; infinite hang after naive `S2CR_TYPE_BYPASS` | Disassembled `qcgpi8180.sys`, `qci2c850.sys`, `qcsmmu850.sys` and cross-checked Linux `arm-smmu-qcom.c` | Identified SDM845 Hypervisor `bypass_quirk`; bound `SID 0x0016→CB28` & `SID 0x0003→CB29`, set `CBAR=0x0001A203 (VMID=3 HLOS)`, `CBA2R=1`, cleared `CB_SCTLR` (disabling `M` & stall `CFCFG`), cleared `CB_FSR`, and invalidated TLBs — **touch worked immediately!** |
| **6. Pixel 3 FTM5 Protocol & Portrait Shell** | Mi 8 `stfts521.sys` differs slightly from Pixel 3 FTM5; WinPE lacks desktop/keyboard/x86 emulation | Compared disassembly against Google's `blueline` kernel `stm/fts.c`; built a Clang ARM64 cross-SDK directly from real `boot.wim` DLL exports | Applied 4 targeted ARM64 patches to `stfts521.sys`; hand-coded and compiled 3 zero-CRT native ARM64 GUI apps (`PixelDesktop / TouchFM / TouchKB`) with 100% static import verification |

### Four ARM64 Binary Patches Applied to `stfts521.sys`

See [`touch_driver/patch_pixel3_touch.py`](touch_driver/patch_pixel3_touch.py):
1. **Skip Mi 8-specific vendor init commands**: NOP out 4 incompatible vendor commands inside `SpbDeviceOpen` while keeping scan-on and IRQ enable intact.
2. **Fix event count bitmask overflow**: Pixel 3 FTM5 stores upper minor-axis bits in `event[7]` bits 6–7; patched `OnInterruptIsr` to mask `event[7] & 0x1F`.
3. **Fix event type mask**: Pixel 3 FTM5 stores upper major-axis bits in `event[0]` bits 2–3; patched event check to `(event[0] & 0xF0)`.
4. **Fix FIFO read command length & resolution**: Changed `FIFO_CMD_READALL (0x86)` write length from 3 bytes to **1 byte** required by Pixel 3, and updated default coordinates from `1080×2250` to native **`1079×2159` (1080×2160)**.

---

## Acknowledgements & Upstream Credits

This project stands on the shoulders of the open-source mobile UEFI / WOA community:

### 1. UEFI Firmware Base
- **[sunshuyu/edk2-pixel3](https://github.com/sunshuyu/edk2-pixel3)** & **[5-Super-Rookie-5/edk2-Pixel3](https://github.com/5-Super-Rookie-5/edk2-Pixel3)**: Direct EDK2 UEFI base (`Pixel3Pkg`, `SimpleFbDxe`, base ACPI and Android boot packaging).
- **[tianocore/edk2](https://github.com/tianocore/edk2)** (`3a3713e62c`) & **[tianocore/edk2-platforms](https://github.com/tianocore/edk2-platforms)** (`cfdc7f907d`): TianoCore EDK2 core framework.

### 2. SDM845 Windows Drivers, ACPI & Touch Driver Base
- **Renegade Project ([edk2-porting](https://github.com/edk2-porting))**:
  - **[edk2-porting/WOA-Drivers](https://github.com/edk2-porting/WOA-Drivers)**: Core Qualcomm SDM845 (`dipper`) drivers (`qcpep850`, `qcgpio850`, `qci2c850`, `qcgpi8180`, `qcabd`, `qcpdc`, `qcrpmh`, `qcpmic`, etc.) and reference binaries for register/registry alignment.
  - **[edk2-porting/FingerTipS-Touch](https://github.com/edk2-porting/FingerTipS-Touch)**: Mi 8 (`dipper`) ST FingerTipS driver (`stfts521.sys`), binary-patched for Pixel 3 FTM5.
  - **[edk2-porting/edk2-sdm845](https://github.com/edk2-porting/edk2-sdm845)**: Reference SDM845 ACPI templates (`qgpi.asl`, `cust_touch.asl`, `buses.asl`).

### 3. Linux Kernel Hardware References
- **Google Android Pixel 3 Kernel ([android-msm-crosshatch-4.9-android12](https://android.googlesource.com/kernel/msm/+/refs/heads/android-msm-crosshatch-4.9-android12))**: `drivers/input/touchscreen/stm/fts*.c`, `drivers/dma/qcom/msm_gpi.c`, `drivers/i2c/busses/i2c-qcom-geni.c`.
- **Linux Mainline**: `drivers/iommu/arm/arm-smmu/arm-smmu-qcom.c` (Hypervisor `bypass_quirk`) & `drivers/pinctrl/qcom/pinctrl-sdm845.c`.

### 4. System Media & Tooling
- **Microsoft Windows 10 ADK (19041.1) ARM64 WinPE Add-on**, **TWRP for Pixel 3 (`blueline`)**, **Android Platform Tools**, **LLVM/Clang 21**, **`gcc-aarch64-linux-gnu`**, **`acpica-tools`**, **`abootimg`**, **`wimlib-imagex`**.

> **Copyright & Compliance Notice**: This repository intentionally **excludes** Microsoft proprietary `boot.wim` / fonts (`msyh.ttc`), proprietary Qualcomm/ST `.sys` binaries, test-signing private keys, and stock device partition dumps. All source code, patches, build scripts, `uefi/prebuilt/boot-blueline.img`, and `pe_shell/bin/*.exe` are original work or compliant open-source modifications.

---

## Repository Structure

```text
Pixel3-Blueline-EFI-Windows/
├── README.md                                  # 简体中文文档与复现指南
├── README_EN.md                               # English Documentation & Step-by-Step Guide
├── docs/images/                               # Real-hardware milestone photos
├── uefi/
│   ├── patches/edk2-pixel3-blueline-touch-smmu.patch  # Full diff against upstream edk2-pixel3
│   ├── Pixel3Pkg/
│   │   ├── Library/Pixel3Lib/Pixel3Mem.c      # Fixed memory map (prevents MEMORY_MANAGEMENT)
│   │   ├── Drivers/Pixel3Dxe/Pixel3Dxe.c      # APPS_SMMU CB28/CB29 bypass + 5s register dump
│   │   ├── Drivers/Pixel3Dxe/Pixel3Dxe.inf
│   │   ├── blueline.fdf
│   │   └── AcpiTables/touch/DSDT_gpi_touch_v3.asl     # Touch + GPI + PEP0 ACPI DSDT
│   ├── prebuilt/boot-blueline.img             # Prebuilt UEFI image (1.8 MB, UFS0 disabled)
│   └── scripts/build_uefi.sh                  # One-shot WSL build script
├── pe_shell/                                  # 100% original zero-CRT ARM64 WinPE touch suite
│   ├── PixelDesktop.c                         # Touch launcher + live status card + taskbar
│   ├── TouchFM.c                              # Portrait touch file manager
│   ├── TouchKB.c                              # Non-activating auto-popup virtual keyboard
│   ├── win32_min.h / crt_min.c / chkstk.S     # Minimal zero-CRT ARM64 Win32 headers & runtime
│   ├── setup_arm64_sdk.sh                     # Extract real DLL exports from boot.wim -> .lib
│   ├── build_pe_shell.sh                      # Clang/LLD cross-compilation script
│   └── bin/{PixelDesktop,TouchFM,TouchKB}.exe # Prebuilt native ARM64 binaries (50 KB total)
├── touch_driver/
│   ├── patch_pixel3_touch.py                  # 4-patch ARM64 binary patcher for stfts521.sys
│   ├── sign_stfts521.ps1                      # 2010–2099 test-signing & ARM64 .cat builder
│   ├── startnet.cmd                           # WinPE driver orchestration & shell startup script
│   └── pack_desktop_wim.sh                    # Inject desktop suite & script into boot.wim
└── tools/
    └── decode_devcfg.py                       # Read-only SDM845 devcfg QUPv3/GPII permission decoder
```

---

## Current Bottlenecks & Roadmap

### Current Bottlenecks
1. **Shutdown-Triggered `Qualcomm 9008 (EDL)` Hardware Limitation**:
   - After verifying native `UFS0` recognition (all 6 LUNs / 119 GB online in `diskpart`), executing `wpeutil shutdown` inside WinPE and unplugging USB dropped the test Pixel 3 into an unrecoverable software-side `Qualcomm HS-USB QDLoader 9008 (EDL)` loop;
   - Because Google never publicly released a retail-signed Firehose programmer (`HWID 0x0008B0E100420004`), software unbricking is not possible. The test unit is currently undergoing a full battery drain / physical power-disconnect test (with a motherboard swap planned if hardware damage is confirmed).
2. **Warm-Reboot Display Glitch**: Warm-rebooting straight from TWRP to UEFI can garble the SimpleFB framebuffer; a manual cold hard-reset into Fastboot is currently required.
3. **Remaining Peripherals**: USB Host/OTG, battery/charging management, Adreno GPU acceleration, Wi-Fi/Bluetooth, and audio are not yet brought up.

### Roadmap (What's Next)
- [x] **Native `UFS0` (119 GB Internal Storage) Verification in WinPE**: Verified all 6 UFS LUNs (`Disk 0..5 Online` with GPT) in `diskpart`; intentionally excluded from the default prebuilt UEFI for safety until shutdown paths are hardened.
- [ ] **Recover / Replace Test Motherboard & Add Firmware-Level Anti-9008 Hardening**:
  - Strip `PEP0` `UFS0 DSTATE 3` rail power-off entries in DSDT so Windows never cuts UFS power rails on shutdown;
  - Redirect UEFI `EfiResetShutdown` → `ResetCold` at firmware level to completely eliminate `PSCI_SYSTEM_OFF` power-off paths.
- [ ] **Pre-Test Full Windows 10 ARM64 Image Inside QEMU `aarch64`**: Validate image deployment, dual-boot BCD, unattended offline OOBE bypass (`Unattend.xml`), test certificates, and driver store integration in a zero-risk QEMU ARM64 UEFI VM before touching real hardware.
- [ ] **Boot Full Windows 10 ARM64 with Out-of-the-Box Native Touch on Pixel 3 (`blueline`)**: Combine verified `UFS0`, `I2C3._DEP={PEP0, QGP0}`, and `qci2c850` with built-in `Instance\3` parameters for native touch right from first boot.
- [ ] **Fix TWRP Warm-Reboot Display Glitch & Bring Up Additional Peripherals**: Reset MDSS (`0x0AE00000`) pipeline registers in UEFI, then tackle USB, battery/charging, GPU, Wi-Fi/BT, and audio inside full Windows.

---

*Built collaboratively on real hardware by [@AriesLinux](https://github.com/AriesLinux) and AI assistant Antigravity. If this project helps your Pixel 3 / SDM845 Windows-on-ARM research, feel free to star the repo or open an issue to discuss!*
