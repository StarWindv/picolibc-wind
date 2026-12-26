/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * RISC-Wind close hook: socket descriptors are closed through the network
 * stack when it is linked into the program.  Other descriptors keep the
 * bare-metal no-op close semantics.
 */

#include <unistd.h>
#include <errno.h>

#define WIND_SOCKET_FD_BASE 1000

int (*__wind_socket_close_hook)(int);

int
close(int fd)
{
    if (fd >= WIND_SOCKET_FD_BASE && __wind_socket_close_hook != 0)
        return __wind_socket_close_hook(fd);
    if (fd < 0) {
        errno = EBADF;
        return -1;
    }
    return 0;
}
