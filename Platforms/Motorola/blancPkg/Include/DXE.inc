  INF MdeModulePkg/Core/Dxe/DxeMain.inf
  INF MdeModulePkg/Universal/PCD/Dxe/Pcd.inf

  INF Binaries/blanc/QcomPkg/Drivers/EnvDxe/EnvDxeEnhanced.inf

  INF MdeModulePkg/Universal/ReportStatusCodeRouter/RuntimeDxe/ReportStatusCodeRouterRuntimeDxe.inf
  INF MdeModulePkg/Universal/StatusCodeHandler/RuntimeDxe/StatusCodeHandlerRuntimeDxe.inf
  INF ArmPkg/Drivers/CpuDxe/CpuDxe.inf
  INF MdeModulePkg/Core/RuntimeDxe/RuntimeDxe.inf
  INF Binaries/blanc/MbmPkg/Core/Drivers/MotUtagsDxe/MotUtagsDxe.inf
  INF Binaries/blanc/MbmPkg/Core/Drivers/MotUtagsDictDxe/MotUtagsDictDxe.inf
  INF Binaries/blanc/MbmPkg/Core/Drivers/MotStorageDxe/MotStorageDxe.inf
  INF Binaries/blanc/MbmPkg/Core/Drivers/MotBootFlagsDxe/MotBootFlagsDxe.inf
  INF MdeModulePkg/Universal/SecurityStubDxe/SecurityStubDxe.inf

  INF Binaries/blanc/QcomPkg/Drivers/ShmBridgeDxe/ShmBridgeDxeLA.inf
  INF Binaries/blanc/QcomPkg/Drivers/TzDxe/ScmDxeCompat.inf
  INF Binaries/blanc/QcomPkg/Drivers/TzDxe/TzDxeLA.inf
  INF MdeModulePkg/Universal/WatchdogTimerDxe/WatchdogTimer.inf
  INF MdeModulePkg/Universal/CapsuleRuntimeDxe/CapsuleRuntimeDxe.inf
  INF MdeModulePkg/Universal/Variable/RuntimeDxe/VariableRuntimeDxe.inf
  INF EmbeddedPkg/EmbeddedMonotonicCounter/EmbeddedMonotonicCounter.inf
  INF MdeModulePkg/Universal/ResetSystemRuntimeDxe/ResetSystemRuntimeDxe.inf
  INF EmbeddedPkg/RealTimeClockRuntimeDxe/RealTimeClockRuntimeDxe.inf
  INF EmbeddedPkg/MetronomeDxe/MetronomeDxe.inf
  INF MdeModulePkg/Universal/HiiDatabaseDxe/HiiDatabaseDxe.inf

  INF ArmPkg/Drivers/ArmGicDxe/ArmGicDxe.inf
  INF ArmPkg/Drivers/TimerDxe/TimerDxe.inf

  INF Binaries/blanc/QcomPkg/Drivers/ChipInfoDxe/ChipInfoDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/PlatformInfoDxe/PlatformInfoDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/DALSYSDxe/DALSYSDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/HALIOMMUDxe/HALIOMMUDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/HWIODxe/HWIODxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/QupDxe/QupDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/GpiDxe/GpiDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/I2CDxe/I2CDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/SPIDxe/SPIDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/TLMMDxe/TLMMDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/PmicDxe/PmicDxeLa.inf

  INF MdeModulePkg/Universal/DevicePathDxe/DevicePathDxe.inf

  INF Binaries/blanc/MdeModulePkg/Universal/Disk/DiskIoDxe/DiskIoDxe.inf
  INF Binaries/blanc/MdeModulePkg/Universal/Disk/PartitionDxe/PartitionDxe.inf

  INF FatPkg/EnhancedFatDxe/Fat.inf
  INF MdeModulePkg/Universal/Disk/UnicodeCollation/EnglishDxe/EnglishDxe.inf

  INF Binaries/blanc/QcomPkg/Drivers/UFSDxe/UFSDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/CmdDbDxe/CmdDbDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/PwrUtilsDxe/PwrUtilsDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/RpmhDxe/RpmhDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/NpaDxe/NpaDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/ULogDxe/ULogDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/MailboxDxe/MailboxDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/QcomScmiDxe/QcomScmiDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/VcsDxe/VcsDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/ClockDxe/ClockDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/SPMIDxe/SPMIDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/ICBDxe/ICBDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/SmemDxe/SmemDxe.inf

  INF MdeModulePkg/Universal/BdsDxe/BdsDxe.inf

  INF Binaries/blanc/QcomPkg/Drivers/RscDxe/RscDxe.inf

  INF EmbeddedPkg/SimpleTextInOutSerial/SimpleTextInOutSerial.inf
  INF MdeModulePkg/Universal/PrintDxe/PrintDxe.inf
  INF MdeModulePkg/Universal/Console/ConPlatformDxe/ConPlatformDxe.inf
  INF MdeModulePkg/Universal/Console/ConSplitterDxe/ConSplitterDxe.inf
  INF blancPkg/Drivers/GraphicsConsoleDxe/GraphicsConsoleDxe.inf

!if $(USE_CUSTOM_DISPLAY_DRIVER) == 1
  INF Binaries/blanc/QcomPkg/Drivers/CPRDxe/CPRDxe.inf
!endif
  # SdccDxe omitted (Motorola Razr Fold blanc has no microSD slot)
  INF Binaries/blanc/QcomPkg/Drivers/FeatureEnablerDxe/FeatureEnablerDxe.inf

!if $(USE_CUSTOM_DISPLAY_DRIVER) == 1
  INF Binaries/blanc/QcomPkg/Drivers/DisplayDxe/DisplayDxe.inf
!else
  INF blancPkg/Drivers/SimpleFbDxe/SimpleFbDxe.inf
!endif

  INF Binaries/blanc/QcomPkg/Drivers/ButtonsDxe/ButtonsDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/ChargerExDxe/ChargerExDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/IPCCDxe/IPCCDxe.inf
  #INF Binaries/blanc/QcomPkg/Drivers/GLinkDxe/GLinkDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/PmicGlinkDxe/PmicGlinkSoccpDxe.inf
  #INF Binaries/blanc/QcomPkg/Drivers/QcomChargerDxe/QcomChargerDxeLAGio.inf
  INF Binaries/blanc/QcomPkg/Drivers/UsbPwrCtrlDxe/UsbPwrCtrlDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/TsensDxe/TsensDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/DDRInfoDxe/DDRInfoDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/UsbfnDwc3Dxe/UsbfnDwc3Dxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/XhciPciEmulationDxe/XhciPciEmulationDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/XhciDxe/XhciDxe.inf

  INF MdeModulePkg/Bus/Usb/UsbBusDxe/UsbBusDxe.inf
  INF MdeModulePkg/Bus/Usb/UsbKbDxe/UsbKbDxe.inf
  INF MdeModulePkg/Bus/Usb/UsbMassStorageDxe/UsbMassStorageDxe.inf

  INF Binaries/blanc/QcomPkg/Drivers/UsbMsdDxe/UsbMsdDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/UsbDeviceDxe/UsbDeviceDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/UsbConfigDxe/UsbConfigDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/UsbInitDxe/UsbInitDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/UCDxe/UCDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/RNGDxe/RngDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/PILDxe/PILDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/PILProxyDxe/PILProxyDxe.inf
  INF Binaries/blanc/QcomPkg/Drivers/SPSSDxe/SPSSDxe.inf
