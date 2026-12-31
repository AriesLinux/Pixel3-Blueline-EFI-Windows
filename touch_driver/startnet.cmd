@echo off
mode con cols=100 lines=55
echo === Pixel 3 blueline WinPE Touch Desktop (GPI GPII=5 IRQ=281) ===
wpeinit
echo.
echo [1/6] Loading Qualcomm GPI DMA driver (QGP0 / QCOM02F4)...
drvload X:\Windows\Drivers\08_gpi\qcgpi8180.inf
echo [2/6] Writing I2C3 Instance\3 -> OP_MODE_GPI (GPII=5, QUP0)...
reg add "HKLM\SYSTEM\CurrentControlSet\Enum\ACPI\QCOM0220\3\Device Parameters\Qup" /v NumQup /t REG_DWORD /d 2 /f
reg add "HKLM\SYSTEM\CurrentControlSet\Enum\ACPI\QCOM0220\3\Device Parameters\Qup\0" /v NumSe /t REG_DWORD /d 8 /f
reg add "HKLM\SYSTEM\CurrentControlSet\Enum\ACPI\QCOM0220\3\Device Parameters\Qup\1" /v NumSe /t REG_DWORD /d 8 /f
reg add "HKLM\SYSTEM\CurrentControlSet\Enum\ACPI\QCOM0220\3\Device Parameters\Instance\3" /v GPII /t REG_DWORD /d 5 /f
reg add "HKLM\SYSTEM\CurrentControlSet\Enum\ACPI\QCOM0220\3\Device Parameters\Instance\3" /v OpMode /t REG_DWORD /d 1 /f
reg add "HKLM\SYSTEM\CurrentControlSet\Enum\ACPI\QCOM0220\3\Device Parameters\Instance\3" /v QUPType /t REG_DWORD /d 0 /f
echo [3/6] Starting I2C3 for the first time in OP_MODE_GPI...
reg add "HKLM\SYSTEM\CurrentControlSet\Services\qci2c" /v Start /t REG_DWORD /d 3 /f
if exist X:\Windows\System32\sc.exe sc config qci2c start= demand
pnputil /restart-device ACPI\QCOM0220\3
echo [4/6] Importing Pixel 3 Test Root Certificate...
reg import X:\Windows\Drivers\09_touch\pixel3_testcert.reg
echo [5/6] Loading Signed Pixel 3 STFT0521 Touch Driver...
drvload X:\Windows\Drivers\09_touch\stfts521.inf
pnputil /scan-devices
echo [6/6] Configuring High-DPI Console & Launching Pixel 3 Touch Desktop...
reg add "HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Fonts" /v "Microsoft YaHei & Microsoft YaHei UI (TrueType)" /t REG_SZ /d "msyh.ttc" /f >nul
for %%K in ("HKCU\Console" "HKU\.DEFAULT\Console") do (
  reg add %%K /v FaceName /t REG_SZ /d "Consolas" /f >nul
  reg add %%K /v FontFamily /t REG_DWORD /d 0x36 /f >nul
  reg add %%K /v FontSize /t REG_DWORD /d 0x00200000 /f >nul
  reg add %%K /v FontWeight /t REG_DWORD /d 700 /f >nul
  reg add %%K /v WindowSize /t REG_DWORD /d 0x0022003C /f >nul
  reg add %%K /v ScreenBufferSize /t REG_DWORD /d 0x03E8003C /f >nul
  reg add %%K /v WindowPosition /t REG_DWORD /d 0x000A000A /f >nul
  reg add %%K /v QuickEdit /t REG_DWORD /d 1 /f >nul
)
start "" X:\Windows\System32\TouchKB.exe
X:\Windows\System32\PixelDesktop.exe
