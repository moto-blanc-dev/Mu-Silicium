##
#  Copyright (c) 2011 - 2022, ARM Limited. All rights reserved.
#  Copyright (c) 2014, Linaro Limited. All rights reserved.
#  Copyright (c) 2015 - 2020, Intel Corporation. All rights reserved.
#  Copyright (c) 2018, Bingxing Wang. All rights reserved.
#  Copyright (c) Microsoft Corporation.
#
#  SPDX-License-Identifier: BSD-2-Clause-Patent
##

################################################################################
#
# Defines Section - statements that will be processed to create a Makefile.
#
################################################################################
[Defines]
  PLATFORM_NAME                  = blanc
  PLATFORM_GUID                  = 7D2E54B8-9F1A-4C63-8B47-3E0C61D2A9F5
  PLATFORM_VERSION               = 0.1
  DSC_SPECIFICATION              = 0x00010005
  OUTPUT_DIRECTORY               = Build/blancPkg
  SUPPORTED_ARCHITECTURES        = AARCH64
  BUILD_TARGETS                  = RELEASE|DEBUG
  SKUID_IDENTIFIER               = DEFAULT
  FLASH_DEFINITION               = blancPkg/blanc.fdf
  USE_CUSTOM_DISPLAY_DRIVER      = 0

!include MolokaiPkg/MolokaiPkg.dsc.inc

[PcdsFixedAtBuild]
  #
  # DDR Memory
  #
  gArmTokenSpaceGuid.PcdSystemMemoryBase|0x80000000

  #
  # UEFI Stack (verified against blanc xbl_config.elf DTB)
  #
  gArmPlatformTokenSpaceGuid.PcdCPUCoresStackBase|0xA760D000
  gArmPlatformTokenSpaceGuid.PcdCPUCorePrimaryStackSize|0x40000

  #
  # SMBIOS
  #
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemManufacturer|"Motorola"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemModel|"Razr Fold"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemRetailModel|"blanc"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemRetailSku|"XT2651-4"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemBoardModel|"blanc"

  #
  # Simple Frame Buffer (Primary 8.09" inner foldable CSOT NT37900 panel)
  #
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferWidth|2484
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferHeight|2232
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferColorDepth|32

  #
  # Platform PEI
  #
  gQcomPkgTokenSpaceGuid.PcdPlatformType|"LA"

[PcdsDynamicDefault]
  #
  # Console Output (0 = auto-select highest text mode: 155x58 at 2x font scale on 2484x2232)
  #
  gEfiMdeModulePkgTokenSpaceGuid.PcdConOutColumn|0
  gEfiMdeModulePkgTokenSpaceGuid.PcdConOutRow|0

[LibraryClasses]
  #
  # Memory Libraries
  #
  MemoryMapLib|blancPkg/Library/MemoryMapLib/MemoryMapLib.inf

  #
  # QCOM Libraries
  #
  ConfigurationMapLib|blancPkg/Library/ConfigurationMapLib/ConfigurationMapLib.inf

  #
  # Console Libraries
  #
  GraphicsConsoleHelperLib|blancPkg/Library/GraphicsConsoleHelperLib/GraphicsConsoleHelper.inf

!if $(TARGET) == DEBUG
  SerialPortLib|blancPkg/Library/FrameBufferSerialPortLib/FrameBufferSerialPortLib.inf
!endif

[Components]
  #
  # Rotated SimpleFbDxe (upright 2232x2484 on 2484x2232 inner panel)
  #
  blancPkg/Drivers/SimpleFbDxe/SimpleFbDxe.inf

  #
  # Graphics Console (2x scaled font for 2232x2484 upright foldable display)
  #
  blancPkg/Drivers/GraphicsConsoleDxe/GraphicsConsoleDxe.inf

  #
  # Android Super Logical Partition & Nested GPT Virtual Disk Driver
  # (Allows placing EFI ESP inside a dynamic logical partition in `super`)
  #
  blancPkg/Drivers/SuperLpDiskDxe/SuperLpDiskDxe.inf
