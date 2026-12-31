/** @file
*
*  Copyright (c) 2018, Linaro Ltd. All rights reserved.
*
*  This program and the accompanying materials
*  are licensed under the terms and conditions of the BSD License
*  which accompanies this distribution.  The full text of the license may be found at
*  http://opensource.org/licenses/bsd-license.php
*
*  THE PROGRAM IS DISTRIBUTED UNDER THE BSD LICENSE ON AN "AS IS" BASIS,
*  WITHOUT WARRANTIES OR REPRESENTATIONS OF ANY KIND, EITHER EXPRESS OR IMPLIED.
*
**/

#include <Guid/EventGroup.h>

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/CacheMaintenanceLib.h>
#include <Library/DebugLib.h>
#include <Library/DevicePathLib.h>
#include <Library/IoLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>
#include <Library/SerialPortLib.h>
#include <Library/TimerLib.h>
#include <Library/UefiBootManagerLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>

#include <Protocol/Cpu.h>
#include <Protocol/DevicePathFromText.h>
#include <Protocol/EmbeddedGpio.h>
#include <Protocol/LoadedImage.h>
#include <Protocol/PlatformBootManager.h>

#include "Pixel3Dxe.h"

EFI_CPU_ARCH_PROTOCOL     *gCpu;

#define APPS_SMMU_BASE          0x15000000ULL
#define SMMU_GR0_sCR0           (APPS_SMMU_BASE + 0x0000ULL)
#define SMMU_GR0_IDR0           (APPS_SMMU_BASE + 0x0020ULL)
#define SMMU_GR0_IDR1           (APPS_SMMU_BASE + 0x0024ULL)
#define SMMU_GR0_GFSR           (APPS_SMMU_BASE + 0x0048ULL)
#define SMMU_GR0_TLBIALLNSNH    (APPS_SMMU_BASE + 0x0060ULL)
#define SMMU_GR0_TLBGSYNC       (APPS_SMMU_BASE + 0x0070ULL)
#define SMMU_GR0_TLBGSTATUS     (APPS_SMMU_BASE + 0x0074ULL)
#define SMMU_GR0_SMR(n)         (APPS_SMMU_BASE + 0x0800ULL + ((UINT64)(n) * 4ULL))
#define SMMU_GR0_S2CR(n)        (APPS_SMMU_BASE + 0x0C00ULL + ((UINT64)(n) * 4ULL))
#define SMMU_GR1_CBAR(cb)       (APPS_SMMU_BASE + 0x1000ULL + ((UINT64)(cb) * 4ULL))
#define SMMU_GR1_CBA2R(cb)      (APPS_SMMU_BASE + 0x1800ULL + ((UINT64)(cb) * 4ULL))
#define SMMU_CB_SCTLR(cb)       (APPS_SMMU_BASE + 0x40000ULL + ((UINT64)(cb) * 0x1000ULL))
#define SMMU_CB_FSR(cb)         (APPS_SMMU_BASE + 0x40000ULL + ((UINT64)(cb) * 0x1000ULL) + 0x58ULL)

// CBAR for Stage-1 with Stage-2 bypass + MEMATTR=0xA + BPSHCFG=2 (Inner Shareable) + VMID=3 (HLOS)
#define QCOM_CBAR_S1_HLOS_BYPASS  0x0001A203U

STATIC CHAR16  mSmmuLog[2048];
STATIC UINTN   mSmmuLogLen = 0;
STATIC BOOLEAN mSmmuPrinted = FALSE;

STATIC
VOID
AppendSmmuLog (
  IN CONST CHAR16  *Format,
  ...
  )
{
  VA_LIST  Marker;
  UINTN    Added;

  if (mSmmuLogLen >= (ARRAY_SIZE (mSmmuLog) - 2)) {
    return;
  }

  VA_START (Marker, Format);
  Added = UnicodeVSPrint (
            mSmmuLog + mSmmuLogLen,
            (ARRAY_SIZE (mSmmuLog) - mSmmuLogLen) * sizeof (CHAR16),
            Format,
            Marker
            );
  VA_END (Marker);
  mSmmuLogLen += Added;
}

STATIC
VOID
SmmuTlbFlush (
  IN VOID
  )
{
  UINT32  Loop;

  MmioWrite32 (SMMU_GR0_TLBIALLNSNH, 0);
  MemoryFence ();
  MmioWrite32 (SMMU_GR0_TLBGSYNC, 0);
  MemoryFence ();

  for (Loop = 0; Loop < 10000; Loop++) {
    if ((MmioRead32 (SMMU_GR0_TLBGSTATUS) & BIT0) == 0) {
      break;
    }
  }
}

