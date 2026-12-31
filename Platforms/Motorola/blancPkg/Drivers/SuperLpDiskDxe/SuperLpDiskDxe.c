/** @file
  Android Super Logical Partition & Nested GPT Virtual Disk Driver for Motorola
  Razr Fold (blanc / SM8845).

  Motorola locks the physical UFS GPT, preventing creation of a new top-level
  ESP partition on LUN4. Placing the EFI System Partition inside an Android
  dynamic logical partition within `super` bypasses the GPT lock cleanly.

  This driver binds gEfiDiskIoProtocolGuid (priority 0x08, below FatDxe 0x0A)
  on logical GPT partitions, detects Android liblp metadata (`LpMetadataGeometry`
  + `LpMetadataHeader` across all A/B slots), and exposes each dynamic logical
  partition as a first-class UEFI BlockIo child handle:
    - Raw FAT12/16/32 logical partitions (e.g. `efi` / `esp`) automatically get
      their exact BPB sector size (512B or 4KB), LogicalPartition = TRUE, and a
      deterministic GPT HARDDRIVE_DEVICE_PATH so DiskIoDxe + FatDxe + MsBootPolicy
      + systemd-boot/GRUB auto-discover and boot \EFI\BOOT\BOOTAA64.EFI.
    - Logical partitions (or `super` itself) containing a nested GPT are exposed
      with LogicalPartition = FALSE so PartitionDxe parses the nested GPT.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>

#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/DevicePathLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>

#include <Protocol/BlockIo.h>
#include <Protocol/DevicePath.h>
#include <Protocol/DiskIo.h>

#include "LpMetadata.h"

#define SUPER_LP_CHILD_SIGNATURE   SIGNATURE_32 ('S', 'L', 'P', 'C')
#define SUPER_LP_PARENT_SIGNATURE  SIGNATURE_32 ('S', 'L', 'P', 'P')

// {8E47C2A1-5F93-4D68-A214-6B9F1E72C3D5}
STATIC CONST EFI_GUID  mSuperLpVendorGuid = {
  0x8E47C2A1, 0x5F93, 0x4D68, { 0xA2, 0x14, 0x6B, 0x9F, 0x1E, 0x72, 0xC3, 0xD5 }
};

typedef struct {
  UINT32                 Signature;
  EFI_HANDLE             ParentHandle;
  EFI_BLOCK_IO_PROTOCOL  *ParentBlockIo;
  EFI_DISK_IO_PROTOCOL   *ParentDiskIo;
  LP_PARSED_TABLE        Table;
  BOOLEAN                IsNestedGptFallback;
  UINT32                 FallbackBlockSize;
  UINT32                 ChildRefCount;
} SUPER_LP_PARENT_CTX;

typedef struct {
  UINT32                    Signature;
  SUPER_LP_PARENT_CTX       *Parent;
  UINT32                    PartIndex;
  BOOLEAN                   IsWholeFallback;
  EFI_HANDLE                ChildHandle;
  EFI_BLOCK_IO_MEDIA        Media;
  EFI_BLOCK_IO_PROTOCOL     BlockIo;
  EFI_DEVICE_PATH_PROTOCOL  *ChildDevicePath;
} SUPER_LP_CHILD_DEV;

#define SUPER_LP_CHILD_FROM_BLKIO(a) \
  CR ((a), SUPER_LP_CHILD_DEV, BlockIo, SUPER_LP_CHILD_SIGNATURE)

STATIC
BOOLEAN
DiskIoReadCallback (
  void    *Context,
  UINT64  ByteOffset,
  UINTN   ByteSize,
  void    *Buffer
  )
{
  SUPER_LP_PARENT_CTX  *Parent = (SUPER_LP_PARENT_CTX *)Context;
  EFI_STATUS           Status;

  Status = Parent->ParentDiskIo->ReadDisk (
                                   Parent->ParentDiskIo,
                                   Parent->ParentBlockIo->Media->MediaId,
                                   ByteOffset,
                                   ByteSize,
                                   Buffer
                                   );
  return !EFI_ERROR (Status);
}

STATIC
BOOLEAN
DiskIoWriteCallback (
  void        *Context,
  UINT64      ByteOffset,
  UINTN       ByteSize,
  const void  *Buffer
  )
{
  SUPER_LP_PARENT_CTX  *Parent = (SUPER_LP_PARENT_CTX *)Context;
  EFI_STATUS           Status;

  Status = Parent->ParentDiskIo->WriteDisk (
                                   Parent->ParentDiskIo,
                                   Parent->ParentBlockIo->Media->MediaId,
                                   ByteOffset,
                                   ByteSize,
                                   (VOID *)Buffer
                                   );
  return !EFI_ERROR (Status);
}

STATIC
EFI_STATUS
EFIAPI
SuperLpReset (
  IN EFI_BLOCK_IO_PROTOCOL  *This,
  IN BOOLEAN                ExtendedVerification
  )
{
  SUPER_LP_CHILD_DEV  *Child = SUPER_LP_CHILD_FROM_BLKIO (This);

  return Child->Parent->ParentBlockIo->Reset (
                                         Child->Parent->ParentBlockIo,
                                         ExtendedVerification
                                         );
}

STATIC
EFI_STATUS
EFIAPI
SuperLpReadBlocks (
  IN  EFI_BLOCK_IO_PROTOCOL  *This,
  IN  UINT32                 MediaId,
  IN  EFI_LBA                Lba,
  IN  UINTN                  BufferSize,
  OUT VOID                   *Buffer
  )
{
  SUPER_LP_CHILD_DEV  *Child = SUPER_LP_CHILD_FROM_BLKIO (This);
  UINT64              ByteOffset;

  if (Buffer == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (MediaId != Child->Media.MediaId) {
    return EFI_MEDIA_CHANGED;
  }

  if (BufferSize == 0) {
    return EFI_SUCCESS;
  }

  if ((BufferSize % Child->Media.BlockSize) != 0) {
    return EFI_BAD_BUFFER_SIZE;
  }

  if (Lba > Child->Media.LastBlock) {
    return EFI_INVALID_PARAMETER;
  }

  if (Lba + (BufferSize / Child->Media.BlockSize) - 1 > Child->Media.LastBlock) {
    return EFI_INVALID_PARAMETER;
  }

  ByteOffset = Lba * (UINT64)Child->Media.BlockSize;

  if (Child->IsWholeFallback) {
    return Child->Parent->ParentDiskIo->ReadDisk (
                                          Child->Parent->ParentDiskIo,
                                          Child->Parent->ParentBlockIo->Media->MediaId,
                                          ByteOffset,
                                          BufferSize,
                                          Buffer
                                          );
  }

  if (!LpReadPartitionBytes (
         &Child->Parent->Table,
         &Child->Parent->Table.Partitions[Child->PartIndex],
         DiskIoReadCallback,
         Child->Parent,
         ByteOffset,
         BufferSize,
         (UINT8 *)Buffer
         ))
  {
    return EFI_DEVICE_ERROR;
  }

  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
EFIAPI
SuperLpWriteBlocks (
  IN EFI_BLOCK_IO_PROTOCOL  *This,
  IN UINT32                 MediaId,
  IN EFI_LBA                Lba,
  IN UINTN                  BufferSize,
  IN VOID                   *Buffer
  )
{
  SUPER_LP_CHILD_DEV  *Child = SUPER_LP_CHILD_FROM_BLKIO (This);
  UINT64              ByteOffset;

  if (Buffer == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (MediaId != Child->Media.MediaId) {
    return EFI_MEDIA_CHANGED;
  }

  if (Child->Media.ReadOnly) {
    return EFI_WRITE_PROTECTED;
  }

  if (BufferSize == 0) {
    return EFI_SUCCESS;
  }

  if ((BufferSize % Child->Media.BlockSize) != 0) {
    return EFI_BAD_BUFFER_SIZE;
  }

  if (Lba > Child->Media.LastBlock) {
    return EFI_INVALID_PARAMETER;
  }

  if (Lba + (BufferSize / Child->Media.BlockSize) - 1 > Child->Media.LastBlock) {
    return EFI_INVALID_PARAMETER;
  }

  ByteOffset = Lba * (UINT64)Child->Media.BlockSize;

  if (Child->IsWholeFallback) {
    return Child->Parent->ParentDiskIo->WriteDisk (
                                          Child->Parent->ParentDiskIo,
                                          Child->Parent->ParentBlockIo->Media->MediaId,
                                          ByteOffset,
                                          BufferSize,
                                          Buffer
                                          );
  }

  if (!LpWritePartitionBytes (
         &Child->Parent->Table,
         &Child->Parent->Table.Partitions[Child->PartIndex],
         DiskIoWriteCallback,
         Child->Parent,
         ByteOffset,
         BufferSize,
         (CONST UINT8 *)Buffer
         ))
  {
    return EFI_DEVICE_ERROR;
  }

  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
EFIAPI
SuperLpFlushBlocks (
  IN EFI_BLOCK_IO_PROTOCOL  *This
  )
{
  SUPER_LP_CHILD_DEV  *Child = SUPER_LP_CHILD_FROM_BLKIO (This);

  return Child->Parent->ParentBlockIo->FlushBlocks (Child->Parent->ParentBlockIo);
}

STATIC
BOOLEAN
HasSuperLpVendorNode (
  IN EFI_DEVICE_PATH_PROTOCOL  *DevicePath
  )
{
  EFI_DEVICE_PATH_PROTOCOL  *Node;

  for (Node = DevicePath; !IsDevicePathEnd (Node); Node = NextDevicePathNode (Node)) {
    if ((DevicePathType (Node) == HARDWARE_DEVICE_PATH) &&
        (DevicePathSubType (Node) == HW_VENDOR_DP) &&
        (DevicePathNodeLength (Node) >= sizeof (VENDOR_DEVICE_PATH)))
    {
      VENDOR_DEVICE_PATH  *Vendor = (VENDOR_DEVICE_PATH *)Node;
      if (CompareGuid (&Vendor->Guid, &mSuperLpVendorGuid)) {
        return TRUE;
      }
    }
  }

  return FALSE;
}

STATIC
EFI_DEVICE_PATH_PROTOCOL *
BuildChildDevicePath (
  IN EFI_DEVICE_PATH_PROTOCOL  *ParentDp,
  IN UINT32                    PartitionNumber,
  IN UINT64                    StartLba,
  IN UINT64                    SizeLba,
  IN CONST UINT8               *PartitionGuid OPTIONAL
  )
{
  VENDOR_DEVICE_PATH        VendorNode;
  HARDDRIVE_DEVICE_PATH     HdNode;
  EFI_DEVICE_PATH_PROTOCOL  *TempDp;
  EFI_DEVICE_PATH_PROTOCOL  *FinalDp;

  VendorNode.Header.Type    = HARDWARE_DEVICE_PATH;
  VendorNode.Header.SubType = HW_VENDOR_DP;
  SetDevicePathNodeLength (&VendorNode.Header, sizeof (VENDOR_DEVICE_PATH));
  CopyGuid (&VendorNode.Guid, &mSuperLpVendorGuid);

  TempDp = AppendDevicePathNode (ParentDp, &VendorNode.Header);
  if (TempDp == NULL) {
    return NULL;
  }

  if (PartitionGuid == NULL) {
    return TempDp;
  }

  ZeroMem (&HdNode, sizeof (HdNode));
  HdNode.Header.Type     = MEDIA_DEVICE_PATH;
  HdNode.Header.SubType  = MEDIA_HARDDRIVE_DP;
  SetDevicePathNodeLength (&HdNode.Header, sizeof (HARDDRIVE_DEVICE_PATH));
  HdNode.PartitionNumber = PartitionNumber;
  HdNode.PartitionStart  = StartLba;
  HdNode.PartitionSize   = SizeLba;
  HdNode.MBRType         = MBR_TYPE_EFI_PARTITION_TABLE_HEADER;
  HdNode.SignatureType   = SIGNATURE_TYPE_GUID;
  CopyMem (HdNode.Signature, PartitionGuid, 16);

  FinalDp = AppendDevicePathNode (TempDp, &HdNode.Header);
  FreePool (TempDp);
  return FinalDp;
}

STATIC
EFI_STATUS
EFIAPI
SuperLpSupported (
  IN EFI_DRIVER_BINDING_PROTOCOL  *This,
  IN EFI_HANDLE                   ControllerHandle,
  IN EFI_DEVICE_PATH_PROTOCOL     *RemainingDevicePath OPTIONAL
  )
{
  EFI_STATUS                Status;
  EFI_BLOCK_IO_PROTOCOL     *BlockIo;
  EFI_DISK_IO_PROTOCOL      *DiskIo;
  EFI_DEVICE_PATH_PROTOCOL  *DevicePath;

  Status = gBS->OpenProtocol (
                  ControllerHandle,
                  &gEfiDevicePathProtocolGuid,
                  (VOID **)&DevicePath,
                  This->DriverBindingHandle,
                  ControllerHandle,
                  EFI_OPEN_PROTOCOL_GET_PROTOCOL
                  );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  // Prevent recursion on our own virtual child handles
  if (HasSuperLpVendorNode (DevicePath)) {
    return EFI_UNSUPPORTED;
  }

  Status = gBS->OpenProtocol (
                  ControllerHandle,
                  &gEfiBlockIoProtocolGuid,
                  (VOID **)&BlockIo,
                  This->DriverBindingHandle,
                  ControllerHandle,
                  EFI_OPEN_PROTOCOL_GET_PROTOCOL
                  );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  // Only probe logical GPT partitions (e.g. `super` on UFS LUN4)
  if ((BlockIo->Media == NULL) ||
      !BlockIo->Media->MediaPresent ||
      !BlockIo->Media->LogicalPartition)
  {
    return EFI_UNSUPPORTED;
  }

  // Require at least 1 MiB to hold Android LP metadata or a nested GPT
  if ((BlockIo->Media->BlockSize < 512) ||
      (BlockIo->Media->BlockSize > 65536) ||
      ((BlockIo->Media->LastBlock + 1ULL) * (UINT64)BlockIo->Media->BlockSize < SIZE_1MB))
  {
    return EFI_UNSUPPORTED;
  }

  Status = gBS->OpenProtocol (
                  ControllerHandle,
                  &gEfiDiskIoProtocolGuid,
                  (VOID **)&DiskIo,
                  This->DriverBindingHandle,
                  ControllerHandle,
                  EFI_OPEN_PROTOCOL_BY_DRIVER
                  );
  if (Status == EFI_ALREADY_STARTED) {
    return EFI_ALREADY_STARTED;
  }

  if (EFI_ERROR (Status)) {
    return Status;
  }

  gBS->CloseProtocol (
         ControllerHandle,
         &gEfiDiskIoProtocolGuid,
         This->DriverBindingHandle,
         ControllerHandle
         );

  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
InstallChildBlockIo (
  IN EFI_DRIVER_BINDING_PROTOCOL  *This,
  IN SUPER_LP_PARENT_CTX          *Parent,
  IN EFI_DEVICE_PATH_PROTOCOL     *ParentDp,
  IN UINT32                       PartIndex,
  IN BOOLEAN                      IsWholeFallback,
  IN BOOLEAN                      IsLogicalPart,
  IN UINT32                       BlockSize,
  IN UINT64                       TotalBytes,
  IN CONST UINT8                  *PartitionGuid OPTIONAL
  )
{
  SUPER_LP_CHILD_DEV    *Child;
  EFI_DISK_IO_PROTOCOL  *ChildDiskIo;
  EFI_STATUS            Status;
  UINT64                NumBlocks;

  if ((BlockSize == 0) || (TotalBytes < BlockSize)) {
    return EFI_INVALID_PARAMETER;
  }

  NumBlocks = TotalBytes / BlockSize;
  Child     = AllocateZeroPool (sizeof (SUPER_LP_CHILD_DEV));
  if (Child == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  Child->Signature       = SUPER_LP_CHILD_SIGNATURE;
  Child->Parent          = Parent;
  Child->PartIndex       = PartIndex;
  Child->IsWholeFallback = IsWholeFallback;

  CopyMem (&Child->Media, Parent->ParentBlockIo->Media, sizeof (EFI_BLOCK_IO_MEDIA));
  Child->Media.LogicalPartition = IsLogicalPart;
  Child->Media.BlockSize        = BlockSize;
  Child->Media.LastBlock        = NumBlocks - 1;
  Child->Media.IoAlign          = 0;

  Child->BlockIo.Revision    = EFI_BLOCK_IO_PROTOCOL_REVISION;
  Child->BlockIo.Media       = &Child->Media;
  Child->BlockIo.Reset       = SuperLpReset;
  Child->BlockIo.ReadBlocks  = SuperLpReadBlocks;
  Child->BlockIo.WriteBlocks = SuperLpWriteBlocks;
  Child->BlockIo.FlushBlocks = SuperLpFlushBlocks;

  Child->ChildDevicePath = BuildChildDevicePath (
                             ParentDp,
                             PartIndex + 1,
                             0,
                             NumBlocks,
                             PartitionGuid
                             );
  if (Child->ChildDevicePath == NULL) {
    FreePool (Child);
    return EFI_OUT_OF_RESOURCES;
  }

  Status = gBS->InstallMultipleProtocolInterfaces (
                  &Child->ChildHandle,
                  &gEfiDevicePathProtocolGuid,
                  Child->ChildDevicePath,
                  &gEfiBlockIoProtocolGuid,
                  &Child->BlockIo,
                  NULL
                  );
  if (EFI_ERROR (Status)) {
    FreePool (Child->ChildDevicePath);
    FreePool (Child);
    return Status;
  }

  gBS->OpenProtocol (
         Parent->ParentHandle,
         &gEfiDiskIoProtocolGuid,
         (VOID **)&ChildDiskIo,
         This->DriverBindingHandle,
         Child->ChildHandle,
         EFI_OPEN_PROTOCOL_BY_CHILD_CONTROLLER
         );

  Parent->ChildRefCount++;
  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
EFIAPI
SuperLpStart (
  IN EFI_DRIVER_BINDING_PROTOCOL  *This,
  IN EFI_HANDLE                   ControllerHandle,
  IN EFI_DEVICE_PATH_PROTOCOL     *RemainingDevicePath OPTIONAL
  )
{
  EFI_STATUS                Status;
  EFI_BLOCK_IO_PROTOCOL     *BlockIo;
  EFI_DISK_IO_PROTOCOL      *DiskIo;
  EFI_DEVICE_PATH_PROTOCOL  *ParentDp;
  SUPER_LP_PARENT_CTX       *Parent;
  UINT64                    SuperByteSize;
  UINT8                     *ProbeBuf;
  UINT32                    InstalledCount = 0;

  Status = gBS->OpenProtocol (
                  ControllerHandle,
                  &gEfiDiskIoProtocolGuid,
                  (VOID **)&DiskIo,
                  This->DriverBindingHandle,
                  ControllerHandle,
                  EFI_OPEN_PROTOCOL_BY_DRIVER
                  );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = gBS->OpenProtocol (
                  ControllerHandle,
                  &gEfiBlockIoProtocolGuid,
                  (VOID **)&BlockIo,
                  This->DriverBindingHandle,
                  ControllerHandle,
                  EFI_OPEN_PROTOCOL_GET_PROTOCOL
                  );
  if (EFI_ERROR (Status)) {
    goto FailClose;
  }

  Status = gBS->OpenProtocol (
                  ControllerHandle,
                  &gEfiDevicePathProtocolGuid,
                  (VOID **)&ParentDp,
                  This->DriverBindingHandle,
                  ControllerHandle,
                  EFI_OPEN_PROTOCOL_GET_PROTOCOL
                  );
  if (EFI_ERROR (Status)) {
    goto FailClose;
  }

  Parent = AllocateZeroPool (sizeof (SUPER_LP_PARENT_CTX));
  if (Parent == NULL) {
    Status = EFI_OUT_OF_RESOURCES;
    goto FailClose;
  }

  Parent->Signature     = SUPER_LP_PARENT_SIGNATURE;
  Parent->ParentHandle  = ControllerHandle;
  Parent->ParentBlockIo = BlockIo;
  Parent->ParentDiskIo  = DiskIo;
  SuperByteSize         = (BlockIo->Media->LastBlock + 1ULL) * (UINT64)BlockIo->Media->BlockSize;

  ProbeBuf = AllocatePool (SIZE_8KB);
  if (ProbeBuf == NULL) {
    FreePool (Parent);
    Status = EFI_OUT_OF_RESOURCES;
    goto FailClose;
  }

  // 1. Primary path: Android Dynamic Partitions (liblp) metadata inside `super`
  if (LpParseSuperMetadata (DiskIoReadCallback, Parent, SuperByteSize, &Parent->Table)) {
    DEBUG ((
      DEBUG_WARN,
      "SuperLpDiskDxe: found Android LP metadata (%u slots, %u logical partitions)\n",
      Parent->Table.MetadataSlotCount,
      Parent->Table.PartitionCount
      ));

    for (UINT32 i = 0; i < Parent->Table.PartitionCount; i++) {
      LP_PARSED_PARTITION  *Part      = &Parent->Table.Partitions[i];
      UINT64               PartBytes  = Part->TotalSectors * LP_SECTOR_SIZE;
      UINT32               ChildBlkSz = 512U;
      BOOLEAN              IsLogical  = TRUE;
      BOOLEAN              HasFat     = FALSE;
      BOOLEAN              HasGpt     = FALSE;
      CONST UINT8          *GuidPtr   = Part->PartitionGuid;

      if ((PartBytes >= SIZE_8KB) &&
          LpReadPartitionBytes (&Parent->Table, Part, DiskIoReadCallback, Parent, 0, SIZE_8KB, ProbeBuf))
      {
        if (LpProbeNestedGpt (ProbeBuf, &ChildBlkSz)) {
          HasGpt    = TRUE;
          IsLogical = FALSE; // Let PartitionDxe parse nested GPT inside logical partition
          GuidPtr   = NULL;
        } else if (LpProbeFatSectorSize (ProbeBuf, &ChildBlkSz)) {
          HasFat    = TRUE;
          IsLogical = TRUE;  // Let DiskIoDxe + FatDxe mount FAT ESP directly
        } else {
          ChildBlkSz = ((PartBytes % 4096ULL) == 0) ? 4096U : 512U;
          IsLogical  = TRUE;
        }
      }

      Status = InstallChildBlockIo (
                 This,
                 Parent,
                 ParentDp,
                 i,
                 FALSE,
                 IsLogical,
                 ChildBlkSz,
                 PartBytes,
                 GuidPtr
                 );
      if (!EFI_ERROR (Status)) {
        InstalledCount++;
        DEBUG ((
          DEBUG_WARN,
          "SuperLpDiskDxe: [%u] lp='%a' slot=%u size=%llu KiB blksz=%u (%a)\n",
          i,
          Part->Name,
          Part->SourceSlot,
          PartBytes / 1024ULL,
          ChildBlkSz,
          HasFat ? "FAT/ESP" : (HasGpt ? "NestedGPT" : "Raw")
          ));
      }
    }

    FreePool (ProbeBuf);
    if (InstalledCount > 0) {
      return EFI_SUCCESS;
    }

    // Valid LP metadata header exists on super, even if 0 partitions currently defined
    FreePool (Parent);
    Status = EFI_UNSUPPORTED;
    goto FailClose;
  }

  // 2. Fallback path: Nested GPT directly at LBA 0/1 of `super` (no Android LP metadata)
  if (DiskIoReadCallback (Parent, 0, SIZE_8KB, ProbeBuf) &&
      LpProbeNestedGpt (ProbeBuf, &Parent->FallbackBlockSize))
  {
    Parent->IsNestedGptFallback = TRUE;
    Status = InstallChildBlockIo (
               This,
               Parent,
               ParentDp,
               0,
               TRUE,
               FALSE,
               Parent->FallbackBlockSize,
               SuperByteSize,
               NULL
               );
    FreePool (ProbeBuf);
    if (!EFI_ERROR (Status)) {
      DEBUG ((
        DEBUG_WARN,
        "SuperLpDiskDxe: exposed nested GPT fallback disk (blksz=%u, size=%llu MiB)\n",
        Parent->FallbackBlockSize,
        SuperByteSize / SIZE_1MB
        ));
      return EFI_SUCCESS;
    }

    FreePool (Parent);
    goto FailClose;
  }

  FreePool (ProbeBuf);
  FreePool (Parent);
  Status = EFI_UNSUPPORTED;

FailClose:
  gBS->CloseProtocol (
         ControllerHandle,
         &gEfiDiskIoProtocolGuid,
         This->DriverBindingHandle,
         ControllerHandle
         );
  return Status;
}

STATIC
EFI_STATUS
EFIAPI
SuperLpStop (
  IN EFI_DRIVER_BINDING_PROTOCOL  *This,
  IN EFI_HANDLE                   ControllerHandle,
  IN UINTN                        NumberOfChildren,
  IN EFI_HANDLE                   *ChildHandleBuffer OPTIONAL
  )
{
  SUPER_LP_PARENT_CTX    *Parent = NULL;
  EFI_BLOCK_IO_PROTOCOL  *BlockIo;
  SUPER_LP_CHILD_DEV     *Child;
  EFI_STATUS             Status;

  if (NumberOfChildren == 0) {
    gBS->CloseProtocol (
           ControllerHandle,
           &gEfiDiskIoProtocolGuid,
           This->DriverBindingHandle,
           ControllerHandle
           );
    return EFI_SUCCESS;
  }

  for (UINTN i = 0; i < NumberOfChildren; i++) {
    Status = gBS->OpenProtocol (
                    ChildHandleBuffer[i],
                    &gEfiBlockIoProtocolGuid,
                    (VOID **)&BlockIo,
                    This->DriverBindingHandle,
                    ControllerHandle,
                    EFI_OPEN_PROTOCOL_GET_PROTOCOL
                    );
    if (EFI_ERROR (Status)) {
      continue;
    }

    Child = SUPER_LP_CHILD_FROM_BLKIO (BlockIo);
    if (Parent == NULL) {
      Parent = Child->Parent;
    }

    gBS->CloseProtocol (
           ControllerHandle,
           &gEfiDiskIoProtocolGuid,
           This->DriverBindingHandle,
           ChildHandleBuffer[i]
           );

    gBS->UninstallMultipleProtocolInterfaces (
           ChildHandleBuffer[i],
           &gEfiDevicePathProtocolGuid,
           Child->ChildDevicePath,
           &gEfiBlockIoProtocolGuid,
           &Child->BlockIo,
           NULL
           );

    FreePool (Child->ChildDevicePath);
    FreePool (Child);
    if ((Parent != NULL) && (Parent->ChildRefCount > 0)) {
      Parent->ChildRefCount--;
    }
  }

  if ((Parent != NULL) && (Parent->ChildRefCount == 0)) {
    FreePool (Parent);
  }

  return EFI_SUCCESS;
}

STATIC EFI_DRIVER_BINDING_PROTOCOL  mSuperLpDriverBinding = {
  SuperLpSupported,
  SuperLpStart,
  SuperLpStop,
  0x08, // Lower priority than FatDxe (0x0A) so normal FAT partitions bind directly first
  NULL,
  NULL
};

EFI_STATUS
EFIAPI
SuperLpDiskDxeEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  return EfiLibInstallDriverBinding (ImageHandle, SystemTable, &mSuperLpDriverBinding, ImageHandle);
}
