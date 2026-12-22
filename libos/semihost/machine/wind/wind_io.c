/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * RISC-Wind terminal I/O.
 *
 * The Wind terminal device is exposed through MMIO at 0x10000000.  A 64-bit
 * store writes the low 8 bits as one character.
 */

#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>

#define WIND_TERMINAL_TX ((volatile uint64_t *)0x10000000ULL)

static int
wind_putc(char c, FILE *file)
{
    (void)file;
    *WIND_TERMINAL_TX = (uint64_t)(unsigned char)c;
    return (unsigned char)c;
}

static int
wind_getc(FILE *file)
{
    (void)file;
    return EOF;
}

static FILE __stdio = FDEV_SETUP_STREAM(wind_putc, NULL, NULL, _FDEV_SETUP_WRITE);
static FILE __stdin = FDEV_SETUP_STREAM(NULL, wind_getc, NULL, _FDEV_SETUP_READ);

#ifdef __strong_reference
#define STDIO_ALIAS(x) __strong_reference(stdout, x);
#else
#define STDIO_ALIAS(x) FILE * const x = &__stdio;
#endif

FILE * const stdin = &__stdin;
FILE * const stdout = &__stdio;
STDIO_ALIAS(stderr);

ssize_t
write(int fd, const void *buf, size_t count)
{
    if (fd < 0 || fd > 2) {
        errno = EBADF;
        return -1;
    }
    const unsigned char *bytes = (const unsigned char *)buf;
    for (size_t i = 0; i < count; i++)
        *WIND_TERMINAL_TX = (uint64_t)bytes[i];
    return (ssize_t)count;
}
