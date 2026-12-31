# Pixel3-Blueline-EFI-Windows

> 在 **Google Pixel 3（代号 `blueline`，Snapdragon 845 / SDM845）** 上移植并编译 EDK2 UEFI，成功引导 **Windows 10 Build 19041 ARM64 WinPE**、打通 **STMicroelectronics FTM5 原生触控屏驱动**，并从零手写专为手机竖屏（1080×2160）优化的 **原生 ARM64 WinPE 触控桌面、文件管理器与智能自动弹出虚拟键盘**。

[![Device](https://img.shields.io/badge/Device-Google%20Pixel%203%20(blueline)-blue)]()
[![SoC](https://img.shields.io/badge/SoC-Qualcomm%20SDM845-orange)]()
[![OS](https://img.shields.io/badge/OS-Windows%2010%2019041%20ARM64%20WinPE-0078D6)]()
[![Touch](https://img.shields.io/badge/Touch-ST%20FTM5%20Native%20HID-brightgreen)]()

> [!CAUTION]
> **极高风险警告 — 仅限可承受报废风险的备用研究机！切勿在主力机上尝试！**
>
> 1. **严禁在 WinPE / Windows 环境下执行关机操作（`wpeutil shutdown` / `shutdown /s`）！**
>    在 2026-12-31 的实机测试中，我们在 DSDT 启用 `UFS0` 并成功于 `diskpart` 识别全部 6 个 UFS LUN（119 GB 主磁盘）后，点击了 WinPE 桌面上的「关机」按钮（触发 `wpeutil shutdown` → `PEP0` 下电 `UFS0 D3` + UEFI `PSCI_SYSTEM_OFF`），手机随后黑屏无法开机并掉入 **`Qualcomm HS-USB QDLoader 9008 (EDL)`** 模式（长按电源键 + 音量减硬复位后仍立即回落 9008）。
> 2. **Google Pixel 3 (`blueline`) 存在已知的原厂 9008 硬件通病且无公开救砖文件**：
>    Pixel 3 这一批 2018 年的 UFS 2.1 闪存芯片在社区中存在极高的突发性 9008 故障率（大量纯原厂安卓机器也会在某次关机或重启后掉入 9008）；同时 **Google 从未公开 Pixel 3 的签名 Firehose (`.elf`) 救砖引导程序**，一旦触发硬件级 9008，纯软件（含 QFIL / Sahara / `edl`）均无法刷机救回。
> 3. **安全退出铁律**：
>    - 如需退出 WinPE，**切勿点关机**，请一律点击 **「重启手机」** 或直接**长按「电源键 + 音量减」约 10 秒硬重启进 Fastboot**，再在手机原厂 Fastboot 菜单中使用音量键选择 **`Power off`** 安全关机！
>    - 本仓库中的 `pe_shell/PixelDesktop.c` 及预编译 `PixelDesktop.exe` 现已移除 `wpeutil shutdown` 调用并替换为安全提示拦截；预编译 `uefi/prebuilt/boot-blueline.img` 保持为**未启用 `UFS0`** 的稳定触控验证版。

---

## 实机效果展示

| 1. UEFI 首次点亮 | 2. WinPE 触控驱动零异常通过 | 3. 自研 ARM64 竖屏触控桌面 |
| :---: | :---: | :---: |
| <img src="docs/images/01_uefi_boot.jpg" width="260" alt="Pixel 3 UEFI 点亮" /> | <img src="docs/images/02_winpe_touch_ready.jpg" width="260" alt="WinPE 触控驱动启动且零异常设备" /> | <img src="docs/images/03_pixel3_touch_desktop.jpg" width="260" alt="Pixel 3 WinPE 触控桌面成品" /> |

> 最终状态验证：`ACPI\QCOM02F4\0 (QGP0)`、`ACPI\QCOM0220\3 (I2C3)`、`ACPI\STFT0521\1`、`HID-compliant touch screen` 全部 **`Started`**，全系统 **`No problem devices`**，触控点击、拖动、滑动、自动弹键盘输入命令均流畅工作。

---

## 核心成果一览

- **安全无损启动**：全程仅使用 `fastboot boot` 临时引导 UEFI，**绝不刷写手机原厂 `boot` 分区**，原厂 Android 1~20 号分区完整保留。
- **UEFI 稳定性与硬件旁路**：
  - 重写 `Pixel3Mem.c` 保留内存映射（4 段严格无重叠区间 + 完整 MMIO 映射），彻底根治 Windows 启动蓝屏 `MEMORY_MANAGEMENT`。
  - 在 `Pixel3Dxe.c` 中实现 **SDM845 `APPS_SMMU` 旁路**（绕开高通 EL2 Hypervisor 的 `S2CR_TYPE_BYPASS` 限制，将 QUP0 GPI DMA `SID 0x0016` 与 QUP0 SE `SID 0x0003` 映射至 HLOS 上下文组 `CB28 / CB29` 旁路模式），并保留启动前 5 秒屏幕寄存器诊断输出方便后续调试。
- **原生屏幕触控（ST FTM5 over QUPv3 GSI/GPI I2C）**：
  - 在 DSDT 中完整构建 `QGP0`（`GPII 5 / IRQ 281`）、`I2C3`（`0x00888000`）、`TSC1`（`STFT0521 @ 0x49`）及 `PEP0.LPXC` 电源/复位/总线切换时序（`GPIO 136 / LDO14_A / LDO19_A / GPIO 99 / GPIO 125`）。
  - 提供对开源 `stfts521.sys` 精准适配 Pixel 3 FTM5 协议的 **4 处 ARM64 二进制修补脚本**与 **2010~2099 长效测试签名脚本**。
- **零外部依赖自研原生 ARM64 WinPE 触控桌面套件（`pe_shell/`）**：
  - `PixelDesktop.exe`（17 KB）：深蓝渐变桌面、实时时间/内存/磁盘状态卡片、3×3 大号手指触控启动器、底部常驻任务栏（桌面切换 / 运行中窗口管理 / 一键关闭 / 键盘开关）。
  - `TouchFM.exe`（19 KB）：大号竖屏触控文件管理器（多盘符快捷切换、触摸上下滑动滚屏、复制/剪切/粘贴/新建/重命名/删除/记事本查看/当前目录开 CMD）。
  - `TouchKB.exe`（14 KB）：专为竖屏命令行打造的不抢焦点（`WS_EX_NOACTIVATE` + `MA_NOACTIVATE`）智能触摸虚拟键盘，进入 `cmd.exe` / 记事本 / 输入框自动弹出，支持 `Esc / Tab / Ctrl / Alt / Home / End / 方向键 / ?123 符号页 / F1~F8 / 粘滞修饰键 / 长按退格连发`。

---

## 技术复盘：我们是如何一步步一起做到的

这是一次人机协作从零摸索、深入 TrustZone / Hypervisor / SMMU / 驱动反汇编与 ARM64 汇编的完整硬件带起历程。整体硬件调用链如下：

```mermaid
flowchart TD
    UEFI["EDK2 UEFI (Pixel3Dxe.c)<br/>配置 APPS_SMMU: SID 0x0016→CB28, SID 0x0003→CB29<br/>CBAR=0x0001A203 (VMID=3), SCTLR=0 (M=0, CFCFG=0)"]
    ACPI["DSDT_gpi_touch_v3.asl<br/>禁用 SCM0 | 定义 QGP0(GPII=5/IRQ=281) + I2C3 + TSC1 + PEP0.LPXC"]
    PEP["PEP0.LPXC (_PS0 上电序列)<br/>GPIO136=1(AP_MASTER) → LDO14(1.8V) + LDO19(3.3V) → GPIO99 复位"]
    QGP0["qcgpi8180.sys (QGP0)<br/>接管 0x00804000 GSI DMA (GPII 5, IRQ 281)"]
    I2C3["qci2c850.sys (I2C3 @ 0x00888000)<br/>OP_MODE_GPI=1, GPII=5, QUPType=0 (冷启动防堆损坏)"]
    TOUCH["stfts521.sys (4 处 ARM64 修补 + 测试签名)<br/>适配 Pixel 3 FTM5 协议 (0x86 1B读 / 1080×2160) → HID 触控"]
    SHELL["自研原生 ARM64 WinPE 套件<br/>PixelDesktop.exe + TouchFM.exe + TouchKB.exe"]

    UEFI --> ACPI
    ACPI --> PEP
    ACPI --> QGP0
    QGP0 --> I2C3
    PEP --> TOUCH
    I2C3 --> TOUCH
    TOUCH --> SHELL
```

### 六大核心攻坚阶段与踩坑记录

| 阶段 | 遇到的问题 / 现象 | 根因定位方式 | 最终解决方案 |
| :--- | :--- | :--- | :--- |
| **1. UEFI 内存与蓝屏** | 引导 WinPE 立即蓝屏 `MEMORY_MANAGEMENT` | 核对 `blueline.dts` 保留内存区间与 UEFI HOB，发现内存区间重叠且 `SCM0` 设备异常 | 重写 `Pixel3Mem.c` 为 4 段严格无重叠保留区 + 完整 MMIO 映射；DSDT 中将 `SCM0` 设为 `_HID="NOPE0214", _STA=0` |
| **2. 驱动签名与时间偏差** | 触控驱动加载报 `Problem 18 / 0xe000022f` | UEFI RTC 初始时间偏差导致普通自签名证书判定过期，且 WinPE 要求规范 `.cat` | 编写 `sign_stfts521.ps1` 调用系统 `wintrust.dll` 生成 ARM64 `.cat` 并签发 **2010~2099** 长效自签名根证书，启动前导入 `ROOT` 与 `TrustedPublisher` |
| **3. I2C FIFO 死锁破案** | `OP_MODE_FIFO` 下加载触控驱动必卡死 | 在临时 TWRP 中只读提取原厂 `devcfg` 并编写 `decode_devcfg.py` 解码 TrustZone QUPv3 权限表 | **铁证实锤**：`QUP0_SE2 (0x888000)` 被 TrustZone 锁死 **`mode=2(GSI), bAllowFifo=0`**（全机唯一 `GSI ONLY` 总线），必须切至 `QGP0 + OP_MODE_GPI` |
| **4. 通道越权与堆损坏蓝屏** | 用 `GPII=2` 热重启 `qci2c` 触发 `KERNEL_MODE_HEAP_CORRUPTION` | 解码 `devcfg` `gpii_perms` 发现 `GPII 2` 归属 SLPI，合法 AP 通道为 `GPII 1,3,4,5,6,7` | 改用合法通道 **`GPII=5 (IRQ 281)`**；使用 `hivex` 将离线 `SYSTEM` 注册表 `qci2c Start=4` 禁跑，待 `QGP0` 就绪并写好 `Instance\3` 参数后再首次冷启动 `I2C3` |
| **5. SMMU 导致黑屏硬重启与挂起** | 加 SMMU 旁路前 `[5/5]` 立刻黑屏硬重启；初版 `S2CR_TYPE_BYPASS` 旁路后不再重启却无限挂起 | 反汇编 `qcgpi8180.sys`、`qci2c850.sys`、`qcsmmu850.sys` 并对照 Linux `arm-smmu-qcom.c` | 定位到 SDM845 Hypervisor 拦截 `S2CR_TYPE_BYPASS` 的 `bypass_quirk`；改为直接映射 `SID 0x0016→CB28`、`SID 0x0003→CB29`，写入 `CBAR=0x0001A203 (VMID=3 HLOS)`、`CBA2R=1`、清零 `CB_SCTLR`（关闭 `M` 及导致阻塞的 `CFCFG` 位）、清 `CB_FSR` 并刷新 TLB，**一击打通！** |
| **6. Pixel 3 FTM5 协议差异与触控桌面** | 小米 8 `stfts521.sys` 与 Pixel 3 FTM5 协议存在细微差异；WinPE 默认无桌面无键盘且无 x86 模拟层 | 对照 Google Android `blueline` 内核 `stm/fts.c` 反汇编比对；从 `boot.wim` 真 DLL 提取导出表构建 Clang ARM64 交叉编译链 | 对 `stfts521.sys` 实施 4 处 ARM64 机器码修补；零 Visual Studio 用 `clang + lld-link` 纯手工编写并编译 3 个原生 ARM64 GUI 应用（`PixelDesktop / TouchFM / TouchKB`），177 项 API 导入全部 100% 静态校验通过 |

### `stfts521.sys` 的 4 处 Pixel 3 FTM5 精确修补说明

详见 [`touch_driver/patch_pixel3_touch.py`](touch_driver/patch_pixel3_touch.py)：
1. **跳过小米 8 专有初始化指令**：NOP 掉 `SpbDeviceOpen` 中 4 条不兼容的厂商特定命令（保留核心扫描开启与中断使能）。
2. **修复事件数量掩码溢出**：Pixel 3 FTM5 将次轴高位放在 `event[7]` 的 bit 6..7，修补 `OnInterruptIsr` 对 `event[7]` 执行 `& 0x1F` 防越界。
3. **修复事件类型匹配**：Pixel 3 FTM5 将主轴高位放在 `event[0]` 的 bit 2..3，修补事件判断为 `(event[0] & 0xF0)`。
4. **修正 FIFO 读取命令长度与坐标上限**：将 `FIFO_CMD_READALL (0x86)` 写长度由 3 字节改为 Pixel 3 要求的 **1 字节**，并将默认分辨率从 `1080×2250` 改为 Pixel 3 原生 **`1079×2159`（1080×2160）**。

---

## 我们借用/参考了哪些开源项目与组件（Acknowledgements & Credits）

本项目的成功高度依赖开源社区多年积累的宝贵工作。以下是我们**明确借用、参考或依赖**的全部上游项目与组件清单：

### 1. UEFI 固件与底层框架
- **[sunshuyu/edk2-pixel3](https://github.com/sunshuyu/edk2-pixel3)** 与 **[5-Super-Rookie-5/edk2-Pixel3](https://github.com/5-Super-Rookie-5/edk2-Pixel3)**：本项目 UEFI 的直接代码底座（包含 `Pixel3Pkg`、`SimpleFbDxe`、基础 ACPI 与打包配置）。
- **[tianocore/edk2](https://github.com/tianocore/edk2)**（`3a3713e62c`）与 **[tianocore/edk2-platforms](https://github.com/tianocore/edk2-platforms)**（`cfdc7f907d`）：TianoCore EDK2 核心固件构建框架。

### 2. 高通 SDM845 Windows 驱动、ACPI 参考与触控驱动基础
- **Renegade Project ([edk2-porting](https://github.com/edk2-porting))**：
  - **[edk2-porting/WOA-Drivers](https://github.com/edk2-porting/WOA-Drivers)**：借用了 `SDM845 / dipper` 驱动集合中的高通基础平台驱动（`qcpep850`、`qcgpio850`、`qci2c850`、`qcgpi8180`、`qcabd`、`qcpdc`、`qcrpmh`、`qcpmic` 等），并反汇编了 `qcsmmu850.sys`、`qci2c850.sys`、`qcgpi8180.sys` 以对齐真实寄存器与注册表规范。
  - **[edk2-porting/FingerTipS-Touch](https://github.com/edk2-porting/FingerTipS-Touch)**：借用了其为小米 8（`dipper`）开发的 ST FingerTipS 触控驱动（`stfts521.sys`）作为基础，并对其实施了 4 处 ARM64 二进制修补以适配 Pixel 3 FTM5。
  - **[edk2-porting/edk2-sdm845](https://github.com/edk2-porting/edk2-sdm845)**：参考了 SDM845 平台 ACPI 模板（`qgpi.asl`、`cust_touch.asl`、`buses.asl`）。

### 3. Linux 内核硬件规范参考
- **Google Android Pixel 3 内核 ([android-msm-crosshatch-4.9-android12](https://android.googlesource.com/kernel/msm/+/refs/heads/android-msm-crosshatch-4.9-android12))**：
  - `drivers/input/touchscreen/stm/fts.c` / `ftsCore.c` / `ftsIO.c`（核实 Pixel 3 ST FTM5 I2C 协议、事件位域、`GPIO 136` 总线开关、`GPIO 99` 复位、`GPIO 125` 中断与 `LDO14/LDO19` 供电）。
  - `drivers/dma/qcom/msm_gpi.c` & `drivers/i2c/busses/i2c-qcom-geni.c`（核实 `i2c@888000` GSI 模式与 `qcom,gpii-mask`）。
- **Linux Mainline**：
  - `drivers/iommu/arm/arm-smmu/arm-smmu-qcom.c`（参考 SDM845 Hypervisor `bypass_quirk` 规避方案）。
  - `drivers/pinctrl/qcom/pinctrl-sdm845.c`（核实 `GPIO 27/28` 为 `qup2` 功能 1）。

### 4. 系统环境与开源工具链
- **Microsoft Windows 10 ADK (Build 19041.1) ARM64 WinPE Add-on**：微软官方免费 ARM64 WinPE 底包（需用户自行从微软官网下载）。
- **TWRP for Google Pixel 3 (`blueline`)**：`twrp-3.7.1_12-0-blueline.img`，仅用于临时 `fastboot boot` 挂载分区推送文件。
- **Android Platform Tools**（`adb` / `fastboot`）。
- **开源构建工具**：LLVM/Clang 21（`clang`、`lld-link`、`llvm-dlltool`）、`gcc-aarch64-linux-gnu`、`acpica-tools`（`iasl`）、`abootimg`、`wimlib-imagex`、`hivex`。

> **版权与合规声明**：为尊重各方版权并遵守 GitHub 规范，本仓库**不包含**微软原版 `boot.wim`、Windows 版权字体（`msyh.ttc`）、高通/ST 闭源 `.sys` 原始驱动、测试签名私钥，以及任何手机原厂分区固件备份。仓库中所有 `.c / .h / .S / .py / .ps1 / .sh / .asl` 代码、补丁、编译好的 `uefi/prebuilt/boot-blueline.img` 以及 `pe_shell/bin/*.exe` 均为本项目原创或基于开源项目的合规修改产物。

---

## 仓库目录结构

```text
Pixel3-Blueline-EFI-Windows/
├── README.md                                  # 本技术文档
├── docs/images/                               # 实机里程碑效果照
├── uefi/
│   ├── patches/edk2-pixel3-blueline-touch-smmu.patch  # 相对上游 edk2-pixel3 的完整 diff
│   ├── Pixel3Pkg/
│   │   ├── Library/Pixel3Lib/Pixel3Mem.c      # 修正内存映射防 MEMORY_MANAGEMENT
│   │   ├── Drivers/Pixel3Dxe/Pixel3Dxe.c      # APPS_SMMU CB28/CB29 旁路 + 5秒寄存器回显
│   │   ├── Drivers/Pixel3Dxe/Pixel3Dxe.inf
│   │   ├── blueline.fdf
│   │   └── AcpiTables/touch/DSDT_gpi_touch_v3.asl     # 完整触控 + GPI + PEP0 ACPI 表
│   ├── prebuilt/boot-blueline.img             # 已编译好的 UEFI 引导镜像 (1.8 MB)
│   └── scripts/build_uefi.sh                  # WSL 一键重新编译脚本
├── pe_shell/                                  # 100% 原创 ARM64 WinPE 触控桌面套件
│   ├── PixelDesktop.c                         # 触控桌面 + 实时状态卡 + 底部任务栏
│   ├── TouchFM.c                              # 竖屏触控大号文件管理器
│   ├── TouchKB.c                              # 不抢焦点智能自动弹出虚拟键盘
│   ├── win32_min.h / crt_min.c / chkstk.S     # 零 CRT 依赖极简 ARM64 Win32 底座
│   ├── setup_arm64_sdk.sh                     # 从 boot.wim 提取真 DLL 生成 .lib
│   ├── build_pe_shell.sh                      # Clang/LLD 一键交叉编译脚本
│   └── bin/{PixelDesktop,TouchFM,TouchKB}.exe # 已编译好的纯净 ARM64 成品 (共 50 KB)
├── touch_driver/
│   ├── patch_pixel3_touch.py                  # stfts521.sys 4 处 Pixel 3 FTM5 补丁脚本
│   ├── sign_stfts521.ps1                      # 2010~2099 测试签名与 .cat 制作脚本
│   ├── startnet.cmd                           # WinPE 驱动编排与触控桌面启动脚本
│   └── pack_desktop_wim.sh                    # 将桌面套件与脚本注入 boot.wim
└── tools/
    └── decode_devcfg.py                       # SDM845 devcfg QUPv3/GPII 权限只读解析器
```

---

## 快速复现指南

### 安全红线（务必遵守）
1. **绝不执行 `fastboot flash`**！全程仅使用 `fastboot boot uefi/prebuilt/boot-blueline.img` 临时引导，重启手机即可回到原厂系统。
2. **切勿修改或删除 `/dev/block/sda` 的 1~20 号原厂分区**；分区前务必用 `sgdisk` / `dd` 备份原始 GPT 分区表。
3. **严禁在 WinPE / Windows 中执行关机（`wpeutil shutdown` / `shutdown /s`）**！尤其是启用了 `UFS0` 驱动时，Windows `PEP0` 下电时序与 UEFI `PSCI_SYSTEM_OFF` 可能导致 PMIC/UFS 异常锁存或诱发 Pixel 3 掉入无法用软件救回的 `Qualcomm 9008 (EDL)` 模式。需要关机时请先硬重启回原厂 Fastboot，再在 Fastboot 菜单选择 `Power off`。
4. **仅限备用机操作，自担硬件变砖风险**：Pixel 3 原厂 UFS 闪存老化存在突发 9008 通病，且无公开签名 Firehose 救砖文件，请务必提前备份所有重要数据，勿用主力机折腾。
5. **从 TWRP 切回 UEFI 前请手动硬复位**：TWRP 内核显示驱动会改变 MDSS/DSI 状态，直接 `adb reboot bootloader` 热重启进 UEFI 容易花屏；请长按手机 **「电源键 + 音量减」约 10 秒** 触发 PMIC 冷复位进入 Fastboot 后再执行：
   ```powershell
   fastboot reboot bootloader
   fastboot boot uefi\prebuilt\boot-blueline.img
   ```

### 构建与部署步骤概要
1. **准备 WinPE 19041 ARM64 底包**：下载微软 Windows 10 19041 ADK WinPE Add-on 提取 `arm64/en-us/winpe.wim` 作为 `boot.wim`，并准备 `edk2-porting/WOA-Drivers`（`dipper`）中的 SDM845 基础驱动与 `stfts521.sys`。
2. **集成基础驱动并禁跑 `qci2c` 抢跑**：用 `DISM /Add-Driver /ForceUnsigned` 将 `qcpep850 / qcgpio850 / qci2c850 / qcabd / qcpdc / qcrpmh / qcpmic` 等基础驱动离线集成进 `boot.wim`，并将离线 `SYSTEM\ControlSet001\Services\qci2c\Start` 设为 `4`（避免在 `QGP0` 就绪前误以 FIFO 模式启动）。
3. **修补并签名触控驱动**：运行 `python3 touch_driver/patch_pixel3_touch.py` 修补 `stfts521.sys`，在 Windows 下运行 `touch_driver/sign_stfts521.ps1` 生成签名驱动与 `pixel3_testcert.reg`，放入 `boot.wim` 的 `/Windows/Drivers/09_touch/`（同时将 `qcgpi8180.*` 放入 `/Windows/Drivers/08_gpi/`）。
4. **注入原生 ARM64 触控桌面套件**（可选传入 Windows 字体 `msyh.ttc` 支持中文）：
   ```bash
   bash touch_driver/pack_desktop_wim.sh /path/to/boot.wim /mnt/c/Windows/Fonts/msyh.ttc
   ```
5. **（可选）自行重编桌面套件**：
   ```bash
   bash pe_shell/setup_arm64_sdk.sh /path/to/boot.wim
   bash pe_shell/build_pe_shell.sh
   ```
6. **部署到手机 WinPE 分区并临时引导 UEFI**：通过临时 TWRP 将配置好 `testsigning on` / `nointegritychecks on` 的 ESP 与 `boot.wim` 推送至新增分区，长按「电源键 + 音量减」10 秒硬复位进 Fastboot，再执行 `fastboot boot uefi/prebuilt/boot-blueline.img` 即可直达带触控的 Pixel 3 WinPE 桌面！

---

## 当前瓶颈与后续计划（Roadmap）

### 当前遇到的主要瓶颈
1. **Pixel 3 关机下电触发 `Qualcomm 9008 (EDL)` 的高危硬件限制**：
   - 在实机成功验证 `UFS0` 识别 119 GB 全部 6 个 LUN 后，于 WinPE 执行 `wpeutil shutdown` 并拔线，设备随后掉入无法通过软件退出的 `Qualcomm HS-USB QDLoader 9008 (EDL)` 模式（硬复位后仍立即回落 9008）；
   - 由于 Google 从未公开零售版 Pixel 3 的签名 Firehose 引导文件（`HWID 0x0008B0E100420004`），纯软件无法对硬件级 9008 进行刷机修复。当前测试机正在尝试彻底物理断电池电恢复，若确认硬件损坏将更换拆机主板继续推进。
2. **热重启显示管道冲突**：从 TWRP 直接热重启进 UEFI 仍可能花屏，需手动硬复位进 Fastboot。
3. **其余外设尚未移植**：USB 主机/OTG、电池电量与充电管理、GPU 硬件加速、Wi-Fi / 蓝牙 / 音频尚未启用。

### 未来计划（下一步打算做的事）
- [x] **WinPE 下原生 `UFS0` 机身存储验证**：已实机通过 `diskpart` 识别全 6 个 UFS LUN（119 GB `Disk 0` + GPT）；出于安全考虑暂未合入默认预编译 UEFI。
- [ ] **恢复/更换测试机主板并加固固件防 9008 机制**：
  - 在 DSDT 中移除 `PEP0` 对 `UFS0` 的 `DSTATE 3` 关机断电动作，防止 Windows 下电时序异常拉断 UFS 供电轨；
  - 在 UEFI 固件层将 `EfiResetShutdown` 安全重定向为重启，并在系统层彻底禁用危险关机路径。
- [ ] **先在 QEMU ARM64 虚拟机完成系统镜像离线预演**：在写入真机前，先用 QEMU `aarch64` + UEFI 验证完整版 Windows 10 ARM64（19041）镜像展开、双启动 BCD、`Unattend.xml` 免断网直进桌面、测试根证书与驱动库注入，大幅降低真机试错成本。
- [ ] **在 Pixel 3 实体机跑通完整版 Windows 10 ARM64 + 开机原生触控**：结合已验证的 `UFS0`、`I2C3._DEP={PEP0, QGP0}` 及自带 `Instance\3` 参数的 `qci2c850`，实现从开机即带原生触控的完整版 Windows 10 桌面。
- [ ] **修复 TWRP 热重启花屏并逐步适配更多外设**：排查 MDSS (`0x0AE00000`) 管道状态重置，并在进入完整版 Windows 后逐步推进 USB、电池/充电、GPU、Wi-Fi/蓝牙及音频驱动。

---

*本项目由 [@AriesLinux](https://github.com/AriesLinux) 与 AI 助手 Antigravity 协作实机调试完成。如本仓库对你的 Pixel 3 / SDM845 WOA 移植有帮助，欢迎 Star 或交流！*
