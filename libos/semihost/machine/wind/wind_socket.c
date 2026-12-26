/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * POSIX socket interface for RISC-Wind.  Unlike the wdos platform layer,
 * this implementation talks directly to the bare-metal guest network stack
 * (Firmware/Network) without any system calls.
 */

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define WIND_SOCKET_FD_BASE 1000
#define WIND_NET_MAX_SOCKETS 8

extern int wind_net_init(void);
extern void wind_net_get_config(uint32_t *ip, uint32_t *netmask, uint32_t *gateway, uint32_t *dns);
extern int wind_dhcp_acquire(uint64_t timeout_ms);
extern int wind_dns_resolve(const char *name, uint32_t *ip_out);
extern int wind_socket(int type);
extern int wind_bind(int fd, uint32_t ip, uint16_t port);
extern int wind_listen(int fd, int backlog);
extern int wind_accept(int fd, uint32_t *peer_ip, uint16_t *peer_port);
extern int wind_connect(int fd, uint32_t ip, uint16_t port);
extern long wind_send(int fd, const void *data, size_t length);
extern long wind_recv(int fd, void *buffer, size_t length);
extern long wind_sendto(int fd, const void *data, size_t length, uint32_t ip, uint16_t port);
extern long wind_recvfrom(int fd, void *buffer, size_t length, uint32_t *ip, uint16_t *port);
extern int wind_socket_close(int fd);

extern int (*__wind_socket_close_hook)(int);

static int
wind_errno(int error)
{
    switch (error) {
    case 0:
        return 0;
    case -1:
        return EINVAL;
    case -2:
        return ENOBUFS;
    case -3:
        return ENOENT;
    case -4:
        return ETIMEDOUT;
    case -5:
        return EAGAIN;
    case -6:
        return ECONNREFUSED;
    case -7:
        return ECONNRESET;
    case -8:
        return ENETUNREACH;
    case -9:
        return EADDRINUSE;
    case -10:
        return ENOTCONN;
    default:
        return EIO;
    }
}

static int
wind_stack_fd(int fd)
{
    if (fd < WIND_SOCKET_FD_BASE || fd >= WIND_SOCKET_FD_BASE + WIND_NET_MAX_SOCKETS) {
        errno = EBADF;
        return -1;
    }
    return fd - WIND_SOCKET_FD_BASE;
}

static int
wind_close_bridge(int fd)
{
    int stack_fd = wind_stack_fd(fd);
    if (stack_fd < 0)
        return -1;
    int result = wind_socket_close(stack_fd);
    if (result < 0) {
        errno = wind_errno(result);
        return -1;
    }
    return 0;
}

static int
wind_ensure_network(void)
{
    int result = wind_net_init();
    if (result != 0) {
        errno = wind_errno(result);
        return -1;
    }
    uint32_t local_ip = 0;
    wind_net_get_config(&local_ip, NULL, NULL, NULL);
    if (local_ip == 0) {
        result = wind_dhcp_acquire(8000);
        if (result != 0) {
            errno = wind_errno(result);
            return -1;
        }
    }
    return 0;
}

static int
wind_parse_address(const struct sockaddr *address, socklen_t length, uint32_t *ip, uint16_t *port)
{
    if (address == NULL || length < (socklen_t)sizeof(struct sockaddr_in)) {
        errno = EINVAL;
        return -1;
    }
    struct sockaddr_in copy;
    memcpy(&copy, address, sizeof(copy));
    if (copy.sin_family != AF_INET) {
        errno = EAFNOSUPPORT;
        return -1;
    }
    *ip = ntohl(copy.sin_addr.s_addr);
    *port = ntohs(copy.sin_port);
    return 0;
}

static void
wind_write_address(struct sockaddr *address, socklen_t *length, uint32_t ip, uint16_t port)
{
    if (address == NULL || length == NULL)
        return;
    struct sockaddr_in value;
    memset(&value, 0, sizeof(value));
    value.sin_family = AF_INET;
    value.sin_port = htons(port);
    value.sin_addr.s_addr = htonl(ip);
    socklen_t actual = (socklen_t)sizeof(value);
    socklen_t copy_length = *length < actual ? *length : actual;
    memcpy(address, &value, copy_length);
    *length = actual;
}

