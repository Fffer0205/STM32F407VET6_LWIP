/*
 * Minimal lwIP configuration used only to build the host-side makefsdata tool.
 * It is NOT used by the STM32 firmware. The firmware uses LWIP/Target/lwipopts.h.
 */
#ifndef LWIPOPTS_H
#define LWIPOPTS_H

#define NO_SYS 1
#define LWIP_HTTPD 1
#define LWIP_HTTPD_SSI 1
#define LWIP_HTTPD_DYNAMIC_HEADERS 1
#define LWIP_IPV4 1
#define LWIP_IPV6 0
#define LWIP_TCP 1
#define LWIP_UDP 1
#define LWIP_DNS 0
#define LWIP_SOCKET 0
#define LWIP_NETCONN 0
#define LWIP_STATS 0
#define MEM_ALIGNMENT 4
#define SYS_LIGHTWEIGHT_PROT 0

#endif /* LWIPOPTS_H */
