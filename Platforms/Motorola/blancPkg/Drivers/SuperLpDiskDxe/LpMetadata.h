/** @file
  Android Dynamic Partitions (liblp) on-disk metadata definitions and pure
  parser/extent-mapping interface for SuperLpDiskDxe.

  Supports Android 10-16 LpMetadata (v10.0 & v10.2), SHA-256 verification of
  geometry, header, and metadata tables, A/B multi-slot discovery, multi-extent
  LINEAR/ZERO translation, and FAT BPB / Nested-GPT probing.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#ifndef LP_METADATA_H_
#define LP_METADATA_H_

#ifdef SUPER_LP_HOST_TEST
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
typedef uint8_t   UINT8;
typedef uint16_t  UINT16;
typedef uint32_t  UINT32;
typedef uint64_t  UINT64;
typedef char      CHAR8;
typedef bool      BOOLEAN;
typedef size_t    UINTN;
#ifndef TRUE
#define TRUE  true
#define FALSE false
#endif
#else
#include <Uefi.h>
#endif

#define LP_PARTITION_RESERVED_BYTES     4096ULL
#define LP_METADATA_GEOMETRY_SIZE       4096ULL
#define LP_METADATA_GEOMETRY_MAGIC      0x616C4467U   // "gDla"
#define LP_METADATA_HEADER_MAGIC        0x414C5030U   // "0PLA"

#define LP_METADATA_MAJOR_VERSION       10U
#define LP_METADATA_MINOR_VERSION_MIN   0U
#define LP_METADATA_MINOR_VERSION_MAX   2U

#define LP_METADATA_GEOMETRY_STRUCT_MIN 52U
#define LP_METADATA_HEADER_V10_0_SIZE   128U
#define LP_METADATA_HEADER_V10_2_SIZE   256U
#define LP_METADATA_MAX_SIZE_LIMIT      (1024U * 1024U)
#define LP_METADATA_MAX_SLOTS           16U

#define LP_SECTOR_SIZE                  512ULL

#define LP_TARGET_TYPE_LINEAR           0U
#define LP_TARGET_TYPE_ZERO             1U

#define LP_PARTITION_NAME_MAX           36U
#define LP_MAX_PARSED_PARTITIONS        64U
#define LP_MAX_PARSED_EXTENTS           512U

#pragma pack(1)

typedef struct {
  UINT32    Magic;
  UINT32    StructSize;
  UINT8     Checksum[32];
  UINT32    MetadataMaxSize;
  UINT32    MetadataSlotCount;
  UINT32    LogicalBlockSize;
} LP_METADATA_GEOMETRY;

typedef struct {
  UINT32    Offset;
  UINT32    NumEntries;
  UINT32    EntrySize;
} LP_METADATA_TABLE_DESCRIPTOR;

typedef struct {
  UINT32                          Magic;
  UINT16                          MajorVersion;
  UINT16                          MinorVersion;
  UINT32                          HeaderSize;
  UINT8                           HeaderChecksum[32];
  UINT32                          TablesSize;
  UINT8                           TablesChecksum[32];
  LP_METADATA_TABLE_DESCRIPTOR    Partitions;
  LP_METADATA_TABLE_DESCRIPTOR    Extents;
  LP_METADATA_TABLE_DESCRIPTOR    Groups;
  LP_METADATA_TABLE_DESCRIPTOR    BlockDevices;
} LP_METADATA_HEADER;

typedef struct {
  CHAR8     Name[LP_PARTITION_NAME_MAX];
  UINT32    Attributes;
  UINT32    FirstExtentIndex;
  UINT32    NumExtents;
  UINT32    GroupIndex;
} LP_METADATA_PARTITION;

typedef struct {
  UINT64    NumSectors;
  UINT32    TargetType;
  UINT64    TargetData;
  UINT32    TargetSource;
} LP_METADATA_EXTENT;

#pragma pack()

typedef struct {
  CHAR8     Name[LP_PARTITION_NAME_MAX + 1];
  UINT32    Attributes;
  UINT32    FirstExtent;
  UINT32    NumExtents;
  UINT64    TotalSectors;
  UINT32    SourceSlot;
  UINT8     PartitionGuid[16];
} LP_PARSED_PARTITION;

typedef struct {
  UINT32                 MetadataMaxSize;
  UINT32                 MetadataSlotCount;
  UINT32                 LogicalBlockSize;
  UINT32                 PartitionCount;
  UINT32                 ExtentCount;
  LP_PARSED_PARTITION    Partitions[LP_MAX_PARSED_PARTITIONS];
  LP_METADATA_EXTENT     Extents[LP_MAX_PARSED_EXTENTS];
} LP_PARSED_TABLE;

typedef BOOLEAN (*LP_READ_CALLBACK)(
  void     *Context,
  UINT64   ByteOffset,
  UINTN    ByteSize,
  void     *Buffer
  );

typedef BOOLEAN (*LP_WRITE_CALLBACK)(
  void       *Context,
  UINT64     ByteOffset,
  UINTN      ByteSize,
  const void *Buffer
  );

void
LpSha256 (
  const UINT8  *Data,
  UINTN        Length,
  UINT8        Digest[32]
  );

BOOLEAN
LpParseGeometry (
  const UINT8           *GeomBuf,
  UINTN                 BufSize,
  LP_METADATA_GEOMETRY  *OutGeom
  );

BOOLEAN
LpParseSuperMetadata (
  LP_READ_CALLBACK  ReadFn,
  void              *ReadCtx,
  UINT64            SuperByteSize,
  LP_PARSED_TABLE   *OutTable
  );

BOOLEAN
LpReadPartitionBytes (
  const LP_PARSED_TABLE      *Table,
  const LP_PARSED_PARTITION  *Part,
  LP_READ_CALLBACK           ReadFn,
  void                       *ReadCtx,
  UINT64                     Offset,
  UINTN                      Length,
  UINT8                      *Buffer
  );

BOOLEAN
LpWritePartitionBytes (
  const LP_PARSED_TABLE      *Table,
  const LP_PARSED_PARTITION  *Part,
  LP_WRITE_CALLBACK          WriteFn,
  void                       *WriteCtx,
  UINT64                     Offset,
  UINTN                      Length,
  const UINT8                *Buffer
  );

BOOLEAN
LpProbeFatSectorSize (
  const UINT8  *FirstSector4K,
  UINT32       *OutSectorSize
  );

BOOLEAN
LpProbeNestedGpt (
  const UINT8  *First8K,
  UINT32       *OutBlockSize
  );

#endif // LP_METADATA_H_
