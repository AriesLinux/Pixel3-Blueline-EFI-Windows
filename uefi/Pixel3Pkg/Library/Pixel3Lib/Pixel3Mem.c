/** @file
*
*  Copyright (c) 2018, Linaro Limited. All rights reserved.
*
*  This program and the accompanying materials
*  are licensed and made available under the terms and conditions of the BSD License
*  which accompanies this distribution.  The full text of the license may be found at
*  http://opensource.org/licenses/bsd-license.php
*
*  THE PROGRAM IS DISTRIBUTED UNDER THE BSD LICENSE ON AN "AS IS" BASIS,
*  WITHOUT WARRANTIES OR REPRESENTATIONS OF ANY KIND, EITHER EXPRESS OR IMPLIED.
*
**/

#include <Library/ArmPlatformLib.h>
#include <Library/DebugLib.h>
#include <Library/HobLib.h>
#include <Library/PcdLib.h>
#include <Library/IoLib.h>
#include <Library/MemoryAllocationLib.h>

// The total number of descriptors, including the final "end-of-table" descriptor.
#define MAX_VIRTUAL_MEMORY_MAP_DESCRIPTORS 12

// DDR attributes
#define DDR_ATTRIBUTES_CACHED           ARM_MEMORY_REGION_ATTRIBUTE_WRITE_BACK
#define DDR_ATTRIBUTES_UNCACHED         ARM_MEMORY_REGION_ATTRIBUTE_UNCACHED_UNBUFFERED

#define SDM845_PERIPH_BASE              0x00000000
#define SDM845_PERIPH_SZ                0x80000000

STATIC struct ReservedMemory {
    EFI_PHYSICAL_ADDRESS         Offset;
    EFI_PHYSICAL_ADDRESS         Size;
} ReservedMemoryBuffer [] = {
    // Strictly disjoint sorted regions (no zero-length gaps) aligned with blueline.dts + edk2-sdm845
    { 0x85700000, 0x00810000 },    // hyp + MPSS_EFS + xbl + GPU PRR (0x85700000..0x85f10000)
    { 0x85fc0000, 0x04940000 },    // AOP + AOP_CMD_DB + SMEM(0x86000000) + TZ + removed_region + TZApps (0x85fc0000..0x8a900000)
    { 0x8ab00000, 0x0f420000 },    // qseecom/TGCM/TCMA + PIL regions + RMTB/RFMB/RFAB (0x8ab00000..0x99f20000)
    { 0x9d330000, 0x048f0000 },    // DBI Dump + cont_splash/Display(0x9d400000) + easel_mem + ramoops (0x9d330000..0xa1c20000)
};

VOID
ArmPlatformGetVirtualMemoryMap (
    IN ARM_MEMORY_REGION_DESCRIPTOR **VirtualMemoryMap
) {
    ARM_MEMORY_REGION_ATTRIBUTES  CacheAttributes;
    ARM_MEMORY_REGION_DESCRIPTOR  *VirtualMemoryTable;
    EFI_RESOURCE_ATTRIBUTE_TYPE   SysMemAttributes;
    EFI_RESOURCE_ATTRIBUTE_TYPE   ResMemAttributes;
    UINTN                         Index = 0, Count;
    EFI_PHYSICAL_ADDRESS          Cursor, MemEnd;

    SysMemAttributes = (
        EFI_RESOURCE_ATTRIBUTE_PRESENT |
        EFI_RESOURCE_ATTRIBUTE_INITIALIZED |
        EFI_RESOURCE_ATTRIBUTE_TESTED |
        EFI_RESOURCE_ATTRIBUTE_UNCACHEABLE |
        EFI_RESOURCE_ATTRIBUTE_WRITE_COMBINEABLE |
        EFI_RESOURCE_ATTRIBUTE_WRITE_THROUGH_CACHEABLE |
        EFI_RESOURCE_ATTRIBUTE_WRITE_BACK_CACHEABLE |
        EFI_RESOURCE_ATTRIBUTE_EXECUTION_PROTECTABLE
    );

    ResMemAttributes = (
        EFI_RESOURCE_ATTRIBUTE_PRESENT |
        EFI_RESOURCE_ATTRIBUTE_INITIALIZED |
        EFI_RESOURCE_ATTRIBUTE_TESTED |
        EFI_RESOURCE_ATTRIBUTE_UNCACHEABLE |
        EFI_RESOURCE_ATTRIBUTE_WRITE_COMBINEABLE
    );

    // Emit clean non-overlapping system memory and reserved memory HOBs directly
    Cursor = PcdGet64 (PcdSystemMemoryBase);
    MemEnd = Cursor + PcdGet64 (PcdSystemMemorySize);
    Count  = sizeof (ReservedMemoryBuffer) / sizeof (struct ReservedMemory);

    for (Index = 0; Index < Count; Index++) {
        EFI_PHYSICAL_ADDRESS ResStart = ReservedMemoryBuffer[Index].Offset;
        EFI_PHYSICAL_ADDRESS ResSize  = ReservedMemoryBuffer[Index].Size;
        if (ResStart > Cursor) {
            BuildResourceDescriptorHob (
                EFI_RESOURCE_SYSTEM_MEMORY,
                SysMemAttributes,
                Cursor,
                ResStart - Cursor
            );
        }
        BuildResourceDescriptorHob (
            EFI_RESOURCE_MEMORY_RESERVED,
            ResMemAttributes,
            ResStart,
            ResSize
        );
        Cursor = ResStart + ResSize;
    }
    if (Cursor < MemEnd) {
        BuildResourceDescriptorHob (
            EFI_RESOURCE_SYSTEM_MEMORY,
            SysMemAttributes,
            Cursor,
            MemEnd - Cursor
        );
    }

    ASSERT (VirtualMemoryMap != NULL);
    VirtualMemoryTable = (ARM_MEMORY_REGION_DESCRIPTOR *)AllocatePages (
                             EFI_SIZE_TO_PAGES (sizeof(ARM_MEMORY_REGION_DESCRIPTOR) * MAX_VIRTUAL_MEMORY_MAP_DESCRIPTORS)
                         );
    if (VirtualMemoryTable == NULL)
        return;

    CacheAttributes = DDR_ATTRIBUTES_CACHED;
    Index = 0;
    // DDR section
    VirtualMemoryTable[Index].PhysicalBase    = PcdGet64 (PcdSystemMemoryBase);
    VirtualMemoryTable[Index].VirtualBase     = PcdGet64 (PcdSystemMemoryBase);
    VirtualMemoryTable[Index].Length          = PcdGet64 (PcdSystemMemorySize);
    VirtualMemoryTable[Index].Attributes      = CacheAttributes;
    // SDM845 SOC peripherals
    VirtualMemoryTable[++Index].PhysicalBase  = SDM845_PERIPH_BASE;
    VirtualMemoryTable[Index].VirtualBase     = SDM845_PERIPH_BASE;
    VirtualMemoryTable[Index].Length          = SDM845_PERIPH_SZ;
    VirtualMemoryTable[Index].Attributes      = ARM_MEMORY_REGION_ATTRIBUTE_DEVICE;
    // End of Table
    VirtualMemoryTable[++Index].PhysicalBase  = 0;
    VirtualMemoryTable[Index].VirtualBase     = 0;
    VirtualMemoryTable[Index].Length          = 0;
    VirtualMemoryTable[Index].Attributes      = (ARM_MEMORY_REGION_ATTRIBUTES)0;
    ASSERT((Index + 1) <= MAX_VIRTUAL_MEMORY_MAP_DESCRIPTORS);
    *VirtualMemoryMap = VirtualMemoryTable;
}
