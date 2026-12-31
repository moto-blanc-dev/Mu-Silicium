/** @file
This GraphicsConsoleHelper is only intended to be used by BDS to configure
the console mode / graphic mode (2x glyph-scaled native mode for Motorola Razr Fold / blanc).

Copyright (C) Microsoft Corporation. All rights reserved.
SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <Uefi.h>
#include <Protocol/GraphicsOutput.h>
#include <Protocol/SimpleTextOut.h>
#include <Library/UefiLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PcdLib.h>
#include <Library/DebugLib.h>
#include <Library/GraphicsConsoleHelperLib.h>

#define CONSOLE_FONT_SCALE   2
#define SCALED_GLYPH_WIDTH   (EFI_GLYPH_WIDTH * CONSOLE_FONT_SCALE)
#define SCALED_GLYPH_HEIGHT  (EFI_GLYPH_HEIGHT * CONSOLE_FONT_SCALE)

//
// Platform defined native resolution.
//
static UINT32  mNativeHorizontalResolution;
static UINT32  mNativeVerticalResolution;
static UINT32  mNativeTextModeColumn;
static UINT32  mNativeTextModeRow;

//
// Mode for PXE booting and other places that VGA is necessary.
//
static UINT32  mVgaTextModeColumn;
static UINT32  mVgaTextModeRow;
static UINT32  mVgaHorizontalResolution;
static UINT32  mVgaVerticalResolution;

static BOOLEAN  mModeTableInitialized = FALSE;

static VOID
InitializeModeTable (
  IN EFI_GRAPHICS_OUTPUT_PROTOCOL  *Gop
  )
{
  EFI_STATUS                            Status = EFI_SUCCESS;
  EFI_GRAPHICS_OUTPUT_MODE_INFORMATION  *Info  = NULL;
  UINT32                                Indx;
  UINT32                                MaxHRes = 800;
  UINTN                                 Size    = 0;

  if (Gop == NULL) {
    return;
  }

  if (!mModeTableInitialized) {
    mVgaTextModeColumn       = 80;
    mVgaTextModeRow          = 25;
    mVgaHorizontalResolution = 800;
    mVgaVerticalResolution   = 600;

    mNativeTextModeColumn       = 80;
    mNativeTextModeRow          = 25;
    mNativeHorizontalResolution = 800;
    mNativeVerticalResolution   = 600;

    for (Indx = 0; Indx < Gop->Mode->MaxMode; Indx++) {
      Status = Gop->QueryMode (Gop, Indx, &Size, &Info);
      if (!EFI_ERROR (Status)) {
        if (MaxHRes < Info->HorizontalResolution) {
          mNativeHorizontalResolution = Info->HorizontalResolution;
          mNativeVerticalResolution   = Info->VerticalResolution;
          MaxHRes                     = Info->HorizontalResolution;
        }

        DEBUG ((DEBUG_INFO, "Mode Info for Mode %d\n", Indx));
        DEBUG ((DEBUG_INFO, "HRes: %d VRes: %d PPScanLine: %d \n", Info->HorizontalResolution, Info->VerticalResolution, Info->PixelsPerScanLine));
        FreePool (Info);

        mModeTableInitialized = TRUE;
      }
    }

    mNativeTextModeColumn = mNativeHorizontalResolution / SCALED_GLYPH_WIDTH;
    mNativeTextModeRow    = mNativeVerticalResolution / SCALED_GLYPH_HEIGHT;
  }
}

EFI_STATUS
EFIAPI
SetGraphicsConsoleMode (
  GRAPHICS_CONSOLE_MODE  Mode
  )
{
  EFI_GRAPHICS_OUTPUT_PROTOCOL          *GraphicsOutput;
  EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL       *SimpleTextOut;
  UINTN                                 SizeOfInfo;
  EFI_GRAPHICS_OUTPUT_MODE_INFORMATION  *Info;
  UINT32                                MaxGopMode;
  UINT32                                MaxTextMode;
  UINT32                                ModeNumber;
  UINT32                                NewHorizontalResolution;
  UINT32                                NewVerticalResolution;
  UINT32                                NewColumns;
  UINT32                                NewRows;
  UINTN                                 HandleCount;
  EFI_HANDLE                            *HandleBuffer;
  EFI_STATUS                            Status;
  UINTN                                 Index;
  UINTN                                 CurrentColumn;
  UINTN                                 CurrentRow;

  Status = gBS->HandleProtocol (
                  gST->ConsoleOutHandle,
                  &gEfiGraphicsOutputProtocolGuid,
                  (VOID **)&GraphicsOutput
                  );
  if (EFI_ERROR (Status)) {
    GraphicsOutput = NULL;
    Status         = gBS->LocateProtocol (&gEfiGraphicsOutputProtocolGuid, NULL, (VOID **)&GraphicsOutput);
  }

  if (EFI_ERROR (Status) || (GraphicsOutput == NULL)) {
    return EFI_UNSUPPORTED;
  }

  Status = gBS->HandleProtocol (
                  gST->ConsoleOutHandle,
                  &gEfiSimpleTextOutProtocolGuid,
                  (VOID **)&SimpleTextOut
                  );
  if (EFI_ERROR (Status)) {
    return EFI_UNSUPPORTED;
  }

  InitializeModeTable (GraphicsOutput);
  MaxGopMode  = 0;
  MaxTextMode = 0;

  if (Mode == GCM_LOW_RES) {
    NewHorizontalResolution = mVgaHorizontalResolution;
    NewVerticalResolution   = mVgaVerticalResolution;
    NewColumns              = mVgaTextModeColumn;
    NewRows                 = mVgaTextModeRow;
  } else if (Mode == GCM_NATIVE_RES) {
    NewHorizontalResolution = mNativeHorizontalResolution;
    NewVerticalResolution   = mNativeVerticalResolution;
    NewColumns              = mNativeTextModeColumn;
    NewRows                 = mNativeTextModeRow;
  } else {
    DEBUG ((DEBUG_ERROR, "%a - Unsupported Graphics Console Request Mode 0x%X\n", __FUNCTION__, Mode));
    Status = EFI_UNSUPPORTED;
    goto Exit;
  }

  MaxGopMode  = GraphicsOutput->Mode->MaxMode;
  MaxTextMode = SimpleTextOut->Mode->MaxMode;

  for (ModeNumber = 0; ModeNumber < MaxGopMode; ModeNumber++) {
    Status = GraphicsOutput->QueryMode (
                               GraphicsOutput,
                               ModeNumber,
                               &SizeOfInfo,
                               &Info
                               );
    if (!EFI_ERROR (Status)) {
      if ((Info->HorizontalResolution == NewHorizontalResolution) &&
          (Info->VerticalResolution == NewVerticalResolution))
      {
        if ((GraphicsOutput->Mode->Info->HorizontalResolution == NewHorizontalResolution) &&
            (GraphicsOutput->Mode->Info->VerticalResolution == NewVerticalResolution))
        {
          Status = SimpleTextOut->QueryMode (SimpleTextOut, SimpleTextOut->Mode->Mode, &CurrentColumn, &CurrentRow);
          ASSERT_EFI_ERROR (Status);
          if ((CurrentColumn == NewColumns) && (CurrentRow == NewRows)) {
            FreePool (Info);
            Status = EFI_SUCCESS;
            goto Exit;
          } else {
            for (Index = 0; Index < MaxTextMode; Index++) {
              Status = SimpleTextOut->QueryMode (SimpleTextOut, Index, &CurrentColumn, &CurrentRow);
              if (!EFI_ERROR (Status)) {
                if ((CurrentColumn == NewColumns) && (CurrentRow == NewRows)) {
                  Status = SimpleTextOut->SetMode (SimpleTextOut, Index);
                  ASSERT_EFI_ERROR (Status);
                  Status = PcdSet32S (PcdConOutColumn, NewColumns);
                  ASSERT_EFI_ERROR (Status);
                  Status = PcdSet32S (PcdConOutRow, NewRows);
                  ASSERT_EFI_ERROR (Status);

                  FreePool (Info);
                  goto Exit;
                }
              }
            }

            if (Index == MaxTextMode) {
              FreePool (Info);
              Status = EFI_UNSUPPORTED;
              goto Exit;
            }
          }
        } else {
          Status = GraphicsOutput->SetMode (GraphicsOutput, ModeNumber);
          if (!EFI_ERROR (Status)) {
            FreePool (Info);
            break;
          }
        }
      }

      FreePool (Info);
    }
  }

  if (ModeNumber == MaxGopMode) {
    Status = EFI_UNSUPPORTED;
    goto Exit;
  }

  Status = PcdSet32S (PcdVideoHorizontalResolution, NewHorizontalResolution);
  ASSERT_EFI_ERROR (Status);
  Status = PcdSet32S (PcdVideoVerticalResolution, NewVerticalResolution);
  ASSERT_EFI_ERROR (Status);
  Status = PcdSet32S (PcdConOutColumn, NewColumns);
  ASSERT_EFI_ERROR (Status);
  Status = PcdSet32S (PcdConOutRow, NewRows);
  ASSERT_EFI_ERROR (Status);

  Status = gBS->LocateHandleBuffer (
                  ByProtocol,
                  &gEfiSimpleTextOutProtocolGuid,
                  NULL,
                  &HandleCount,
                  &HandleBuffer
                  );
  if (!EFI_ERROR (Status)) {
    for (Index = 0; Index < HandleCount; Index++) {
      gBS->DisconnectController (HandleBuffer[Index], NULL, NULL);
    }

    for (Index = 0; Index < HandleCount; Index++) {
      gBS->ConnectController (HandleBuffer[Index], NULL, NULL, TRUE);
    }

    if (HandleBuffer != NULL) {
      FreePool (HandleBuffer);
    }
  }

  Status = EFI_SUCCESS;

Exit:
  return Status;
}
