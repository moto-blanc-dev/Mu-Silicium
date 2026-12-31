#include <Library/BaseMemoryLib.h>
#include <Library/CacheMaintenanceLib.h>
#include <Library/MemoryMapHelperLib.h>
#include <Library/SerialPortLib.h>
#include <Library/TimerLib.h>

#include "FrameBuffer.h"
#include "Font.h"

/*
 * Motorola Razr Fold (blanc) inner 8.09" panel hardware framebuffer at 0xFC800000
 * is 2484 (HW_W) x 2232 (HW_H), mounted rotated 270 deg CCW relative to upright
 * inner-screen orientation (USB-C at bottom, punch-hole camera at top-right).
 *
 * Upright logical screen: LOG_W = HW_H (2232), LOG_H = HW_W (2484).
 * Mapping: hw_x = ly, hw_y = (HW_H - 1) - lx.
 */
#define LOG_WIDTH   FB_HEIGHT
#define LOG_HEIGHT  FB_WIDTH

STATIC
VOID
DrawGlyphRotated (
  IN EFI_PHYSICAL_ADDRESS  FbBase,
  IN UINT32                BaseLx,
  IN UINT32                BaseLy,
  IN UINT64                Glyph,
  IN UINT32                FontScale)
{
  UINT32  *HwFb       = (UINT32 *)(UINTN)FbBase;
  UINT32   HwW        = FB_WIDTH;
  UINT32   HwH        = FB_HEIGHT;
  UINT32   TopGlyph   = (UINT32)(Glyph >> 32);
  UINT32   BotGlyph   = (UINT32)Glyph;
  UINT32   RowData    = TopGlyph;

  for (UINT32 Row = 0; Row < 12; Row++) {
    if (Row == 6) {
      RowData = BotGlyph;
    }

    for (UINT32 Col = 0; Col < FONT_WIDTH; Col++) {
      UINT32 Color = ((RowData >> Col) & 1U) ? 0xFFFFFFFFU : 0x00000000U;

      for (UINT32 Sy = 0; Sy < FontScale; Sy++) {
        UINT32 Ly = BaseLy + Row * FontScale + Sy;
        if (Ly >= LOG_HEIGHT) {
          continue;
        }

        for (UINT32 Sx = 0; Sx < FontScale; Sx++) {
          UINT32 Lx = BaseLx + Col * FontScale + Sx;
          if (Lx >= LOG_WIDTH) {
            continue;
          }

          UINT32 HwX = Ly;
          UINT32 HwY = (HwH - 1U) - Lx;
          HwFb[(UINTN)HwY * HwW + HwX] = Color;
        }
      }
    }

    RowData >>= FONT_WIDTH;
  }
}

STATIC
VOID
AdvanceNewLine (
  IN EFI_PHYSICAL_ADDRESS       FbBase,
  IN UINT64                     FbLength,
  IN EFI_FRAME_BUFFER_POSITION *CurrentPosition,
  IN EFI_FRAME_BUFFER_POSITION  MaxPosition)
{
  MicroSecondDelay (FB_DELAY_US);

  CurrentPosition->XPos  = 0;
  CurrentPosition->YPos += 1;

  if (CurrentPosition->YPos >= MaxPosition.YPos) {
    ZeroMem ((VOID *)(UINTN)FbBase, (UINTN)FB_WIDTH * FB_HEIGHT * FB_BPP);
    CurrentPosition->XPos = 0;
    CurrentPosition->YPos = 0;
  }
}

STATIC
UINT8
GetFontScale (VOID)
{
  // Scale 3 on upright 2232x2484 gives ~82 cols x 46 rows (large, readable, fits full DXE/fault log)
  return 3;
}

STATIC
VOID
GetFbPositions (
  IN  EFI_PHYSICAL_ADDRESS        FbBase,
  IN  UINT64                      FbLength,
  IN  UINT8                       FontScale,
  OUT EFI_FRAME_BUFFER_POSITION **CurrentPosition,
  OUT EFI_FRAME_BUFFER_POSITION  *MaxPosition)
{
  EFI_FRAME_BUFFER_POSITION LocalMaxPosition;

  *CurrentPosition = (EFI_FRAME_BUFFER_POSITION *)(UINTN)(FbBase + FbLength - sizeof (EFI_FRAME_BUFFER_POSITION));

  LocalMaxPosition.XPos = LOG_WIDTH  / ((FONT_WIDTH  + 1) * FontScale);
  LocalMaxPosition.YPos = LOG_HEIGHT / ((FONT_HEIGHT - 4) * FontScale);

  *MaxPosition = LocalMaxPosition;
}

