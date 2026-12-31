#ifndef ZERO_TEXT_OFFSET
#define ZERO_TEXT_OFFSET 0
#endif

_Head:
  adr   x1, _Payload    /* Set _Entry address */
  b     _Start          /* Jump to the real code */

#if REQUIRES_KERNEL_HEADER == 1
#if ZERO_TEXT_OFFSET == 1
_StackBase:
  .quad 0               /* Text Offset = 0 (exact match with stock/mainline boot_a/boot_b) */

_StackSize:
  .quad (FD_SIZE + 0x1000) /* Image Size */
  .quad 0x0A            /* Flags: LE, 4K pages, relocatable anywhere */
  .quad 0               /* Reserved */
  .quad 0               /* Reserved */
  .quad 0               /* Reserved */
  .ascii "ARM\x64"      /* ARM64 Magic */
  .long 0               /* Reserved */
#else
_StackBase:
  .quad FD_BASE         /* Text Offset */

_StackSize:
  .quad FD_SIZE         /* Image Size */
  .quad 0               /* Flags */
  .quad 0               /* Reserved */
  .quad 0               /* Reserved */
  .quad 0               /* Reserved */
  .ascii "ARM\x64"      /* ARM64 Magic */
  .long 0               /* Reserved */
#endif
#endif

_Start:
  mov   x4, x1
  ldr   x5, _TargetFdBase
  ldr   x6, _TargetFdSize
  cmp   x4, x5
  b.eq  _FlushAndEntry

  /* Overlap-safe 16-byte copy: handles both src < dst and src > dst */
  b.hs  _CopyForward
  add   x7, x4, x6
  cmp   x7, x5
  b.ls  _CopyForward

  /* Overlapping upward copy: copy backward from end */
  add   x4, x4, x6
  add   x8, x5, x6
_CopyBackwardLoop:
  ldp   x2, x3, [x4, #-16]!
  stp   x2, x3, [x8, #-16]!
  subs  x6, x6, #16
  b.ne  _CopyBackwardLoop
  b     _FlushAndEntry

_CopyForward:
  mov   x8, x5
_CopyForwardLoop:
  ldp   x2, x3, [x4], #16
  stp   x2, x3, [x8], #16
  subs  x6, x6, #16
  b.ne  _CopyForwardLoop

_FlushAndEntry:
  dsb   sy
  ic    iallu
  dsb   sy
  isb

_Entry:
  ldr   x5, _TargetFdBase
  br    x5

_Dead:
  b     _Dead

  .align 3
_TargetFdBase:
  .quad FD_BASE
_TargetFdSize:
  .quad FD_SIZE

.text
.align 4

_Payload:
