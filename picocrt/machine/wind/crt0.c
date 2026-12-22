/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * RISC-Wind startup wrapper.
 *
 * The Wind BootLoader initializes TPR/BPR (initial stack top at 0x2000) and
 * loads initialized segments directly at their final addresses, so there is
 * no flash-to-RAM .data copy to perform.  Picolibc's shared crt0 still clears
 * .bss, runs init arrays and calls main().
 */

#define NO_FLASH 1

#include "../../shared/crt0.c"
