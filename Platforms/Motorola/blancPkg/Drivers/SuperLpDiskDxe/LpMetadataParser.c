/** @file
  Pure C Android Dynamic Partitions (liblp) metadata parser, SHA-256 verifier,
  and multi-extent byte-level I/O translator for SuperLpDiskDxe.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "LpMetadata.h"

#ifdef SUPER_LP_HOST_TEST
#include <stdlib.h>
#include <string.h>
#define LP_COPY_MEM(Dst, Src, Len)   memcpy ((Dst), (Src), (Len))
#define LP_ZERO_MEM(Dst, Len)        memset ((Dst), 0, (Len))
#define LP_CMP_MEM(A, B, Len)        memcmp ((A), (B), (Len))
#define LP_ALLOC(Size)               malloc ((Size))
#define LP_FREE(Ptr)                 free ((Ptr))
#else
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#define LP_COPY_MEM(Dst, Src, Len)   CopyMem ((Dst), (Src), (Len))
#define LP_ZERO_MEM(Dst, Len)        ZeroMem ((Dst), (Len))
#define LP_CMP_MEM(A, B, Len)        CompareMem ((A), (B), (Len))
#define LP_ALLOC(Size)               AllocatePool ((Size))
#define LP_FREE(Ptr)                 FreePool ((Ptr))
#endif

// ============================================================================
// Minimal self-contained FIPS 180-4 SHA-256 (no external crypto lib dependency)
// ============================================================================

static const UINT32  mSha256K[64] = {
  0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
  0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
  0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU, 0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
  0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U, 0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
  0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
  0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U, 0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
  0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
  0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U, 0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U
};

static inline UINT32
ShaRor32 (
  UINT32  Value,
  UINT32  Shift
  )
{
  return (Value >> Shift) | (Value << (32U - Shift));
}

static void
Sha256Compress (
  UINT32       State[8],
  const UINT8  Block[64]
  )
{
  UINT32  W[64];
  UINT32  A, B, C, D, E, F, G, H;
  UINT32  I;

  for (I = 0; I < 16; I++) {
    W[I] = ((UINT32)Block[I * 4 + 0] << 24) |
           ((UINT32)Block[I * 4 + 1] << 16) |
           ((UINT32)Block[I * 4 + 2] << 8)  |
           ((UINT32)Block[I * 4 + 3]);
  }

  for (I = 16; I < 64; I++) {
    UINT32  S0 = ShaRor32 (W[I - 15], 7) ^ ShaRor32 (W[I - 15], 18) ^ (W[I - 15] >> 3);
    UINT32  S1 = ShaRor32 (W[I - 2], 17) ^ ShaRor32 (W[I - 2], 19) ^ (W[I - 2] >> 10);
    W[I] = W[I - 16] + S0 + W[I - 7] + S1;
  }

  A = State[0];
  B = State[1];
  C = State[2];
  D = State[3];
  E = State[4];
  F = State[5];
  G = State[6];
  H = State[7];

  for (I = 0; I < 64; I++) {
    UINT32  S1    = ShaRor32 (E, 6) ^ ShaRor32 (E, 11) ^ ShaRor32 (E, 25);
    UINT32  Ch    = (E & F) ^ ((~E) & G);
    UINT32  Temp1 = H + S1 + Ch + mSha256K[I] + W[I];
    UINT32  S0    = ShaRor32 (A, 2) ^ ShaRor32 (A, 13) ^ ShaRor32 (A, 22);
    UINT32  Maj   = (A & B) ^ (A & C) ^ (B & C);
    UINT32  Temp2 = S0 + Maj;

    H = G;
    G = F;
    F = E;
    E = D + Temp1;
    D = C;
    C = B;
    B = A;
    A = Temp1 + Temp2;
  }

  State[0] += A;
  State[1] += B;
  State[2] += C;
  State[3] += D;
  State[4] += E;
  State[5] += F;
  State[6] += G;
  State[7] += H;
}

void
LpSha256 (
  const UINT8  *Data,
  UINTN        Length,
  UINT8        Digest[32]
  )
{
  UINT32  State[8] = {
    0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU,
    0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U
  };
  UINT8   Tail[128];
  UINTN   FullBlocks = Length / 64;
  UINTN   Rem        = Length % 64;
  UINT64  BitLen     = (UINT64)Length * 8ULL;
  UINTN   I;
  UINTN   PadBlocks;

  for (I = 0; I < FullBlocks; I++) {
    Sha256Compress (State, Data + I * 64);
  }

  LP_ZERO_MEM (Tail, sizeof (Tail));
  if (Rem > 0) {
    LP_COPY_MEM (Tail, Data + FullBlocks * 64, Rem);
  }

  Tail[Rem] = 0x80;
  PadBlocks = (Rem < 56) ? 1 : 2;

  for (I = 0; I < 8; I++) {
    Tail[PadBlocks * 64 - 1 - I] = (UINT8)((BitLen >> (I * 8)) & 0xFFU);
  }

  for (I = 0; I < PadBlocks; I++) {
    Sha256Compress (State, Tail + I * 64);
  }

  for (I = 0; I < 8; I++) {
    Digest[I * 4 + 0] = (UINT8)((State[I] >> 24) & 0xFFU);
    Digest[I * 4 + 1] = (UINT8)((State[I] >> 16) & 0xFFU);
    Digest[I * 4 + 2] = (UINT8)((State[I] >> 8)  & 0xFFU);
    Digest[I * 4 + 3] = (UINT8)(State[I] & 0xFFU);
  }
}

// ============================================================================
// Android Dynamic Partitions (liblp) Metadata Parser
// ============================================================================

static void
DerivePartitionGuid (
  const CHAR8  *Name,
  UINT32       SlotHint,
  UINT8        OutGuid[16]
  )
{
  UINT8  Seed[64];
  UINT8  Hash[32];
  UINTN  Idx = 0;
  const CHAR8  *Prefix = "BlancSuperLp:";

  LP_ZERO_MEM (Seed, sizeof (Seed));
  while ((Prefix[Idx] != '\0') && (Idx < sizeof (Seed) - 1)) {
    Seed[Idx] = (UINT8)Prefix[Idx];
    Idx++;
  }

  for (UINTN j = 0; (j < LP_PARTITION_NAME_MAX) && (Name[j] != '\0') && (Idx < sizeof (Seed) - 2); j++) {
    Seed[Idx++] = (UINT8)Name[j];
  }

  Seed[Idx++] = (UINT8)('0' + (SlotHint & 0x0F));
  LpSha256 (Seed, Idx, Hash);
  LP_COPY_MEM (OutGuid, Hash, 16);

  // Set RFC 4122 version 5 / variant 1 bits for clean UEFI GPT GUID formatting
  OutGuid[7] = (UINT8)((OutGuid[7] & 0x0F) | 0x50);
  OutGuid[8] = (UINT8)((OutGuid[8] & 0x3F) | 0x80);
}

BOOLEAN
LpParseGeometry (
  const UINT8           *GeomBuf,
  UINTN                 BufSize,
  LP_METADATA_GEOMETRY  *OutGeom
  )
{
  LP_METADATA_GEOMETRY  Geom;
  UINT8                 VerifyBuf[256];
  UINT8                 Computed[32];

  if ((GeomBuf == NULL) || (OutGeom == NULL) || (BufSize < sizeof (LP_METADATA_GEOMETRY))) {
    return FALSE;
  }

  LP_COPY_MEM (&Geom, GeomBuf, sizeof (LP_METADATA_GEOMETRY));
  if (Geom.Magic != LP_METADATA_GEOMETRY_MAGIC) {
    return FALSE;
  }

  if ((Geom.StructSize < LP_METADATA_GEOMETRY_STRUCT_MIN) ||
      (Geom.StructSize > sizeof (VerifyBuf)) ||
      (Geom.StructSize > BufSize))
  {
    return FALSE;
  }

  if ((Geom.MetadataMaxSize == 0) ||
      (Geom.MetadataMaxSize > LP_METADATA_MAX_SIZE_LIMIT) ||
      ((Geom.MetadataMaxSize % LP_SECTOR_SIZE) != 0) ||
      (Geom.MetadataSlotCount == 0) ||
      (Geom.MetadataSlotCount > LP_METADATA_MAX_SLOTS))
  {
    return FALSE;
  }

  LP_COPY_MEM (VerifyBuf, GeomBuf, Geom.StructSize);
  LP_ZERO_MEM (VerifyBuf + 8, 32); // Zero Checksum field
  LpSha256 (VerifyBuf, Geom.StructSize, Computed);
  if (LP_CMP_MEM (Computed, Geom.Checksum, 32) != 0) {
    return FALSE;
  }

  *OutGeom = Geom;
  return TRUE;
}

static BOOLEAN
VerifyHeaderAndTables (
  const UINT8         *SlotBuf,
  UINT32              SlotBufSize,
  LP_METADATA_HEADER  *OutHdr
  )
{
  LP_METADATA_HEADER  Hdr;
  UINT8               HdrCopy[LP_METADATA_HEADER_V10_2_SIZE];
  UINT8               Computed[32];

  if (SlotBufSize < LP_METADATA_HEADER_V10_0_SIZE) {
    return FALSE;
  }

  LP_COPY_MEM (&Hdr, SlotBuf, sizeof (LP_METADATA_HEADER));
  if (Hdr.Magic != LP_METADATA_HEADER_MAGIC) {
    return FALSE;
  }

  if ((Hdr.MajorVersion != LP_METADATA_MAJOR_VERSION) ||
      (Hdr.MinorVersion > LP_METADATA_MINOR_VERSION_MAX))
  {
    return FALSE;
  }

  if ((Hdr.HeaderSize < LP_METADATA_HEADER_V10_0_SIZE) ||
      (Hdr.HeaderSize > sizeof (HdrCopy)) ||
      (Hdr.HeaderSize > SlotBufSize))
  {
    return FALSE;
  }

  if ((Hdr.TablesSize > SlotBufSize) ||
      ((UINT64)Hdr.HeaderSize + (UINT64)Hdr.TablesSize > (UINT64)SlotBufSize))
  {
    return FALSE;
  }

  // Verify header checksum with HeaderChecksum[32] zeroed (offset 12..43)
  LP_COPY_MEM (HdrCopy, SlotBuf, Hdr.HeaderSize);
  LP_ZERO_MEM (HdrCopy + 12, 32);
  LpSha256 (HdrCopy, Hdr.HeaderSize, Computed);
  if (LP_CMP_MEM (Computed, Hdr.HeaderChecksum, 32) != 0) {
    return FALSE;
  }

  // Verify tables checksum
  LpSha256 (SlotBuf + Hdr.HeaderSize, Hdr.TablesSize, Computed);
  if (LP_CMP_MEM (Computed, Hdr.TablesChecksum, 32) != 0) {
    return FALSE;
  }

  // Bounds check partition and extent tables
  if ((Hdr.Partitions.EntrySize < sizeof (LP_METADATA_PARTITION)) ||
      (Hdr.Extents.EntrySize < sizeof (LP_METADATA_EXTENT)))
  {
    return FALSE;
  }

  if (((UINT64)Hdr.Partitions.Offset + (UINT64)Hdr.Partitions.NumEntries * (UINT64)Hdr.Partitions.EntrySize > Hdr.TablesSize) ||
      ((UINT64)Hdr.Extents.Offset + (UINT64)Hdr.Extents.NumEntries * (UINT64)Hdr.Extents.EntrySize > Hdr.TablesSize))
  {
    return FALSE;
  }

  *OutHdr = Hdr;
  return TRUE;
}

static BOOLEAN
PartitionAlreadyRecorded (
  const LP_PARSED_TABLE     *Table,
  const CHAR8               *Name,
  const LP_METADATA_EXTENT  *Extents,
  UINT32                    NumExtents
  )
{
  for (UINT32 i = 0; i < Table->PartitionCount; i++) {
    const LP_PARSED_PARTITION  *Existing = &Table->Partitions[i];
    BOOLEAN                    SameName  = (LP_CMP_MEM (Existing->Name, Name, LP_PARTITION_NAME_MAX + 1) == 0);
    BOOLEAN                    SameExt   = (Existing->NumExtents == NumExtents);

    if (SameExt) {
      for (UINT32 e = 0; e < NumExtents; e++) {
        const LP_METADATA_EXTENT  *A = &Table->Extents[Existing->FirstExtent + e];
        const LP_METADATA_EXTENT  *B = &Extents[e];
        if ((A->NumSectors != B->NumSectors) ||
            (A->TargetType != B->TargetType) ||
            (A->TargetData != B->TargetData) ||
            (A->TargetSource != B->TargetSource))
        {
          SameExt = FALSE;
          break;
        }
      }
    }

    // Deduplicate identical physical mappings (even across A/B slots)
    if (SameExt || (SameName && SameExt)) {
      return TRUE;
    }
  }

  return FALSE;
}

static void
CollectSlotPartitions (
  const UINT8               *SlotBuf,
  const LP_METADATA_HEADER  *Hdr,
  UINT32                    SlotIndex,
  UINT64                    SuperTotalSectors,
  LP_PARSED_TABLE           *OutTable
  )
{
  const UINT8         *Tables     = SlotBuf + Hdr->HeaderSize;
  const UINT8         *PartBase   = Tables + Hdr->Partitions.Offset;
  const UINT8         *ExtentBase = Tables + Hdr->Extents.Offset;
  LP_METADATA_EXTENT  TempExtents[64];

  for (UINT32 p = 0; p < Hdr->Partitions.NumEntries; p++) {
    LP_METADATA_PARTITION  RawPart;
    CHAR8                  CleanName[LP_PARTITION_NAME_MAX + 1];
    UINT64                 TotalSectors = 0;
    BOOLEAN                Valid        = TRUE;

    if (OutTable->PartitionCount >= LP_MAX_PARSED_PARTITIONS) {
      break;
    }

    LP_COPY_MEM (&RawPart, PartBase + (UINTN)p * Hdr->Partitions.EntrySize, sizeof (RawPart));

    if ((RawPart.NumExtents == 0) ||
        (RawPart.NumExtents > 64) ||
        ((UINT64)RawPart.FirstExtentIndex + (UINT64)RawPart.NumExtents > Hdr->Extents.NumEntries))
    {
      continue;
    }

    LP_ZERO_MEM (CleanName, sizeof (CleanName));
    LP_COPY_MEM (CleanName, RawPart.Name, LP_PARTITION_NAME_MAX);
    if (CleanName[0] == '\0') {
      continue;
    }

    for (UINT32 e = 0; e < RawPart.NumExtents; e++) {
      LP_METADATA_EXTENT  Ext;
      LP_COPY_MEM (
        &Ext,
        ExtentBase + (UINTN)(RawPart.FirstExtentIndex + e) * Hdr->Extents.EntrySize,
        sizeof (Ext)
        );

      if (Ext.NumSectors == 0) {
        Valid = FALSE;
        break;
      }

      if (Ext.TargetType == LP_TARGET_TYPE_LINEAR) {
        if ((Ext.TargetSource != 0) ||
            (Ext.TargetData > SuperTotalSectors) ||
            (Ext.NumSectors > SuperTotalSectors - Ext.TargetData))
        {
          Valid = FALSE;
          break;
        }
      } else if (Ext.TargetType != LP_TARGET_TYPE_ZERO) {
        Valid = FALSE;
        break;
      }

      TempExtents[e] = Ext;
      TotalSectors  += Ext.NumSectors;
    }

    if (!Valid || (TotalSectors == 0)) {
      continue;
    }

    if (PartitionAlreadyRecorded (OutTable, CleanName, TempExtents, RawPart.NumExtents)) {
      continue;
    }

    if (OutTable->ExtentCount + RawPart.NumExtents > LP_MAX_PARSED_EXTENTS) {
      continue;
    }

    LP_PARSED_PARTITION  *Dst = &OutTable->Partitions[OutTable->PartitionCount];
    LP_ZERO_MEM (Dst, sizeof (*Dst));
    LP_COPY_MEM (Dst->Name, CleanName, sizeof (CleanName));
    Dst->Attributes   = RawPart.Attributes;
    Dst->FirstExtent  = OutTable->ExtentCount;
    Dst->NumExtents   = RawPart.NumExtents;
    Dst->TotalSectors = TotalSectors;
    Dst->SourceSlot   = SlotIndex;
    DerivePartitionGuid (CleanName, SlotIndex, Dst->PartitionGuid);

    for (UINT32 e = 0; e < RawPart.NumExtents; e++) {
      OutTable->Extents[OutTable->ExtentCount++] = TempExtents[e];
    }

    OutTable->PartitionCount++;
  }
}

BOOLEAN
LpParseSuperMetadata (
  LP_READ_CALLBACK  ReadFn,
  void              *ReadCtx,
  UINT64            SuperByteSize,
  LP_PARSED_TABLE   *OutTable
  )
{
  UINT8                 GeomPair[LP_METADATA_GEOMETRY_SIZE * 2];
  LP_METADATA_GEOMETRY  Geom;
  UINT8                 *SlotBuf;
  UINT64                PrimaryMetaBase;
  UINT64                BackupMetaBase;
  UINT64                SuperTotalSectors;
  BOOLEAN               AnyValidSlot = FALSE;

  if ((ReadFn == NULL) || (OutTable == NULL)) {
    return FALSE;
  }

  LP_ZERO_MEM (OutTable, sizeof (*OutTable));

  if (SuperByteSize < (LP_PARTITION_RESERVED_BYTES + LP_METADATA_GEOMETRY_SIZE * 2 + 65536ULL)) {
    return FALSE;
  }

  if (!ReadFn (ReadCtx, LP_PARTITION_RESERVED_BYTES, sizeof (GeomPair), GeomPair)) {
    return FALSE;
  }

  // Try primary geometry at +4096, then backup geometry at +8192
  if (!LpParseGeometry (GeomPair, LP_METADATA_GEOMETRY_SIZE, &Geom)) {
    if (!LpParseGeometry (GeomPair + LP_METADATA_GEOMETRY_SIZE, LP_METADATA_GEOMETRY_SIZE, &Geom)) {
      return FALSE;
    }
  }

  PrimaryMetaBase = LP_PARTITION_RESERVED_BYTES + LP_METADATA_GEOMETRY_SIZE * 2ULL;
  BackupMetaBase  = PrimaryMetaBase + (UINT64)Geom.MetadataSlotCount * (UINT64)Geom.MetadataMaxSize;

  if (PrimaryMetaBase + (UINT64)Geom.MetadataSlotCount * (UINT64)Geom.MetadataMaxSize > SuperByteSize) {
    return FALSE;
  }

  SlotBuf = (UINT8 *)LP_ALLOC (Geom.MetadataMaxSize);
  if (SlotBuf == NULL) {
    return FALSE;
  }

  OutTable->MetadataMaxSize   = Geom.MetadataMaxSize;
  OutTable->MetadataSlotCount = Geom.MetadataSlotCount;
  OutTable->LogicalBlockSize  = (Geom.LogicalBlockSize != 0) ? Geom.LogicalBlockSize : 4096U;
  SuperTotalSectors           = SuperByteSize / LP_SECTOR_SIZE;

  for (UINT32 Slot = 0; Slot < Geom.MetadataSlotCount; Slot++) {
    LP_METADATA_HEADER  Hdr;
    UINT64              SlotOff   = PrimaryMetaBase + (UINT64)Slot * (UINT64)Geom.MetadataMaxSize;
    BOOLEAN             SlotValid = FALSE;

    if (ReadFn (ReadCtx, SlotOff, Geom.MetadataMaxSize, SlotBuf) &&
        VerifyHeaderAndTables (SlotBuf, Geom.MetadataMaxSize, &Hdr))
    {
      SlotValid = TRUE;
    } else {
      UINT64  BkOff = BackupMetaBase + (UINT64)Slot * (UINT64)Geom.MetadataMaxSize;
      if ((BkOff + Geom.MetadataMaxSize <= SuperByteSize) &&
          ReadFn (ReadCtx, BkOff, Geom.MetadataMaxSize, SlotBuf) &&
          VerifyHeaderAndTables (SlotBuf, Geom.MetadataMaxSize, &Hdr))
      {
        SlotValid = TRUE;
      }
    }

    if (SlotValid) {
      AnyValidSlot = TRUE;
      CollectSlotPartitions (SlotBuf, &Hdr, Slot, SuperTotalSectors, OutTable);
    }
  }

  LP_FREE (SlotBuf);
  return AnyValidSlot;
}

BOOLEAN
LpReadPartitionBytes (
  const LP_PARSED_TABLE      *Table,
  const LP_PARSED_PARTITION  *Part,
  LP_READ_CALLBACK           ReadFn,
  void                       *ReadCtx,
  UINT64                     Offset,
  UINTN                      Length,
  UINT8                      *Buffer
  )
{
  UINT64  TotalBytes;
  UINT64  CurLogical = 0;
  UINT64  Pos        = Offset;
  UINTN   Remaining  = Length;
  UINT8   *OutPtr    = Buffer;

  if ((Table == NULL) || (Part == NULL) || (ReadFn == NULL) || (Buffer == NULL)) {
    return FALSE;
  }

  TotalBytes = Part->TotalSectors * LP_SECTOR_SIZE;
  if ((Offset > TotalBytes) || ((UINT64)Length > TotalBytes - Offset)) {
    return FALSE;
  }

  if (Length == 0) {
    return TRUE;
  }

  for (UINT32 i = 0; (i < Part->NumExtents) && (Remaining > 0); i++) {
    const LP_METADATA_EXTENT  *Ext      = &Table->Extents[Part->FirstExtent + i];
    UINT64                    ExtBytes  = Ext->NumSectors * LP_SECTOR_SIZE;
    UINT64                    ExtEnd    = CurLogical + ExtBytes;

    if (Pos < ExtEnd) {
      UINT64  InExtOff = Pos - CurLogical;
      UINT64  Avail    = ExtEnd - Pos;
      UINTN   Chunk    = (Remaining < Avail) ? Remaining : (UINTN)Avail;

      if (Ext->TargetType == LP_TARGET_TYPE_ZERO) {
        LP_ZERO_MEM (OutPtr, Chunk);
      } else {
        UINT64  PhysOff = Ext->TargetData * LP_SECTOR_SIZE + InExtOff;
        if (!ReadFn (ReadCtx, PhysOff, Chunk, OutPtr)) {
          return FALSE;
        }
      }

      OutPtr    += Chunk;
      Pos       += Chunk;
      Remaining -= Chunk;
    }

    CurLogical = ExtEnd;
  }

  return (Remaining == 0);
}

BOOLEAN
LpWritePartitionBytes (
  const LP_PARSED_TABLE      *Table,
  const LP_PARSED_PARTITION  *Part,
  LP_WRITE_CALLBACK          WriteFn,
  void                       *WriteCtx,
  UINT64                     Offset,
  UINTN                      Length,
  const UINT8                *Buffer
  )
{
  UINT64       TotalBytes;
  UINT64       CurLogical = 0;
  UINT64       Pos        = Offset;
  UINTN        Remaining  = Length;
  const UINT8  *InPtr     = Buffer;

  if ((Table == NULL) || (Part == NULL) || (WriteFn == NULL) || (Buffer == NULL)) {
    return FALSE;
  }

  TotalBytes = Part->TotalSectors * LP_SECTOR_SIZE;
  if ((Offset > TotalBytes) || ((UINT64)Length > TotalBytes - Offset)) {
    return FALSE;
  }

  if (Length == 0) {
    return TRUE;
  }

  for (UINT32 i = 0; (i < Part->NumExtents) && (Remaining > 0); i++) {
    const LP_METADATA_EXTENT  *Ext      = &Table->Extents[Part->FirstExtent + i];
    UINT64                    ExtBytes  = Ext->NumSectors * LP_SECTOR_SIZE;
    UINT64                    ExtEnd    = CurLogical + ExtBytes;

    if (Pos < ExtEnd) {
      UINT64  InExtOff = Pos - CurLogical;
      UINT64  Avail    = ExtEnd - Pos;
      UINTN   Chunk    = (Remaining < Avail) ? Remaining : (UINTN)Avail;

      if (Ext->TargetType == LP_TARGET_TYPE_ZERO) {
        // Cannot write to sparse ZERO extent
        return FALSE;
      } else {
        UINT64  PhysOff = Ext->TargetData * LP_SECTOR_SIZE + InExtOff;
        if (!WriteFn (WriteCtx, PhysOff, Chunk, InPtr)) {
          return FALSE;
        }
      }

      InPtr     += Chunk;
      Pos       += Chunk;
      Remaining -= Chunk;
    }

    CurLogical = ExtEnd;
  }

  return (Remaining == 0);
}

BOOLEAN
LpProbeFatSectorSize (
  const UINT8  *FirstSector4K,
  UINT32       *OutSectorSize
  )
{
  UINT16  BytesPerSec;
  UINT8   SecPerClus;
  UINT16  RsvdSecCnt;
  UINT8   NumFats;
  UINT16  Sig;

  if ((FirstSector4K == NULL) || (OutSectorSize == NULL)) {
    return FALSE;
  }

  Sig = (UINT16)FirstSector4K[510] | ((UINT16)FirstSector4K[511] << 8);
  if (Sig != 0xAA55U) {
    return FALSE;
  }

  // Must start with valid x86 JMP opcode (0xEB .. 0x90 or 0xE9)
  if ((FirstSector4K[0] != 0xEBU) && (FirstSector4K[0] != 0xE9U)) {
    return FALSE;
  }

  BytesPerSec = (UINT16)FirstSector4K[11] | ((UINT16)FirstSector4K[12] << 8);
  SecPerClus  = FirstSector4K[13];
  RsvdSecCnt  = (UINT16)FirstSector4K[14] | ((UINT16)FirstSector4K[15] << 8);
  NumFats     = FirstSector4K[16];

  if ((BytesPerSec != 512U) && (BytesPerSec != 1024U) &&
      (BytesPerSec != 2048U) && (BytesPerSec != 4096U))
  {
    return FALSE;
  }

  if ((SecPerClus == 0) || ((SecPerClus & (SecPerClus - 1)) != 0)) {
    return FALSE;
  }

  if ((RsvdSecCnt == 0) || (NumFats == 0) || (NumFats > 2)) {
    return FALSE;
  }

  // Exclude Protective MBR (where partition 0 type is 0xEE)
  if (FirstSector4K[446 + 4] == 0xEEU) {
    return FALSE;
  }

  *OutSectorSize = BytesPerSec;
  return TRUE;
}

BOOLEAN
LpProbeNestedGpt (
  const UINT8  *First8K,
  UINT32       *OutBlockSize
  )
{
  static const UINT8  EfiPartSig[8] = { 'E', 'F', 'I', ' ', 'P', 'A', 'R', 'T' };
  UINT16              MbrSig;
  BOOLEAN             HasPmbr = FALSE;

  if ((First8K == NULL) || (OutBlockSize == NULL)) {
    return FALSE;
  }

  MbrSig = (UINT16)First8K[510] | ((UINT16)First8K[511] << 8);
  if (MbrSig != 0xAA55U) {
    return FALSE;
  }

  for (UINT32 i = 0; i < 4; i++) {
    if (First8K[446 + i * 16 + 4] == 0xEEU) {
      HasPmbr = TRUE;
      break;
    }
  }

  if (!HasPmbr) {
    return FALSE;
  }

  if (LP_CMP_MEM (First8K + 4096, EfiPartSig, 8) == 0) {
    *OutBlockSize = 4096U;
    return TRUE;
  }

  if (LP_CMP_MEM (First8K + 512, EfiPartSig, 8) == 0) {
    *OutBlockSize = 512U;
    return TRUE;
  }

  return FALSE;
}