static int
wind_parse_uint(const char *text, unsigned long *value_out)
{
    if (text == NULL || *text == '\0')
        return -1;
    unsigned long value = 0;
    const char *cursor = text;
    while (*cursor != '\0') {
        if (*cursor < '0' || *cursor > '9')
            return -1;
        value = value * 10UL + (unsigned long)(*cursor - '0');
        if (value > 65535UL)
            return -1;
        cursor++;
    }
    *value_out = value;
    return 0;
}

static int
wind_parse_service(const char *service, uint16_t *port_out)
{
    if (service == NULL || *service == '\0') {
        *port_out = 0;
        return 0;
    }
    unsigned long numeric = 0;
    if (wind_parse_uint(service, &numeric) == 0) {
        *port_out = (uint16_t)numeric;
        return 0;
    }
    if (strcmp(service, "http") == 0) {
        *port_out = 80;
        return 0;
    }
    if (strcmp(service, "https") == 0) {
        *port_out = 443;
        return 0;
    }
    if (strcmp(service, "domain") == 0 || strcmp(service, "dns") == 0) {
        *port_out = 53;
        return 0;
    }
    if (strcmp(service, "echo") == 0) {
        *port_out = 7;
        return 0;
    }
    if (strcmp(service, "ftp") == 0) {
        *port_out = 21;
        return 0;
    }
    return -1;
}

int
socket(int domain, int type, int protocol)
{
    if (domain != AF_INET) {
        errno = EAFNOSUPPORT;
        return -1;
    }
    if (type != SOCK_STREAM && type != SOCK_DGRAM) {
        errno = ESOCKTNOSUPPORT;
        return -1;
    }
    if (protocol == 0)
        protocol = type == SOCK_STREAM ? IPPROTO_TCP : IPPROTO_UDP;
    if ((type == SOCK_STREAM && protocol != IPPROTO_TCP)
        || (type == SOCK_DGRAM && protocol != IPPROTO_UDP)) {
        errno = EPROTONOSUPPORT;
        return -1;
    }
    if (wind_ensure_network() < 0)
        return -1;
    int fd = wind_socket(type);
    if (fd < 0) {
        errno = wind_errno(fd);
        return -1;
    }
    __wind_socket_close_hook = wind_close_bridge;
    return WIND_SOCKET_FD_BASE + fd;
}

int
bind(int fd, const struct sockaddr *address, socklen_t length)
{
    int stack_fd = wind_stack_fd(fd);
    if (stack_fd < 0)
        return -1;
    uint32_t ip = 0;
    uint16_t port = 0;
    if (wind_parse_address(address, length, &ip, &port) < 0)
        return -1;
    int result = wind_bind(stack_fd, ip, port);
    if (result < 0) {
        errno = wind_errno(result);
        return -1;
    }
    return 0;
}

int
listen(int fd, int backlog)
{
    int stack_fd = wind_stack_fd(fd);
    if (stack_fd < 0)
        return -1;
    int result = wind_listen(stack_fd, backlog);
    if (result < 0) {
        errno = wind_errno(result);
        return -1;
    }
    return 0;
}

int
accept(int fd, struct sockaddr *address, socklen_t *length)
{
    int stack_fd = wind_stack_fd(fd);
    if (stack_fd < 0)
        return -1;
    uint32_t peer_ip = 0;
    uint16_t peer_port = 0;
    int child = wind_accept(stack_fd, &peer_ip, &peer_port);
    if (child < 0) {
        errno = wind_errno(child);
        return -1;
    }
    wind_write_address(address, length, peer_ip, peer_port);
    __wind_socket_close_hook = wind_close_bridge;
    return WIND_SOCKET_FD_BASE + child;
}

int
connect(int fd, const struct sockaddr *address, socklen_t length)
{
    int stack_fd = wind_stack_fd(fd);
    if (stack_fd < 0)
        return -1;
    uint32_t ip = 0;
    uint16_t port = 0;
    if (wind_parse_address(address, length, &ip, &port) < 0)
        return -1;
    int result = wind_connect(stack_fd, ip, port);
    if (result < 0) {
        errno = wind_errno(result);
        return -1;
    }
    return 0;
}

ssize_t
send(int fd, const void *buffer, size_t length, int flags)
{
    (void)flags;
    int stack_fd = wind_stack_fd(fd);
    if (stack_fd < 0)
        return -1;
    long result = wind_send(stack_fd, buffer, length);
    if (result < 0) {
        errno = wind_errno((int)result);
        return -1;
    }
    return (ssize_t)result;
}

