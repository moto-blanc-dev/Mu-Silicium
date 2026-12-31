#include <Library/DebugLib.h>
#include <Library/FrameBufferBltLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/MemoryMapHelperLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/CacheMaintenanceLib.h>
#include <Library/PcdLib.h>

#include <Configuration/BootDevices.h>

/*
 * Rotated SimpleFbDxe for Motorola Razr Fold (blanc) inner 8.09" foldable panel.
 *
 * Hardware splash framebuffer at 0xFC800000 is 2484 (HW_W) x 2232 (HW_H) x 32bpp,
 * physically rotated 270 deg CCW relative to upright inner-screen orientation
 * (USB-C at bottom, punch-hole camera at top-right).
 *
 * This driver exposes upright GOP mode 2232 x 2484 backed by an internal shadow
 * buffer and blits dirty rectangles into 0xFC800000 with exact 270 deg rotation:
 *   hw_x = ly, hw_y = (HW_H - 1) - lx
 */

STATIC FRAME_BUFFER_CONFIGURE  *FrameBufferConfiguration = NULL;
STATIC UINT32                  *mHwFrameBuffer           = NULL;
STATIC UINT32                  *mShadowFrameBuffer       = NULL;
STATIC UINT32                   mHwWidth                 = 0;
STATIC UINT32                   mHwHeight                = 0;
STATIC UINT32                   mLogWidth                = 0;
STATIC UINT32                   mLogHeight               = 0;

STATIC
VOID
FlushRotatedRect (
  IN UINTN  DestX,
  IN UINTN  DestY,
  IN UINTN  Width,
  IN UINTN  Height
  )
{
  if ((mHwFrameBuffer == NULL) || (mShadowFrameBuffer == NULL) ||
      (Width == 0) || (Height == 0))
  {
    return;
  }

  UINTN  MaxX = DestX + Width;
  UINTN  MaxY = DestY + Height;
  if (MaxX > mLogWidth) {
    MaxX = mLogWidth;
  }

  if (MaxY > mLogHeight) {
    MaxY = mLogHeight;
  }

  for (UINTN Ly = DestY; Ly < MaxY; Ly++) {
    CONST UINT32  *SrcRow = mShadowFrameBuffer + Ly * mLogWidth;
    for (UINTN Lx = DestX; Lx < MaxX; Lx++) {
      UINTN  HwX = Ly;
      UINTN  HwY = (mHwHeight - 1U) - Lx;
      mHwFrameBuffer[HwY * mHwWidth + HwX] = SrcRow[Lx];
    }
  }

  // Flush the affected contiguous hardware scanline span [HwYMin .. HwYMax]
  UINTN  HwYMin = (mHwHeight - 1U) - (MaxX - 1U);
  UINTN  HwYMax = (mHwHeight - 1U) - DestX;
  WriteBackDataCacheRange (
    (VOID *)(mHwFrameBuffer + HwYMin * mHwWidth),
    (HwYMax - HwYMin + 1U) * mHwWidth * sizeof (UINT32)
    );
}

