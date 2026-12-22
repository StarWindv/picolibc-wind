/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * POSIX/time hooks for RISC-Wind.
 *
 * The Wind terminal and clock devices provide enough functionality for
 * monotonic time; process and terminal-control operations are stubbed with
 * ENOSYS because the bare-metal environment has no process model.
 */

#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdint.h>
#include <time.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <termios.h>

#define WIND_CLOCK_FREQUENCY ((volatile uint64_t *)0x10001000ULL)
#define WIND_CLOCK_TICKS     ((volatile uint64_t *)0x10001010ULL)

static uint64_t wind_clock_frequency(void)
{
    uint64_t frequency = *WIND_CLOCK_FREQUENCY;
    return frequency == 0 ? 1000000ULL : frequency;
}

int
clock_gettime(clockid_t clock, struct timespec *ts)
{
    (void)clock;
    if (ts == NULL) {
        errno = EINVAL;
        return -1;
    }
    uint64_t frequency = wind_clock_frequency();
    uint64_t ticks = *WIND_CLOCK_TICKS;
    ts->tv_sec = (time_t)(ticks / frequency);
    ts->tv_nsec = (long)(((ticks % frequency) * 1000000000ULL) / frequency);
    return 0;
}

int
clock_getres(clockid_t clock, struct timespec *ts)
{
    (void)clock;
    if (ts == NULL) {
        errno = EINVAL;
        return -1;
    }
    uint64_t period = 1000000000ULL / wind_clock_frequency();
    if (period == 0)
        period = 1;
    ts->tv_sec = 0;
    ts->tv_nsec = (long)period;
    return 0;
}

int
nanosleep(const struct timespec *req, struct timespec *rem)
{
    if (rem != NULL) {
        rem->tv_sec = 0;
        rem->tv_nsec = 0;
    }
    if (req == NULL || req->tv_nsec < 0 || req->tv_nsec >= 1000000000L) {
        errno = EINVAL;
        return -1;
    }
    uint64_t frequency = wind_clock_frequency();
    uint64_t ns = (uint64_t)req->tv_sec * 1000000000ULL + (uint64_t)req->tv_nsec;
    uint64_t ticks = (ns / 1000000000ULL) * frequency
        + ((ns % 1000000000ULL) * frequency) / 1000000000ULL;
    uint64_t target = *WIND_CLOCK_TICKS + ticks;
    while (*WIND_CLOCK_TICKS < target) {
    }
    return 0;
}

pid_t
fork(void)
{
    errno = ENOSYS;
    return -1;
}

int
execve(const char *path, char *const argv[], char *const envp[])
{
    (void)path;
    (void)argv;
    (void)envp;
    errno = ENOSYS;
    return -1;
}

int
waitpid(pid_t pid, int *status, int options)
{
    (void)pid;
    (void)status;
    (void)options;
    errno = ENOSYS;
    return -1;
}

int
pipe(int fds[2])
{
    (void)fds;
    errno = ENOSYS;
    return -1;
}

int
dup2(int oldfd, int newfd)
{
    (void)oldfd;
    (void)newfd;
    errno = EBADF;
    return -1;
}

uid_t
getuid(void)
{
    return 0;
}

int
tcgetattr(int fd, struct termios *termios_p)
{
    (void)fd;
    (void)termios_p;
    errno = ENOTTY;
    return -1;
}

int
tcsetattr(int fd, int optional_actions, const struct termios *termios_p)
{
    (void)fd;
    (void)optional_actions;
    (void)termios_p;
    errno = ENOTTY;
    return -1;
}