ssize_t
recv(int fd, void *buffer, size_t length, int flags)
{
    (void)flags;
    int stack_fd = wind_stack_fd(fd);
    if (stack_fd < 0)
        return -1;
    long result = wind_recv(stack_fd, buffer, length);
    if (result < 0) {
        errno = wind_errno((int)result);
        return -1;
    }
    return (ssize_t)result;
}

ssize_t
sendto(
    int fd,
    const void *buffer,
    size_t length,
    int flags,
    const struct sockaddr *address,
    socklen_t addrlen
)
{
    (void)flags;
    int stack_fd = wind_stack_fd(fd);
    if (stack_fd < 0)
        return -1;
    uint32_t ip = 0;
    uint16_t port = 0;
    if (wind_parse_address(address, addrlen, &ip, &port) < 0)
        return -1;
    long result = wind_sendto(stack_fd, buffer, length, ip, port);
    if (result < 0) {
        errno = wind_errno((int)result);
        return -1;
    }
    return (ssize_t)result;
}

ssize_t
recvfrom(
    int fd,
    void *buffer,
    size_t length,
    int flags,
    struct sockaddr *address,
    socklen_t *addrlen
)
{
    (void)flags;
    int stack_fd = wind_stack_fd(fd);
    if (stack_fd < 0)
        return -1;
    uint32_t ip = 0;
    uint16_t port = 0;
    long result = wind_recvfrom(stack_fd, buffer, length, &ip, &port);
    if (result < 0) {
        errno = wind_errno((int)result);
        return -1;
    }
    wind_write_address(address, addrlen, ip, port);
    return (ssize_t)result;
}

int
shutdown(int fd, int how)
{
    int stack_fd = wind_stack_fd(fd);
    if (stack_fd < 0)
        return -1;
    (void)stack_fd;
    if (how != SHUT_RD && how != SHUT_WR && how != SHUT_RDWR) {
        errno = EINVAL;
        return -1;
    }
    if (how == SHUT_RDWR)
        return wind_close_bridge(fd);
    errno = ENOSYS;
    return -1;
}

int
setsockopt(int fd, int level, int option, const void *value, socklen_t length)
{
    (void)value;
    (void)length;
    if (wind_stack_fd(fd) < 0)
        return -1;
    if (level != SOL_SOCKET) {
        errno = ENOPROTOOPT;
        return -1;
    }
    if (option == SO_REUSEADDR || option == SO_BROADCAST || option == SO_KEEPALIVE)
        return 0;
    errno = ENOPROTOOPT;
    return -1;
}

int
getsockopt(int fd, int level, int option, void *value, socklen_t *length)
{
    (void)level;
    (void)option;
    (void)value;
    (void)length;
    if (wind_stack_fd(fd) < 0)
        return -1;
    errno = ENOPROTOOPT;
    return -1;
}

int
getsockname(int fd, struct sockaddr *address, socklen_t *length)
{
    (void)address;
    (void)length;
    if (wind_stack_fd(fd) < 0)
        return -1;
    errno = ENOSYS;
    return -1;
}

int
getpeername(int fd, struct sockaddr *address, socklen_t *length)
{
    (void)address;
    (void)length;
    if (wind_stack_fd(fd) < 0)
        return -1;
    errno = ENOSYS;
    return -1;
}

int
inet_aton(const char *text, struct in_addr *output)
{
    if (text == NULL || output == NULL)
        return 0;
    uint32_t result = 0;
    const char *cursor = text;
    for (int part = 0; part < 4; part++) {
        if (*cursor < '0' || *cursor > '9')
            return 0;
        uint32_t value = 0;
        while (*cursor >= '0' && *cursor <= '9') {
            value = value * 10U + (uint32_t)(*cursor - '0');
            if (value > 255U)
                return 0;
            cursor++;
        }
        result = (result << 8) | value;
        if (part < 3) {
            if (*cursor != '.')
                return 0;
            cursor++;
        }
    }
    if (*cursor != '\0')
        return 0;
    output->s_addr = htonl(result);
    return 1;
}

in_addr_t
inet_addr(const char *text)
{
    struct in_addr value;
    if (!inet_aton(text, &value))
        return INADDR_NONE;
    return value.s_addr;
}

