/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * POSIX socket interface for RISC-Wind.
 */

#ifndef _SYS_SOCKET_H
#define _SYS_SOCKET_H

#include <sys/cdefs.h>
#include <sys/_types.h>
#include <sys/types.h>
#include <stdint.h>

#ifndef _SA_FAMILY_T_DECLARED
#define _SA_FAMILY_T_DECLARED
typedef __sa_family_t sa_family_t;
#endif

#ifndef _SOCKLEN_T_DECLARED
#define _SOCKLEN_T_DECLARED
typedef __socklen_t socklen_t;
#endif

#define AF_UNSPEC 0
#define AF_UNIX   1
#define AF_LOCAL  1
#define AF_INET   2
#define AF_INET6  23
#define PF_UNSPEC AF_UNSPEC
#define PF_UNIX   AF_UNIX
#define PF_LOCAL  AF_LOCAL
#define PF_INET   AF_INET
#define PF_INET6  AF_INET6

#define SOCK_STREAM 1
#define SOCK_DGRAM  2
#define SOCK_RAW    3

#define SOL_SOCKET   1
#define SO_DEBUG     1
#define SO_REUSEADDR 2
#define SO_TYPE      3
#define SO_ERROR     4
#define SO_BROADCAST 6
#define SO_SNDBUF    7
#define SO_RCVBUF    8
#define SO_KEEPALIVE 9
#define SO_RCVTIMEO  20
#define SO_SNDTIMEO  21

#define MSG_OOB       1
#define MSG_PEEK      2
#define MSG_DONTROUTE 4
#define MSG_DONTWAIT  0x40
#define MSG_NOSIGNAL  0x4000

#define SHUT_RD   0
#define SHUT_WR   1
#define SHUT_RDWR 2

struct sockaddr {
    sa_family_t sa_family;
    char sa_data[14];
};

struct sockaddr_storage {
    sa_family_t ss_family;
    char __ss_padding[126];
};

_BEGIN_STD_C

int socket(int __domain, int __type, int __protocol);
int bind(int __fd, const struct sockaddr *__addr, socklen_t __len);
int listen(int __fd, int __backlog);
int accept(int __fd, struct sockaddr *__addr, socklen_t *__addrlen);
int connect(int __fd, const struct sockaddr *__addr, socklen_t __len);
ssize_t send(int __fd, const void *__buf, size_t __len, int __flags);
ssize_t recv(int __fd, void *__buf, size_t __len, int __flags);
ssize_t sendto(
    int __fd,
    const void *__buf,
    size_t __len,
    int __flags,
    const struct sockaddr *__addr,
    socklen_t __addrlen
);
ssize_t recvfrom(
    int __fd,
    void *__buf,
    size_t __len,
    int __flags,
    struct sockaddr *__addr,
    socklen_t *__addrlen
);
int shutdown(int __fd, int __how);
int setsockopt(
    int __fd,
    int __level,
    int __option,
    const void *__value,
    socklen_t __len
);
int getsockopt(int __fd, int __level, int __option, void *__value, socklen_t *__len);
int getsockname(int __fd, struct sockaddr *__addr, socklen_t *__addrlen);
int getpeername(int __fd, struct sockaddr *__addr, socklen_t *__addrlen);

_END_STD_C

#endif /* _SYS_SOCKET_H */