STATIC
EFI_STATUS
EFIAPI
FrameBufferQueryMode (
  IN  EFI_GRAPHICS_OUTPUT_PROTOCOL          *This,
  IN  UINT32                                 ModeNumber,
  OUT UINTN                                 *SizeOfInfo,
  OUT EFI_GRAPHICS_OUTPUT_MODE_INFORMATION **Info)
{
  EFI_STATUS Status;

  if (ModeNumber >= This->Mode->MaxMode) {
    return EFI_INVALID_PARAMETER;
  }

  Status = gBS->AllocatePool (EfiBootServicesData, sizeof (EFI_GRAPHICS_OUTPUT_MODE_INFORMATION), (VOID **)Info);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  *SizeOfInfo                   = sizeof (EFI_GRAPHICS_OUTPUT_MODE_INFORMATION);
  (*Info)->Version              = This->Mode->Info->Version;
  (*Info)->HorizontalResolution = This->Mode->Info->HorizontalResolution;
  (*Info)->VerticalResolution   = This->Mode->Info->VerticalResolution;
  (*Info)->PixelFormat          = This->Mode->Info->PixelFormat;
  (*Info)->PixelsPerScanLine    = This->Mode->Info->PixelsPerScanLine;

  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
EFIAPI
FrameBufferSetMode (
  IN EFI_GRAPHICS_OUTPUT_PROTOCOL *This,
  IN UINT32                        ModeNumber)
{
  if (ModeNumber >= This->Mode->MaxMode) {
    return EFI_UNSUPPORTED;
  }

  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
EFIAPI
FrameBufferGopBlt (
  IN EFI_GRAPHICS_OUTPUT_PROTOCOL      *This,
  IN EFI_GRAPHICS_OUTPUT_BLT_PIXEL     *BltBuffer,
  IN EFI_GRAPHICS_OUTPUT_BLT_OPERATION  BltOperation OPTIONAL,
  IN UINTN                              SourceX,
  IN UINTN                              SourceY,
  IN UINTN                              DestinationX,
  IN UINTN                              DestinationY,
  IN UINTN                              Width,
  IN UINTN                              Height,
  IN UINTN                              Delta OPTIONAL)
{
  EFI_STATUS Status;
  EFI_TPL    Tpl;

  Tpl = gBS->RaiseTPL (TPL_NOTIFY);

  Status = FrameBufferBlt (
             FrameBufferConfiguration,
             BltBuffer,
             BltOperation,
             SourceX,
             SourceY,
             DestinationX,
             DestinationY,
             Width,
             Height,
             Delta
             );

  if (!EFI_ERROR (Status) && (BltOperation != EfiBltVideoToBltBuffer)) {
    FlushRotatedRect (DestinationX, DestinationY, Width, Height);
  }

  gBS->RestoreTPL (Tpl);
  return Status;
}

STATIC EFI_GRAPHICS_OUTPUT_PROTOCOL mFrameBuffer = {
  FrameBufferQueryMode,
  FrameBufferSetMode,
  FrameBufferGopBlt,
  NULL
};

EFI_STATUS
EFIAPI
RegisterFrameBuffer (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE *SystemTable)
{
  EFI_STATUS                    Status;
  EFI_MEMORY_REGION_DESCRIPTOR  FrameBufferRegion;
  UINT32                        ColorDepth;
  UINTN                         ShadowBytes;
  UINTN                         FrameBufferConfigurationSize = 0;

  ZeroMem (&FrameBufferRegion, sizeof (FrameBufferRegion));
  LocateMemoryRegionByName ("Display Reserved", &FrameBufferRegion);
  LocateMemoryRegionByName ("Display_Reserved", &FrameBufferRegion);
  if (!FrameBufferRegion.Address) {
    DEBUG ((EFI_D_ERROR, "BlancSimpleFbDxe: Failed to locate Display_Reserved!\n"));
    return EFI_NOT_FOUND;
  }

  mHwWidth   = FixedPcdGet32 (PcdFrameBufferWidth);
  mHwHeight  = FixedPcdGet32 (PcdFrameBufferHeight);
  ColorDepth = FixedPcdGet32 (PcdFrameBufferColorDepth);
  if ((ColorDepth != 32) || (mHwWidth < 640) || (mHwHeight < 475)) {
    return EFI_UNSUPPORTED;
  }

  // Upright logical dimensions (rotated 270 deg CCW from hardware panel)
  mLogWidth       = mHwHeight;
  mLogHeight      = mHwWidth;
  mHwFrameBuffer  = (UINT32 *)(UINTN)FrameBufferRegion.Address;
  ShadowBytes     = (UINTN)mLogWidth * mLogHeight * sizeof (UINT32);

  mShadowFrameBuffer = AllocatePages (EFI_SIZE_TO_PAGES (ShadowBytes));
  if (mShadowFrameBuffer == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  ZeroMem (mShadowFrameBuffer, ShadowBytes);
  ZeroMem (mHwFrameBuffer, ShadowBytes);
  WriteBackDataCacheRange (mHwFrameBuffer, ShadowBytes);

  Status = gBS->AllocatePool (EfiBootServicesData, sizeof (EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE), (VOID **)&mFrameBuffer.Mode);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  ZeroMem (mFrameBuffer.Mode, sizeof (EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE));

  Status = gBS->AllocatePool (EfiBootServicesData, sizeof (EFI_GRAPHICS_OUTPUT_MODE_INFORMATION), (VOID **)&mFrameBuffer.Mode->Info);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  ZeroMem (mFrameBuffer.Mode->Info, sizeof (EFI_GRAPHICS_OUTPUT_MODE_INFORMATION));

  mFrameBuffer.Mode->SizeOfInfo                 = sizeof (EFI_GRAPHICS_OUTPUT_MODE_INFORMATION);
  mFrameBuffer.Mode->MaxMode                    = 1;
  mFrameBuffer.Mode->Mode                       = 0;
  mFrameBuffer.Mode->FrameBufferBase            = (EFI_PHYSICAL_ADDRESS)(UINTN)mShadowFrameBuffer;
  mFrameBuffer.Mode->FrameBufferSize            = ShadowBytes;
  mFrameBuffer.Mode->Info->Version              = 0;
  mFrameBuffer.Mode->Info->HorizontalResolution = mLogWidth;
  mFrameBuffer.Mode->Info->VerticalResolution   = mLogHeight;
  mFrameBuffer.Mode->Info->PixelsPerScanLine    = mLogWidth;
  mFrameBuffer.Mode->Info->PixelFormat          = PixelBlueGreenRedReserved8BitPerColor;

  FrameBufferBltConfigure (mShadowFrameBuffer, mFrameBuffer.Mode->Info, NULL, &FrameBufferConfigurationSize);
  FrameBufferConfiguration = AllocatePool (FrameBufferConfigurationSize);
  if (FrameBufferConfiguration == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  Status = FrameBufferBltConfigure (mShadowFrameBuffer, mFrameBuffer.Mode->Info, FrameBufferConfiguration, &FrameBufferConfigurationSize);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = gBS->InstallMultipleProtocolInterfaces (
                  &ImageHandle,
                  &gEfiDevicePathProtocolGuid,
                  &DisplayDevicePath,
                  &gEfiGraphicsOutputProtocolGuid,
                  &mFrameBuffer,
                  NULL
                  );
  if (EFI_ERROR (Status)) {
    ASSERT_EFI_ERROR (Status);
  }

  return EFI_SUCCESS;
}
