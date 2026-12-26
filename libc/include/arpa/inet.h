/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Internet address helpers for RISC-Wind.
 */

#ifndef __ARPA_INET_H__
#define __ARPA_INET_H__

#include <sys/cdefs.h>
#include <netinet/in.h>

#define INET_ADDRSTRLEN 16
#define INET6_ADDRSTRLEN 46

_BEGIN_STD_C

in_addr_t inet_addr(const char *__cp);
int inet_aton(const char *__cp, struct in_addr *__inp);
char *inet_ntoa(struct in_addr __in);
int inet_pton(int __af, const char *__src, void *__dst);
const char *inet_ntop(int __af, const void *__src, char *__dst, socklen_t __size);

_END_STD_C

#endif /* __ARPA_INET_H__ */
