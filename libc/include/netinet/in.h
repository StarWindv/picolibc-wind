/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Internet protocol definitions for RISC-Wind.
 */

#ifndef _NETINET_IN_H
#define _NETINET_IN_H

#include <sys/cdefs.h>
#include <sys/_types.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <stdint.h>
#include <endian.h>

#ifndef _IN_ADDR_T_DECLARED
#define _IN_ADDR_T_DECLARED
typedef __uint32_t in_addr_t;
#endif

#ifndef _IN_PORT_T_DECLARED
#define _IN_PORT_T_DECLARED
typedef __uint16_t in_port_t;
#endif

#define IPPROTO_IP   0
#define IPPROTO_ICMP 1
#define IPPROTO_TCP  6
#define IPPROTO_UDP  17
#define IPPROTO_RAW  255

#define INADDR_ANY       ((in_addr_t)0x00000000U)
#define INADDR_BROADCAST ((in_addr_t)0xFFFFFFFFU)
#define INADDR_NONE      ((in_addr_t)0xFFFFFFFFU)
#define INADDR_LOOPBACK  ((in_addr_t)0x7F000001U)

#ifndef __machine_host_to_from_network_defined
#if _BYTE_ORDER == _LITTLE_ENDIAN
#define __htonl(_x) __bswap32(_x)
#define __htons(_x) __bswap16(_x)
#define __ntohl(_x) __bswap32(_x)
#define __ntohs(_x) __bswap16(_x)
#else
#define __htonl(_x) ((uint32_t)(_x))
#define __htons(_x) ((uint16_t)(_x))
#define __ntohl(_x) ((uint32_t)(_x))
#define __ntohs(_x) ((uint16_t)(_x))
#endif
#define htonl(_x) __htonl(_x)
#define htons(_x) __htons(_x)
#define ntohl(_x) __ntohl(_x)
#define ntohs(_x) __ntohs(_x)
#endif

struct in_addr {
    in_addr_t s_addr;
};

struct sockaddr_in {
    sa_family_t sin_family;
    in_port_t sin_port;
    struct in_addr sin_addr;
    unsigned char sin_zero[8];
};

_BEGIN_STD_C

_END_STD_C

#endif /* _NETINET_IN_H */
