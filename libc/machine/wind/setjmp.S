// RISC-Wind setjmp / longjmp.
//
// jmp_buf layout (eight 64-bit words, see machine/setjmp.h):
//   0: LR
//   8: TPR
//  16: BPR
//  24: NR8
//  32: NR9
//  40: NRA
//
// Wind ABI: NR1 is the first argument / return value, LR holds the return
// address, and callee-saved registers are NR8, NR9, NRA, BPR and TPR.

@[code]

@[export]
setjmp:
    // NR1 points at jmp_buf; save with NR2 as a scratch address.
    STR LR NR1
    COPY NR1 NR2
    SADD 8, NR2 NR2
    STR TPR NR2
    SADD 8, NR2 NR2
    STR BPR NR2
    SADD 8, NR2 NR2
    STR NR8 NR2
    SADD 8, NR2 NR2
    STR NR9 NR2
    SADD 8, NR2 NR2
    STR NRA NR2
    // Return 0.
    SSUB NR1, NR1 NR1
    JMP LR

@[export]
longjmp:
    // NR1 = jmp_buf, NR2 = value.  Save the value in NR7 and walk with MR.
    COPY NR1 MR
    COPY NR2 NR7
    LOAD MR LR
    SADD 8, MR MR
    LOAD MR TPR
    SADD 8, MR MR
    LOAD MR BPR
    SADD 8, MR MR
    LOAD MR NR8
    SADD 8, MR MR
    LOAD MR NR9
    SADD 8, MR MR
    LOAD MR NRA
    // longjmp(..., 0) is defined to return 1.
    JZ NR7 longjmp_one
    COPY NR7 NR1
    JMP LR
longjmp_one:
    SSUB NR1, NR1 NR1
    SADD 1, MR NR1
    JMP LR