char *
inet_ntoa(struct in_addr address)
{
    static char buffer[16];
    uint32_t value = ntohl(address.s_addr);
    unsigned char parts[4];
    parts[0] = (unsigned char)(value >> 24);
    parts[1] = (unsigned char)(value >> 16);
    parts[2] = (unsigned char)(value >> 8);
    parts[3] = (unsigned char)value;
    size_t position = 0;
    for (int index = 0; index < 4; index++) {
        if (parts[index] >= 100) {
            buffer[position++] = (char)('0' + parts[index] / 100);
            buffer[position++] = (char)('0' + (parts[index] / 10) % 10);
            buffer[position++] = (char)('0' + parts[index] % 10);
        } else if (parts[index] >= 10) {
            buffer[position++] = (char)('0' + parts[index] / 10);
            buffer[position++] = (char)('0' + parts[index] % 10);
        } else {
            buffer[position++] = (char)('0' + parts[index]);
        }
        if (index < 3)
            buffer[position++] = '.';
    }
    buffer[position] = '\0';
    return buffer;
}

int
inet_pton(int family, const char *source, void *destination)
{
    if (family != AF_INET) {
        errno = EAFNOSUPPORT;
        return -1;
    }
    struct in_addr value;
    if (!inet_aton(source, &value))
        return 0;
    memcpy(destination, &value, sizeof(value));
    return 1;
}

const char *
inet_ntop(int family, const void *source, char *destination, socklen_t size)
{
    if (family != AF_INET) {
        errno = EAFNOSUPPORT;
        return NULL;
    }
    struct in_addr value;
    memcpy(&value, source, sizeof(value));
    static char scratch[16];
    char *text = inet_ntoa(value);
    memcpy(scratch, text, sizeof(scratch));
    size_t length = strlen(scratch) + 1;
    if (destination == NULL || size < (socklen_t)length) {
        errno = ENOSPC;
        return NULL;
    }
    memcpy(destination, scratch, length);
    return destination;
}

struct wind_addrinfo_alloc {
    struct addrinfo info;
    struct sockaddr_in address;
};

static struct addrinfo *
wind_make_addrinfo(uint32_t ip, uint16_t port, int socktype, int protocol)
{
    struct wind_addrinfo_alloc *alloc = (struct wind_addrinfo_alloc *)calloc(1, sizeof(*alloc));
    if (alloc == NULL)
        return NULL;
    alloc->info.ai_family = AF_INET;
    alloc->info.ai_socktype = socktype;
    alloc->info.ai_protocol = protocol;
    alloc->info.ai_addrlen = (socklen_t)sizeof(alloc->address);
    alloc->info.ai_addr = (struct sockaddr *)&alloc->address;
    alloc->address.sin_family = AF_INET;
    alloc->address.sin_port = htons(port);
    alloc->address.sin_addr.s_addr = htonl(ip);
    return &alloc->info;
}

static int
wind_resolve_node(const char *node, int flags, uint32_t *ip_out)
{
    if (node == NULL || *node == '\0') {
        *ip_out = (flags & AI_PASSIVE) != 0 ? 0U : 0x7F000001U;
        return 0;
    }
    struct in_addr numeric;
    if (inet_aton(node, &numeric)) {
        *ip_out = ntohl(numeric.s_addr);
        return 0;
    }
    if ((flags & AI_NUMERICHOST) != 0)
        return EAI_NONAME;
    if (strcmp(node, "localhost") == 0) {
        *ip_out = 0x7F000001U;
        return 0;
    }
    if (wind_ensure_network() < 0)
        return EAI_SYSTEM;
    uint32_t resolved = 0;
    int result = wind_dns_resolve(node, &resolved);
    if (result == 0) {
        *ip_out = resolved;
        return 0;
    }
    if (result == -3)
        return EAI_NONAME;
    if (result == -4 || result == -5 || result == -8)
        return EAI_AGAIN;
    return EAI_FAIL;
}