STATIC
VOID
ConfigureSingleSidCbBypass (
  IN UINT32  NumSmr,
  IN UINT32  NumCb,
  IN UINT16  Sid,
  IN UINT32  CbIdx
  )
{
  UINT32  Idx;
  INT32   TargetSlot = -1;
  INT32   FreeSlot   = -1;
  UINT32  Smr;
  UINT32  S2cr;
  UINT32  CbarOld;
  UINT32  CbarNew;
  UINT32  Cba2rNew;
  UINT32  SctlrOld;
  UINT32  SctlrNew;
  UINT32  FsrOld;
  UINT32  FsrNew;

  for (Idx = 0; Idx < NumSmr; Idx++) {
    Smr = MmioRead32 (SMMU_GR0_SMR (Idx));
    if ((Smr & BIT31) != 0) {
      if ((Smr & 0x7FFFU) == Sid) {
        TargetSlot = (INT32)Idx;
        break;
      }
    } else if (FreeSlot < 0) {
      FreeSlot = (INT32)Idx;
    }
  }

  if (TargetSlot < 0) {
    TargetSlot = FreeSlot;
  }

  if ((TargetSlot < 0) || (CbIdx >= NumCb)) {
    AppendSmmuLog (L"SID %04x: NO SLOT/CB (slot=%d cb=%u)\r\n", Sid, TargetSlot, CbIdx);
    return;
  }

  Smr  = MmioRead32 (SMMU_GR0_SMR ((UINT32)TargetSlot));
  S2cr = MmioRead32 (SMMU_GR0_S2CR ((UINT32)TargetSlot));
  AppendSmmuLog (L"SID %04x PRE  s=%d SMR=%08x S2CR=%08x\r\n", Sid, TargetSlot, Smr, S2cr);

  // Disable SMR entry while reconfiguring
  MmioWrite32 (SMMU_GR0_SMR ((UINT32)TargetSlot), 0);
  MemoryFence ();

  // Program dedicated HLOS Context Bank in Stage-1 Disabled (M=0, CFCFG=0 no stall) bypass mode
  CbarOld  = MmioRead32 (SMMU_GR1_CBAR (CbIdx));
  SctlrOld = MmioRead32 (SMMU_CB_SCTLR (CbIdx));
  FsrOld   = MmioRead32 (SMMU_CB_FSR (CbIdx));

  // Set CBAR: TYPE=01 (S1_TRANS_S2_BYPASS), MEMATTR=0xA, BPSHCFG=2, VMID=3 (HLOS)
  MmioWrite32 (SMMU_GR1_CBAR (CbIdx), QCOM_CBAR_S1_HLOS_BYPASS);
  MemoryFence ();

  // Set CBA2R: VA64=1
  MmioWrite32 (SMMU_GR1_CBA2R (CbIdx), 0x00000001U);
  MemoryFence ();

  // Clear SCTLR completely (M=0 bypass, CFCFG=0 no stall, CFIE=0, HUPCF=0)
  MmioWrite32 (SMMU_CB_SCTLR (CbIdx), 0x00000000U);
  MemoryFence ();

  // Clear any latched FSR bits (W1C)
  if (FsrOld != 0) {
    MmioWrite32 (SMMU_CB_FSR (CbIdx), FsrOld);
    MemoryFence ();
  }

  // Bind SMR/S2CR with S2CR_TYPE_TRANS (00) -> CbIdx (avoids SDM845 Hypervisor S2CR_TYPE_BYPASS quirk!)
  MmioWrite32 (SMMU_GR0_S2CR ((UINT32)TargetSlot), CbIdx & 0xFFU);
  MemoryFence ();
  MmioWrite32 (SMMU_GR0_SMR ((UINT32)TargetSlot), 0x80000000U | (UINT32)Sid);
  MemoryFence ();

  SmmuTlbFlush ();

  Smr      = MmioRead32 (SMMU_GR0_SMR ((UINT32)TargetSlot));
  S2cr     = MmioRead32 (SMMU_GR0_S2CR ((UINT32)TargetSlot));
  CbarNew  = MmioRead32 (SMMU_GR1_CBAR (CbIdx));
  Cba2rNew = MmioRead32 (SMMU_GR1_CBA2R (CbIdx));
  SctlrNew = MmioRead32 (SMMU_CB_SCTLR (CbIdx));
  FsrNew   = MmioRead32 (SMMU_CB_FSR (CbIdx));

  AppendSmmuLog (
    L"SID %04x POST s=%d CB=%u SMR=%08x S2CR=%08x\r\n",
    Sid, TargetSlot, CbIdx, Smr, S2cr
    );
  AppendSmmuLog (
    L"  CB%u CBAR:%08x->%08x A2R:%08x SCTLR:%08x->%08x FSR:%08x->%08x\r\n",
    CbIdx, CbarOld, CbarNew, Cba2rNew, SctlrOld, SctlrNew, FsrOld, FsrNew
    );
}