STATIC
VOID
WriteFrameBuffer (
  IN EFI_PHYSICAL_ADDRESS FbBase,
  IN UINT64               FbLength,
  IN UINT8                Character)
{
  EFI_FRAME_BUFFER_POSITION *CurrentPosition;
  EFI_FRAME_BUFFER_POSITION  MaxPosition;
  STATIC CONST UINT64        GlyphFont[] = GLYPH_FONT;
  UINT8                      GlyphFontScale = GetFontScale ();

  GetFbPositions (FbBase, FbLength, GlyphFontScale, &CurrentPosition, &MaxPosition);

  if (Character >= 127) {
    return;
  }

  if (Character < 32) {
    if (Character == '\n') {
      AdvanceNewLine (FbBase, FbLength, CurrentPosition, MaxPosition);
    } else if (Character == '\r') {
      CurrentPosition->XPos = 0;
    }

    return;
  }

  if (CurrentPosition->XPos == 0 && Character == ' ') {
    return;
  }

  UINT64 Glyph       = GlyphFont[Character - 32];
  UINT32 GlyphWidth  = (FONT_WIDTH  + 1) * GlyphFontScale;
  UINT32 GlyphHeight = (FONT_HEIGHT - 4) * GlyphFontScale;

  DrawGlyphRotated (
    FbBase,
    CurrentPosition->XPos * GlyphWidth,
    CurrentPosition->YPos * GlyphHeight,
    Glyph,
    GlyphFontScale
    );

  CurrentPosition->XPos++;
  if (CurrentPosition->XPos >= MaxPosition.XPos) {
    AdvanceNewLine (FbBase, FbLength, CurrentPosition, MaxPosition);
  }
}

STATIC
EFI_STATUS
GetFrameBufferMemory (
  OUT EFI_PHYSICAL_ADDRESS *Base,
  OUT UINT64               *Length)
{
  EFI_MEMORY_REGION_DESCRIPTOR FbRegion;

  ZeroMem (&FbRegion, sizeof (FbRegion));
  LocateMemoryRegionByName ("Display Reserved", &FbRegion);
  LocateMemoryRegionByName ("Display_Reserved", &FbRegion);
  if (!FbRegion.Address && !FbRegion.Length) {
    return EFI_NOT_FOUND;
  }

  *Base   = FbRegion.Address;
  *Length = FbRegion.Length;
  return EFI_SUCCESS;
}

UINTN
EFIAPI
SerialPortWrite (
  IN UINT8 *Buffer,
  IN UINTN  NumberOfBytes)
{
  EFI_STATUS           Status;
  EFI_PHYSICAL_ADDRESS FbBase;
  UINT64               FbLength;

  Status = GetFrameBufferMemory (&FbBase, &FbLength);
  if (EFI_ERROR (Status)) {
    return 0;
  }

  BOOLEAN InterruptState = ArmGetInterruptState ();
  if (InterruptState) {
    ArmDisableInterrupts ();
  }

  for (UINTN i = 0; i < NumberOfBytes; i++) {
    WriteFrameBuffer (FbBase, FbLength, *Buffer++);
  }

  if (InterruptState) {
    ArmEnableInterrupts ();
  }

  WriteBackInvalidateDataCacheRange ((VOID *)(UINTN)FbBase, (UINTN)FB_WIDTH * FB_HEIGHT * FB_BPP);

  return NumberOfBytes;
}

UINTN
EFIAPI
SerialPortRead (
  OUT UINT8 *Buffer,
  IN  UINTN  NumberOfBytes)
{
  return 0;
}

BOOLEAN
EFIAPI
SerialPortPoll (VOID)
{
  return FALSE;
}

EFI_STATUS
EFIAPI
SerialPortSetControl (IN UINT32 Control)
{
  return EFI_UNSUPPORTED;
}

EFI_STATUS
EFIAPI
SerialPortGetControl (OUT UINT32 *Control)
{
  return EFI_UNSUPPORTED;
}

EFI_STATUS
EFIAPI
SerialPortSetAttributes (
  IN OUT UINT64             *BaudRate,
  IN OUT UINT32             *ReceiveFifoDepth,
  IN OUT UINT32             *Timeout,
  IN OUT EFI_PARITY_TYPE    *Parity,
  IN OUT UINT8              *DataBits,
  IN OUT EFI_STOP_BITS_TYPE *StopBits)
{
  return EFI_UNSUPPORTED;
}

EFI_STATUS
EFIAPI
SerialPortInitialize (VOID)
{
  return EFI_SUCCESS;
}