int
getaddrinfo(
    const char *node,
    const char *service,
    const struct addrinfo *hints,
    struct addrinfo **result_out
)
{
    if (result_out == NULL)
        return EAI_FAIL;
    *result_out = NULL;
    int flags = 0;
    int family = AF_UNSPEC;
    int socktype = 0;
    int protocol = 0;
    if (hints != NULL) {
        flags = hints->ai_flags;
        family = hints->ai_family;
        socktype = hints->ai_socktype;
        protocol = hints->ai_protocol;
    }
    if (family != AF_UNSPEC && family != AF_INET)
        return EAI_FAMILY;
    if (socktype != 0 && socktype != SOCK_STREAM && socktype != SOCK_DGRAM)
        return EAI_SOCKTYPE;
    if (protocol != 0 && protocol != IPPROTO_TCP && protocol != IPPROTO_UDP)
        return EAI_SOCKTYPE;
    if (socktype == 0) {
        if (protocol == IPPROTO_TCP)
            socktype = SOCK_STREAM;
        else if (protocol == IPPROTO_UDP)
            socktype = SOCK_DGRAM;
    }
    if (protocol == 0) {
        if (socktype == SOCK_STREAM)
            protocol = IPPROTO_TCP;
        else if (socktype == SOCK_DGRAM)
            protocol = IPPROTO_UDP;
    }
    uint16_t port = 0;
    if (service != NULL && *service != '\0') {
        if (wind_parse_service(service, &port) < 0)
            return (flags & AI_NUMERICSERV) != 0 ? EAI_NONAME : EAI_SERVICE;
    }
    uint32_t ip = 0;
    int resolve_result = wind_resolve_node(node, flags, &ip);
    if (resolve_result != 0)
        return resolve_result;

    struct addrinfo *head = NULL;
    struct addrinfo *tail = NULL;
    int types[2] = { socktype, 0 };
    if (socktype == 0) {
        types[0] = SOCK_STREAM;
        types[1] = SOCK_DGRAM;
    }
    for (int index = 0; index < 2 && types[index] != 0; index++) {
        int entry_protocol = types[index] == SOCK_STREAM ? IPPROTO_TCP : IPPROTO_UDP;
        if (protocol != 0 && protocol != entry_protocol)
            continue;
        struct addrinfo *entry = wind_make_addrinfo(ip, port, types[index], entry_protocol);
        if (entry == NULL) {
            freeaddrinfo(head);
            return EAI_MEMORY;
        }
        if (head == NULL)
            head = entry;
        else
            tail->ai_next = entry;
        tail = entry;
    }
    if (head == NULL)
        return EAI_SOCKTYPE;
    *result_out = head;
    return 0;
}

void
freeaddrinfo(struct addrinfo *res)
{
    while (res != NULL) {
        struct addrinfo *next = res->ai_next;
        free(res);
        res = next;
    }
}

const char *
gai_strerror(int code)
{
    switch (code) {
    case 0:
        return "no error";
    case EAI_BADFLAGS:
        return "invalid flags";
    case EAI_NONAME:
        return "name or service not known";
    case EAI_AGAIN:
        return "temporary failure in name resolution";
    case EAI_FAIL:
        return "non-recoverable failure in name resolution";
    case EAI_FAMILY:
        return "address family not supported";
    case EAI_SOCKTYPE:
        return "socket type not supported";
    case EAI_SERVICE:
        return "service not supported";
    case EAI_MEMORY:
        return "out of memory";
    case EAI_SYSTEM:
        return "system error";
    default:
        return "unknown error";
    }
}

struct hostent *
gethostbyname(const char *name)
{
    static char host_name[256];
    static char *aliases[1] = { NULL };
    static struct in_addr host_address;
    static char *addresses[2] = { NULL, NULL };
    static struct hostent entry;
    if (name == NULL || *name == '\0')
        return NULL;
    size_t length = strlen(name);
    if (length >= sizeof(host_name))
        return NULL;
    memcpy(host_name, name, length + 1);
    uint32_t ip = 0;
    if (inet_aton(name, &host_address)) {
        ip = ntohl(host_address.s_addr);
    } else if (strcmp(name, "localhost") == 0) {
        ip = 0x7F000001U;
        host_address.s_addr = htonl(ip);
    } else {
        if (wind_ensure_network() < 0)
            return NULL;
        if (wind_dns_resolve(name, &ip) != 0)
            return NULL;
        host_address.s_addr = htonl(ip);
    }
    (void)ip;
    addresses[0] = (char *)&host_address;
    addresses[1] = NULL;
    entry.h_name = host_name;
    entry.h_aliases = aliases;
    entry.h_addrtype = AF_INET;
    entry.h_length = (int)sizeof(struct in_addr);
    entry.h_addr_list = addresses;
    return &entry;
}