STATIC
VOID
ConfigureQupSmmuBypass (
  IN VOID
  )
{
  UINT32  Scr0;
  UINT32  Idr0;
  UINT32  Idr1;
  UINT32  Gfsr;
  UINT32  NumSmr;
  UINT32  NumCb;
  UINT32  Idx;
  UINT32  ValidCnt;
  UINT32  Smr;
  UINT32  S2cr;

  Scr0   = MmioRead32 (SMMU_GR0_sCR0);
  Idr0   = MmioRead32 (SMMU_GR0_IDR0);
  Idr1   = MmioRead32 (SMMU_GR0_IDR1);
  Gfsr   = MmioRead32 (SMMU_GR0_GFSR);
  NumSmr = Idr0 & 0xFFU;
  NumCb  = Idr1 & 0xFFU;

  AppendSmmuLog (
    L"[Pixel3 SMMU v2] sCR0=%08x IDR0=%08x(%u) IDR1=%08x(%u) GFSR=%08x\r\n",
    Scr0, Idr0, NumSmr, Idr1, NumCb, Gfsr
    );

  if ((NumSmr == 0) || (NumSmr > 128) || ((Idr1 & BIT31) != 0)) {
    AppendSmmuLog (L"[Pixel3 SMMU v2] Unexpected SMMU config, skip!\r\n");
    return;
  }

  ValidCnt = 0;
  AppendSmmuLog (L"Active SMRs:");
  for (Idx = 0; Idx < NumSmr; Idx++) {
    Smr = MmioRead32 (SMMU_GR0_SMR (Idx));
    if ((Smr & BIT31) != 0) {
      S2cr = MmioRead32 (SMMU_GR0_S2CR (Idx));
      if (ValidCnt < 8) {
        AppendSmmuLog (L" [%u:%04x->%06x]", Idx, Smr & 0x7FFFU, S2cr & 0xFFFFFFU);
      }
      ValidCnt++;
    }
  }
  AppendSmmuLog (L" (tot=%u)\r\n", ValidCnt);

  // QUP0 GPI DMA (0x800000): SID=0x0016 -> CB28 (HLOS in qcsmmu850.inf)
  ConfigureSingleSidCbBypass (NumSmr, NumCb, 0x0016, 28);
  // QUP0 GENI SE (0x8c0000): SID=0x0003 -> CB29 (HLOS in qcsmmu850.inf)
  ConfigureSingleSidCbBypass (NumSmr, NumCb, 0x0003, 29);
}

VOID
InitPeripherals (
  IN VOID
  )
{
  EFI_STATUS  Status;

  Status = gCpu->SetMemoryAttributes (gCpu, 0xa1a10000, 0x200000,
                  EFI_MEMORY_UC | EFI_MEMORY_XP);
  ASSERT_EFI_ERROR (Status);
  Status = gCpu->SetMemoryAttributes (gCpu, 0x9d400000, 0x2400000,
                  EFI_MEMORY_WC | EFI_MEMORY_XP);
  ASSERT_EFI_ERROR (Status);
}

STATIC
VOID
OnEndOfDxe (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  ConfigureQupSmmuBypass ();
}

STATIC
VOID
OnReadyToBoot (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  if (mSmmuPrinted) {
    return;
  }
  mSmmuPrinted = TRUE;

  if (mSmmuLogLen > 0) {
    Print (L"\r\n%s\r\n", mSmmuLog);
    // Pause 5 seconds so registers are readable on screen
    gBS->Stall (5000000);
  }
}

EFI_STATUS
EFIAPI
Pixel3EntryPoint (
  IN EFI_HANDLE         ImageHandle,
  IN EFI_SYSTEM_TABLE   *SystemTable
  )
{
  EFI_STATUS  Status;
  EFI_EVENT   EndOfDxeEvent;
  EFI_EVENT   ReadyToBootEvent;

  Status = gBS->LocateProtocol (&gEfiCpuArchProtocolGuid, NULL, (VOID **)&gCpu);
  ASSERT_EFI_ERROR (Status);

  InitPeripherals ();

  Status = gBS->CreateEventEx (
                  EVT_NOTIFY_SIGNAL,
                  TPL_CALLBACK,
                  OnEndOfDxe,
                  NULL,
                  &gEfiEndOfDxeEventGroupGuid,
                  &EndOfDxeEvent
                  );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = gBS->CreateEventEx (
                  EVT_NOTIFY_SIGNAL,
                  TPL_CALLBACK,
                  OnReadyToBoot,
                  NULL,
                  &gEfiEventReadyToBootGuid,
                  &ReadyToBootEvent
                  );
  return Status;
}
