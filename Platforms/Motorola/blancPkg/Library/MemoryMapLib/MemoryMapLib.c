#include <Library/MemoryMapLib.h>

/*
 * Exact physical memory map for Motorola Razr Fold (blanc / XT2651-4 / SM8845 / alor),
 * aligned with:
 *   1. Stock blanc xbl_config.elf UEFI memorymap + registermap (ensures all regions
 *      touched by Qualcomm DXE binaries — RSRV0, PvmFw, PIL_Reserved, HLOS1,
 *      Display_Demura, DBI_Dump, Display_Reserved — are properly MMU-mapped)
 *   2. Mainline Linux 7.4 alor-motorola-blanc.dts & live /sys/firmware/fdt (protects
 *      all low-4G and high-14G Gunyah / TZ / ADSP / SLPI / PIL / ramoops carve-outs)
 */
STATIC
EFI_MEMORY_REGION_DESCRIPTOR
gMemoryDescriptor[] = {
  // Name, Address, Length, HobOption, ResourceType, ResourceAttribute, MemoryType, ArmAttribute

  // Low 2 GiB DDR Regions (0x80000000 .. 0x100000000)
  {"NOMAP",              0x80000000, 0x01960000, HobOnlyNoCacheSetting, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"RSRV0",              0x81960000, 0x000A0000, AddMem,                SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
  {"XBL_DT",             0x81A00000, 0x00060000, AddMem,                MEM_RES, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
  {"AOP",                0x81C00000, 0x000A0000, AddMem,                MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"TME",                0x81CA0000, 0x00044000, AddMem,                MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"UEFI_Log",           0x81CE4000, 0x00010000, AddMem,                MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"SEC_DATA_APPS",      0x81CFF000, 0x00001000, AddMem,                MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"SMEM",               0x81D00000, 0x00200000, AddMem,                MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"PDP_NS",             0x81F00000, 0x00100000, AddMem,                MEM_RES, UNCACHEABLE, Reserv, NS_DEVICE},
  {"CPUCP_Scandump",     0x82000000, 0x00380000, AddMem,                SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
  {"ADSP_MHI",           0x82380000, 0x00020000, AddMem,                SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
  {"SOCCP_SDI",          0x823A0000, 0x00040000, AddMem,                SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
  {"PMIC_Mini_Dump",     0x823E0000, 0x00080000, AddMem,                SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
  {"QupFw",              0x82460000, 0x00018000, AddMem,                SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
  {"PvmFw",              0x824A0000, 0x00100000, AddMem,                SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
  {"HYP_Database",       0x825A0000, 0x00060000, AddMem,                SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
  {"TZ_STATS",           0x82700000, 0x00100000, AddMem,                MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"DSM",                0x84A00000, 0x05F80000, AddMem,                SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
  {"PIL_Reserved",       0x8AA00000, 0x1A400000, AddMem,                MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"HLOS1",              0xA5000000, 0x02000000, AddMem,                SYS_MEM, SYS_MEM_CAP, Conv,   WRITE_BACK_XN},

  // UEFI Core Regions (exact match with blanc uefi.elf @ 0xA7000000 & xbl_config.elf DTB)
  {"FD_Reserved",        0xA7000000, 0x00100000, AddMem,                SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK},
  {"UEFI_FD",            0xA7100000, 0x00300000, AddMem,                SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK},
  {"UEFI_FD_Reserved",   0xA7400000, 0x00200000, AddMem,                SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK},
  {"CPU_Vectors",        0xA7600000, 0x00001000, AddMem,                SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK},
  {"Info_Blk",           0xA7601000, 0x00001000, AddMem,                SYS_MEM, SYS_MEM_CAP, RtData, WRITE_BACK_XN},
  {"MMU_PageTables",     0xA7602000, 0x00003000, AddMem,                SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK_XN},
  {"Log_Buffer",         0xA7605000, 0x00008000, AddMem,                SYS_MEM, SYS_MEM_CAP, RtData, WRITE_BACK_XN},
  {"UEFI_Stack",         0xA760D000, 0x00040000, AddMem,                SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK_XN},
  {"SEC_Heap",           0xA764D000, 0x0008C000, AddMem,                SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK_XN},
  {"Sched_Heap",         0xA76D9000, 0x00400000, AddMem,                SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK_XN},
  {"FV_Region",          0xA7AD9000, 0x00400000, AddMem,                SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK_XN},
  {"UEFI_RESV",          0xA7ED9000, 0x00127000, AddMem,                SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK_XN},

  // Kernel Staging & Motorola Pstore / Ramoops
  {"Kernel_Lo",          0xA8000000, 0x05FFF000, AddMem,                SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK_XN},
  {"MMI_Annotate",       0xADFFF000, 0x00001000, AddMem,                MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"Ramoops",            0xAE000000, 0x00060000, AddMem,                MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"Kernel_Hi",          0xAE060000, 0x09FA0000, AddMem,                SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK_XN},

  // XBL Ramdump, Display_Demura, DBI_Dump, ADSP/SLPI tail, and Clean DXE Heap (386.8 MiB)
  {"XBL_Ramdump",        0xB8000000, 0x001C0000, AddMem,                MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"Display_Demura",     0xB81C0000, 0x02C80000, AddMem,                MEM_RES, SYS_MEM_CAP, Reserv, WRITE_THROUGH_XN},
  {"DBI_Dump",           0xBAE40000, 0x00F00000, AddMem,                MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"ADSP_SLPI_Tail",     0xBBD40000, 0x023C0000, AddMem,                MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"DXE_Heap",           0xBE100000, 0x182D0000, AddMem,                SYS_MEM, SYS_MEM_CAP, Conv,   WRITE_BACK_XN},

  // Upper Low-4G Carve-outs & Continuous-Splash Framebuffer
  {"HYP_Heap",           0xD63D0000, 0x00A30000, AddMem,                SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
  {"WLAN_MSA",           0xD6E00000, 0x00C00000, AddMem,                SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
  {"Global_SYNC",        0xD7A00000, 0x00200000, AddMem,                MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"TZApps_Reserved",    0xD8000000, 0x06DB0000, AddMem,                MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"Display_Reserved",   0xFC800000, 0x02B00000, AddMem,                MEM_RES, SYS_MEM_CAP, Reserv, WRITE_THROUGH_XN},
  {"LLCC_LPI",           0xFF800000, 0x00600000, AddMem,                SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},

  // High 14 GiB DDR Gunyah Carve-outs (0x8_8000_0000 .. 0xC_0000_0000) from blanc live.dts
  {"HYP_High_0",         0x8AF6FD000ULL, 0x00903000, HobOnlyNoCacheSetting, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"HYP_High_1",         0x8B8500000ULL, 0x00200000, HobOnlyNoCacheSetting, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"HYP_High_2",         0x8BA500000ULL, 0x05B00000, HobOnlyNoCacheSetting, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"DDR_End_Reserved",   0xBFFFFF000ULL, 0x00001000, HobOnlyNoCacheSetting, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},

  // Shared IMEM
  {"IMEM_Cookie_Base",   0x14680000, 0x00001000, AddDev, MMAP_IO, INITIALIZED, Conv, NS_DEVICE},

  // SM8845 / Alor Register Regions (exact match with blanc xbl_config.elf DTB)
  {"IPC_ROUTER_TOP",     0x01100000, 0x00400000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"SECURITY_CONTROL",   0x00780000, 0x00007000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"QUP",                0x00800000, 0x00300000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"QUP1",               0x01900000, 0x00200000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"PRNG_CFG_PRNG",      0x010C0000, 0x0000C000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"CRYPTO0_CRYPTO",     0x01DC0000, 0x00040000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"TCSR_TCSR_REGS",     0x01F00000, 0x00100000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"PERIPH_SS",          0x08800000, 0x00100000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"USB",                0x0A600000, 0x00200000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"AOSS",               0x0B000000, 0x04000000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"TLMM",               0x0F000000, 0x01000000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"SMMU",               0x15000000, 0x00200000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"APSS_HM",            0x17000000, 0x08000000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE}
};

VOID
GetMemoryMap (
  OUT EFI_MEMORY_REGION_DESCRIPTOR **MemoryDescriptor,
  OUT UINT8                         *MemoryDescriptorCount)
{
  *MemoryDescriptor      = gMemoryDescriptor;
  *MemoryDescriptorCount = ARRAY_SIZE (gMemoryDescriptor);
}
